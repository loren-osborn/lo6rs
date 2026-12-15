/** @file
 * @brief Independent world branching and replay.
 */
#include "tests/contract_support.hpp"

namespace alife {
void test_experiment() {
    const auto grazer = living_types().findCanonicalId("grazer");
    const auto scout = living_types().findCanonicalId("scout");
    const auto grazer_count = living_types().count(grazer);
    const auto scout_count = living_types().count(scout);
    {
        auto experiment_ptr = experiment_demo();
        validate_experiment(*experiment_ptr);
        require(living_types().count(grazer) == grazer_count + 3 &&
                    living_types().count(scout) == scout_count + 4,
                "unexpected initial retention");
        const auto expected = encode(*experiment_ptr, format<CBinary>(), false, true);
        experiment_ptr->m_worlds.emplace("aliased", experiment_ptr->m_worlds.at("control"));
        bool aliased_bool = false;
        try {
            validate_experiment(*experiment_ptr);
        } catch (const std::exception&) {
            aliased_bool = true;
        }
        require(aliased_bool, "experiment accepted shared branch identity");
        experiment_ptr->m_worlds.erase("aliased");
        bool rejected_count_bool = false;
        try {
            advance_experiment(*experiment_ptr, -1);
        } catch (const std::exception&) {
            rejected_count_bool = true;
        }
        require(rejected_count_bool &&
                    encode(*experiment_ptr, format<CBinary>(), false, true) == expected,
                "invalid continuation changed source");
        // Editor snapshots must retain every nested resource, even while the
        // archived entry is absent. Undo restores the exact copy, not a live alias.
        {
            editor::CSession edit;
            edit.select(*experiment_ptr);
            edit.eraseMapEntry("archive", std::string("original"));
            require(experiment_ptr->m_archive.empty(), "archive erase failed");
            require(living_types().count(scout) == scout_count + 4,
                    "archive history lost retained prototype");
            require(edit.undo() && experiment_ptr->m_archive.at("original").m_loci.at("thrift") ==
                                       Alleles{0, 0},
                    "archive undo failed");
            // An embedded archive item cannot be a persistent graph identity.
            CArchiveAliasProbe probe;
            probe.m_pExperiment = experiment_ptr;
            probe.m_pAlias = &experiment_ptr->m_archive.at("original");
            for (auto f_ptr : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
                std::ostringstream rejected;
                bool caught_bool = false;
                auto options = context();
                auto allow = options.policy().m_allowGraphClass;
                options.policy().m_allowGraphClass = [allow](const CClassInfo& cls) {
                    return &cls == &CArchiveAliasProbe::GetStaticClassInfo() || allow(cls);
                };
                try {
                    write_graph(rejected, probe, *f_ptr, options);
                } catch (const serialization::CLegacyException&) {
                    caught_bool = true;
                }
                require(caught_bool && rejected.str().empty(),
                        "embedded archive alias accepted by " + std::string(f_ptr->m_id));
            }
        }
        require(encode(*experiment_ptr, format<CBinary>(), false, true) == expected,
                "archive edit/undo changed experiment");
        for (auto f_ptr : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
            const auto bytes = encode(*experiment_ptr, *f_ptr, false);
            std::istringstream input(bytes);
            auto restored_ptr = decode<CEvolutionExperiment>(input, *f_ptr, false);
            validate_experiment(*restored_ptr);
            require(restored_ptr->m_pSelected.lock() == restored_ptr->m_worlds.at("selected"),
                    "wrong selected world");
            require(encode(*restored_ptr, format<CBinary>(), false, true) == expected,
                    "multi-world reconstruction diverged");
            advance_experiment(*restored_ptr, 1);
            auto child = [&](const char* name_ptr) -> const CGeneticCreature& {
                const auto& world = *restored_ptr->m_worlds.at(name_ptr);
                require(world.m_creatures.size() == 2, "branch reproduction failed");
                return dynamic_cast<const CGeneticCreature&>(*world.m_creatures.back());
            };
            require(child("control").m_genome.m_loci.at("thrift") == Alleles{0, 0} &&
                        child("mutation").m_genome.m_loci.at("thrift") != Alleles{0, 0} &&
                        child("selected").m_genome.m_loci.at("thrift") == Alleles{-1, -1} &&
                        child("selected").m_thrift == -1 && child("control").m_thrift == 0,
                    "branch inheritance, mutation or expression policy failed");
            auto& selected_world = *restored_ptr->m_worlds.at("selected");
            auto& control_world = *restored_ptr->m_worlds.at("control");
            require(selected_world.m_creatures.front()->m_energy + child("selected").m_energy + 1 ==
                        control_world.m_creatures.front()->m_energy + child("control").m_energy,
                    "selected genotype did not change metabolic cost");
            advance_experiment(*restored_ptr, 10);
            const auto continued = encode(*restored_ptr, format<CBinary>(), false, true);
            std::istringstream control_input(encode(*experiment_ptr, format<CBinary>(), false));
            auto control_ptr =
                decode<CEvolutionExperiment>(control_input, format<CBinary>(), false);
            advance_experiment(*control_ptr, 11);
            require(encode(*control_ptr, format<CBinary>(), false, true) == continued,
                    "multi-world replay diverged");
            require(encode(*experiment_ptr, format<CBinary>(), false, true) == expected,
                    "multi-world replay mutated source");
            std::cout << f_ptr->m_id << " three-world checkpoint: " << bytes.size() << " bytes\n";
            std::weak_ptr<CGame> selected_ptr = restored_ptr->m_pSelected;
            restored_ptr.reset();
            require(selected_ptr.expired(), "experiment retained a destroyed world");
        }
    }
    require(living_types().count(grazer) == grazer_count &&
                living_types().count(scout) == scout_count,
            "experiment leaked resources");
    std::cout << "ALife branching experiment PASS\n";
}
} // namespace alife
