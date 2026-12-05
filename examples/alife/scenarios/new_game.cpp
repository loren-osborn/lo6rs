/** @file
 * @brief Catalog-backed initial population construction.
 */
#include "scenarios/worlds.hpp"
#include "persistence.hpp"
#include "simulation/rules.hpp"
#include "runtime/behavior.hpp"

namespace alife {
std::shared_ptr<CGame> new_game(std::string_view name, std::optional<std::uint32_t> seed) {
    auto game = memory::make_shared<CGame>();
    LevelRef source(levels().findCanonicalId(name));
    game->m_baseline = *source->m_pData;
    game->m_pLevel = clone_level(game->m_baseline);
    const auto& level = *game->m_pLevel;
    if (!level.m_terrain.empty())
        game->m_pLandmark = level.m_terrain.front();
    game->m_rng = seed.value_or(level.m_seed);
    auto terrain = grid(level);
    std::vector<int> free;
    for (int i = 0; i < static_cast<int>(terrain.size()); ++i)
        if (open(terrain, i))
            free.push_back(i);
    for (int i = 0; i < level.m_grazerStart + level.m_hunterStart; ++i) {
        const bool h = i >= level.m_grazerStart;
        const int role_index = h ? i - level.m_grazerStart : i;
        const auto* runtime = g_pBehaviorHost && role_index % 2 == 1
                                  ? &g_pBehaviorHost->ensure(behavior_definitions[h ? 1 : 0])
                                  : nullptr;
        auto c = create(h, runtime);
        if (i < level.m_grazerStart && i % 5 == 0)
            c->set_type(living_types().findCanonicalId("scout"));
        auto index = random(game->m_rng, static_cast<int>(free.size()));
        int position = free[index];
        free[index] = free.back();
        free.pop_back();
        c->m_id = game->m_nextId++;
        c->m_x = position % level.m_width;
        c->m_y = position / level.m_width;
        c->m_energy = 20 + random(game->m_rng, 15);
        c->m_thrift = random(game->m_rng, 3) - 1;
        game->m_creatures.push_back(c);
    }
    if (!game->m_creatures.empty())
        game->m_pTracked = game->m_creatures.front();
    return game;
}
} // namespace alife
