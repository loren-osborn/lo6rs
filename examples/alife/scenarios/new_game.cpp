/** @file
 * @brief Catalog-backed initial population construction.
 */
#include "scenarios/worlds.hpp"
#include "persistence.hpp"
#include "simulation/rules.hpp"
#include "runtime/behavior.hpp"

namespace alife {
std::shared_ptr<Game> new_game(std::string_view name, std::optional<std::uint32_t> seed) {
    auto game = memory::make_shared<Game>();
    LevelRef source(levels().find_canonical_id(name));
    game->baseline = *source->data;
    game->level = clone_level(game->baseline);
    const auto& level = *game->level;
    if (!level.terrain.empty())
        game->landmark = level.terrain.front();
    game->rng = seed.value_or(level.seed);
    auto terrain = grid(level);
    std::vector<int> free;
    for (int i = 0; i < static_cast<int>(terrain.size()); ++i)
        if (open(terrain, i))
            free.push_back(i);
    for (int i = 0; i < level.grazer_start + level.hunter_start; ++i) {
        const bool h = i >= level.grazer_start;
        const int role_index = h ? i - level.grazer_start : i;
        const auto* runtime = behavior_host && role_index % 2 == 1
                                  ? &behavior_host->ensure(behavior_definitions[h ? 1 : 0])
                                  : nullptr;
        auto c = create(h, runtime);
        if (i < level.grazer_start && i % 5 == 0)
            c->set_type(living_types().find_canonical_id("scout"));
        auto index = random(game->rng, static_cast<int>(free.size()));
        int position = free[index];
        free[index] = free.back();
        free.pop_back();
        c->id = game->next_id++;
        c->x = position % level.width;
        c->y = position / level.width;
        c->energy = 20 + random(game->rng, 15);
        c->thrift = random(game->rng, 3) - 1;
        game->creatures.push_back(c);
    }
    if (!game->creatures.empty())
        game->tracked = game->creatures.front();
    return game;
}
} // namespace alife
