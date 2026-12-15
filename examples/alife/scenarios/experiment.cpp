/** @file
 * @brief Branch creation, ownership validation and multi-world advancement.
 */
#include "scenarios/worlds.hpp"
#include "persistence.hpp"
#include "simulation/rules.hpp"
#include <unordered_set>

namespace alife {
std::shared_ptr<CEvolutionExperiment> experiment_demo() {
    auto experiment_ptr = memory::make_shared<CEvolutionExperiment>();
    auto seed_ptr = genome_demo();
    const auto checkpoint = encode(*seed_ptr, format<CBinary>(), false);
    const auto& founder = dynamic_cast<const CGeneticCreature&>(*seed_ptr->m_creatures.front());
    experiment_ptr->m_archive.emplace("original", founder.m_genome);
    for (const auto& name : {"control", "mutation", "selected"}) {
        std::istringstream input(checkpoint);
        auto world_ptr = decode<CGame>(input, format<CBinary>(), false);
        world_ptr->m_pLevel->m_mutationRate = std::string_view(name) == "mutation" ? 100 : 0;
        if (std::string_view(name) == "selected") {
            auto& genetic = dynamic_cast<CGeneticCreature&>(*world_ptr->m_creatures.front());
            genetic.m_genome.m_loci.at("thrift") = {-1, -1};
            experiment_ptr->m_pSelected = world_ptr;
        }
        experiment_ptr->m_worlds.emplace(name, std::move(world_ptr));
    }
    return experiment_ptr;
}
void validate_experiment(const CEvolutionExperiment& experiment) {
    std::unordered_set<const CObject*> identities;
    bool selected_found_bool = false;
    for (const auto& [name, world] : experiment.m_worlds) {
        require(!name.empty() && world, "invalid experiment branch");
        validate(*world);
        require(identities.insert(world.get()).second &&
                    identities.insert(world->m_pLevel.get()).second,
                "shared world state across branches");
        require(world->m_pLandmark && world->m_pLandmark == world->m_pLevel->m_terrain.front(),
                "branch lost landmark identity");
        for (const auto& creature : world->m_creatures)
            require(identities.insert(creature.get()).second, "shared creature across branches");
        for (const auto& terrain : world->m_pLevel->m_terrain)
            require(identities.insert(terrain.get()).second, "shared terrain across branches");
        for (const auto& terrain : world->m_baseline.m_terrain)
            require(identities.insert(terrain.get()).second, "shared baseline across branches");
        if (world == experiment.m_pSelected.lock())
            selected_found_bool = true;
    }
    require(selected_found_bool && !experiment.m_archive.empty(),
            "missing experiment selection or archive");
    for (const auto& [name, genome] : experiment.m_archive) {
        require(!name.empty() && genome.m_loci.contains("thrift"), "invalid archived genome");
        for (auto property_ptr : CGenome::GetStaticClassInfo().properties())
            property_ptr->type().validate(property_ptr->address(genome));
    }
}
void advance_experiment(CEvolutionExperiment& experiment, int generations) {
    validate_experiment(experiment);
    // Validate all generation bounds before changing any branch.
    for (const auto& [name, world] : experiment.m_worlds)
        require(generations >= 0 && generations <= MAX_GENERATION - world->m_generation,
                "invalid experiment generation count");
    for (auto& [name, world] : experiment.m_worlds)
        advance(*world, generations);
    validate_experiment(experiment);
}
} // namespace alife
