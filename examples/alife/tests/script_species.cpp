/** @file
 * @brief Optional trusted script species integration.
 */
#include "tests/contract_support.hpp"
#include "runtime/species.hpp"

namespace alife {
#ifdef LO6RS_ALIFE_JS
void test_script_species() {
    require(g_pScriptSpeciesHost, "species-self-test requires --species SCRIPT");
    const auto& cls = g_pScriptSpeciesHost->find("AlertScout");
    const auto& parent = g_pScriptSpeciesHost->find("RoamingGrazer");
    auto active_context = context();
    require(active_context.policy().m_allowGraphClass(cls) &&
                active_context.policy().m_allowGraphClass(parent) &&
                !active_context.policy().m_allowGraphClass(CArchiveAliasProbe::GetStaticClassInfo()) &&
                !active_context.policy().m_loadGraphClass,
            "species document authorization changed");
    require(cls.parent() == &parent && parent.parent() == &CGeneticCreature::GetStaticClassInfo(),
            "script class hierarchy lost");
    require(&cls.property("threshold") == &parent.property("threshold") &&
                lo6rs::memory::any_cast<std::string>(cls.metadata("behavior_family").m_value) ==
                    "scout" &&
                lo6rs::memory::any_cast<std::string>(
                    parent.property("threshold").metadata("units").m_value) == "energy",
            "script property identity or metadata lost");
    auto native_parent = create(false, &parent);
    auto game = species_demo("AlertScout");
    auto founder = std::dynamic_pointer_cast<CGeneticCreature>(game->m_creatures.front());
    // Evaluate the smart-pointer access outside the polymorphic typeid operands.
    const auto* founder_ptr = founder.get();
    const auto* native_parent_ptr = native_parent.get();
    require(&founder->GetClassInfo() == &cls && founder->permitsMovement() &&
                typeid(*founder_ptr) == typeid(*native_parent_ptr),
            "script founder dispatch failed");
    require(cls.property("threshold").get<int>(*founder) == 25 &&
                cls.property("traits").get<Alleles>(*founder) == Alleles{0, 0} &&
                cls.property("alert").get<bool>(*founder),
            "script defaults lost");
    editor::CSession editor;
    editor.select(*founder);
    editor.edit("threshold", 70);
    editor.edit("traits", Alleles{1, -1});
    require(!founder->permitsMovement(), "script did not read reflected array");
    require(editor.undo() && founder->permitsMovement(), "script array undo failed");
    require(editor.redo() && !founder->permitsMovement(), "script array redo failed");
    bool rejected = false;
    try {
        editor.edit("traits", Alleles{2, 0});
    } catch (const std::exception&) {
        rejected = true;
    }
    require(rejected && cls.property("traits").get<Alleles>(*founder) == Alleles{1, -1},
            "invalid script array edit changed value");
    editor.edit("alert", false);
    founder->m_energy = 100;
    require(!founder->permitsMovement(), "script override did not read child property");
    const auto initial = encode(*game, format<CBinary>(), false, true);
    for (auto f : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
        std::istringstream input(encode(*game, *f, false));
        auto restored = decode<CGame>(input, *f, false);
        auto original = std::dynamic_pointer_cast<CGeneticCreature>(restored->m_creatures.front());
        require(original && &original->GetClassInfo() == &cls && !original->permitsMovement() &&
                    encode(*restored, format<CBinary>(), false, true) == initial,
                "script species round trip failed");
        alife::advance(*restored, 1);
        require(restored->m_creatures.size() >= 2, "script species failed to reproduce");
        auto offspring = std::dynamic_pointer_cast<CGeneticCreature>(restored->m_creatures.back());
        require(offspring && &offspring->GetClassInfo() == &cls &&
                    cls.property("threshold").get<int>(*offspring) == 25 &&
                    cls.property("traits").get<Alleles>(*offspring) == Alleles{0, 0} &&
                    cls.property("alert").get<bool>(*offspring) &&
                    offspring->m_genome.m_preferences.contains("affinity"),
                "script offspring lost class or defaults");
        std::istringstream next(encode(*restored, *f, false));
        auto resumed = decode<CGame>(next, *f, false);
        alife::advance(*restored, 12);
        alife::advance(*resumed, 12);
        require(encode(*restored, format<CBinary>(), false, true) ==
                    encode(*resumed, format<CBinary>(), false, true),
                "script species replay diverged");
    }
    std::cout << "ALife script-defined species: PASS\n";
}
#endif
} // namespace alife
