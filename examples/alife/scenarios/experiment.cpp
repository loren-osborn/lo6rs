/** @file
 * @brief Branch creation, ownership validation and multi-world advancement.
 */
#include "scenarios/worlds.hpp"
#include "persistence.hpp"
#include "simulation/rules.hpp"
#include <unordered_set>

namespace alife {
std::shared_ptr<CEvolutionExperiment> experiment_demo() {
    auto experiment = memory::make_shared<CEvolutionExperiment>();
    auto seed = genome_demo();
    const auto checkpoint = encode(*seed, format<CBinary>(), false);
    const auto& founder = dynamic_cast<const CGeneticCreature&>(*seed->creatures.front());
    experiment->archive.emplace("original", founder.genome);
    for (const auto& name : {"control", "mutation", "selected"}) {
        std::istringstream input(checkpoint);
        auto world = decode<CGame>(input, format<CBinary>(), false);
        world->level->mutation_rate = std::string_view(name) == "mutation" ? 100 : 0;
        if (std::string_view(name) == "selected") {
            auto& genetic = dynamic_cast<CGeneticCreature&>(*world->creatures.front());
            genetic.genome.loci.at("thrift") = {-1, -1};
            experiment->selected = world;
        }
        experiment->worlds.emplace(name, std::move(world));
    }
    return experiment;
}
void validate_experiment(const CEvolutionExperiment& experiment) {
    std::unordered_set<const CObject*> identities;
    bool selected_found = false;
    for (const auto& [name, world] : experiment.worlds) {
        require(!name.empty() && world, "invalid experiment branch");
        validate(*world);
        require(identities.insert(world.get()).second &&
                    identities.insert(world->level.get()).second,
                "shared world state across branches");
        require(world->landmark && world->landmark == world->level->terrain.front(),
                "branch lost landmark identity");
        for (const auto& creature : world->creatures)
            require(identities.insert(creature.get()).second, "shared creature across branches");
        for (const auto& terrain : world->level->terrain)
            require(identities.insert(terrain.get()).second, "shared terrain across branches");
        for (const auto& terrain : world->baseline.terrain)
            require(identities.insert(terrain.get()).second, "shared baseline across branches");
        if (world == experiment.selected.lock())
            selected_found = true;
    }
    require(selected_found && !experiment.archive.empty(),
            "missing experiment selection or archive");
    for (const auto& [name, genome] : experiment.archive) {
        require(!name.empty() && genome.loci.contains("thrift"), "invalid archived genome");
        for (auto p : CGenome::staticClassInfo().properties())
            p->type().validate(p->address(genome));
    }
}
void advance_experiment(CEvolutionExperiment& experiment, int generations) {
    validate_experiment(experiment);
    // Validate all generation bounds before changing any branch.
    for (const auto& [name, world] : experiment.worlds)
        require(generations >= 0 && generations <= max_generation - world->generation,
                "invalid experiment generation count");
    for (auto& [name, world] : experiment.worlds)
        advance(*world, generations);
    validate_experiment(experiment);
}
} // namespace alife
