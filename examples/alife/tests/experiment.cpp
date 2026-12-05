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
        auto experiment = experiment_demo();
        validate_experiment(*experiment);
        require(living_types().count(grazer) == grazer_count + 3 &&
                    living_types().count(scout) == scout_count + 4,
                "unexpected initial retention");
        const auto expected = encode(*experiment, format<CBinary>(), false, true);
        experiment->worlds.emplace("aliased", experiment->worlds.at("control"));
        bool aliased = false;
        try {
            validate_experiment(*experiment);
        } catch (const std::exception&) {
            aliased = true;
        }
        require(aliased, "experiment accepted shared branch identity");
        experiment->worlds.erase("aliased");
        bool rejected_count = false;
        try {
            advance_experiment(*experiment, -1);
        } catch (const std::exception&) {
            rejected_count = true;
        }
        require(rejected_count && encode(*experiment, format<CBinary>(), false, true) == expected,
                "invalid continuation changed source");
        // Editor snapshots must retain every nested resource, even while the
        // archived entry is absent. Undo restores the exact copy, not a live alias.
        {
            editor::CSession edit;
            edit.select(*experiment);
            edit.eraseMapEntry("archive", std::string("original"));
            require(experiment->archive.empty(), "archive erase failed");
            require(living_types().count(scout) == scout_count + 4,
                    "archive history lost retained prototype");
            require(edit.undo() &&
                        experiment->archive.at("original").loci.at("thrift") == Alleles{0, 0},
                    "archive undo failed");
            // An embedded archive item cannot be a persistent graph identity.
            CArchiveAliasProbe probe;
            probe.experiment = experiment;
            probe.alias = &experiment->archive.at("original");
            for (auto f : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
                std::ostringstream rejected;
                bool caught = false;
                auto options = context();
                auto allow = options.m_allowGraphClass;
                options.m_allowGraphClass = [allow](const CClassInfo& cls) {
                    return &cls == &CArchiveAliasProbe::staticClassInfo() || allow(cls);
                };
                try {
                    write_graph(rejected, probe, *f, options);
                } catch (const serialization::CError&) {
                    caught = true;
                }
                require(caught && rejected.str().empty(),
                        "embedded archive alias accepted by " + std::string(f->m_id));
            }
        }
        require(encode(*experiment, format<CBinary>(), false, true) == expected,
                "archive edit/undo changed experiment");
        for (auto f : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
            const auto bytes = encode(*experiment, *f, false);
            std::istringstream input(bytes);
            auto restored = decode<CEvolutionExperiment>(input, *f, false);
            validate_experiment(*restored);
            require(restored->selected.lock() == restored->worlds.at("selected"),
                    "wrong selected world");
            require(encode(*restored, format<CBinary>(), false, true) == expected,
                    "multi-world reconstruction diverged");
            advance_experiment(*restored, 1);
            auto child = [&](const char* name) -> const CGeneticCreature& {
                const auto& world = *restored->worlds.at(name);
                require(world.creatures.size() == 2, "branch reproduction failed");
                return dynamic_cast<const CGeneticCreature&>(*world.creatures.back());
            };
            require(child("control").genome.loci.at("thrift") == Alleles{0, 0} &&
                        child("mutation").genome.loci.at("thrift") != Alleles{0, 0} &&
                        child("selected").genome.loci.at("thrift") == Alleles{-1, -1} &&
                        child("selected").thrift == -1 && child("control").thrift == 0,
                    "branch inheritance, mutation or expression policy failed");
            auto& selected_world = *restored->worlds.at("selected");
            auto& control_world = *restored->worlds.at("control");
            require(selected_world.creatures.front()->energy + child("selected").energy + 1 ==
                        control_world.creatures.front()->energy + child("control").energy,
                    "selected genotype did not change metabolic cost");
            advance_experiment(*restored, 10);
            const auto continued = encode(*restored, format<CBinary>(), false, true);
            std::istringstream control_input(encode(*experiment, format<CBinary>(), false));
            auto control = decode<CEvolutionExperiment>(control_input, format<CBinary>(), false);
            advance_experiment(*control, 11);
            require(encode(*control, format<CBinary>(), false, true) == continued,
                    "multi-world replay diverged");
            require(encode(*experiment, format<CBinary>(), false, true) == expected,
                    "multi-world replay mutated source");
            std::cout << f->m_id << " three-world checkpoint: " << bytes.size() << " bytes\n";
            std::weak_ptr<CGame> selected = restored->selected;
            restored.reset();
            require(selected.expired(), "experiment retained a destroyed world");
        }
    }
    require(living_types().count(grazer) == grazer_count &&
                living_types().count(scout) == scout_count,
            "experiment leaked resources");
    std::cout << "ALife branching experiment PASS\n";
}
} // namespace alife
