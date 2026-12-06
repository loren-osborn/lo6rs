/** @file
 * @brief Catalog-backed initial population construction.
 */
#include "scenarios/worlds.hpp"
#include "persistence.hpp"
#include "simulation/rules.hpp"
#include "runtime/behavior.hpp"

namespace alife {
std::shared_ptr<CGame> new_game(std::string_view name, std::optional<std::uint32_t> seed) {
    auto game_ptr = memory::make_shared<CGame>();
    LevelRef source(levels().findCanonicalId(name));
    game_ptr->m_baseline = *source->m_pData;
    game_ptr->m_pLevel = clone_level(game_ptr->m_baseline);
    const auto& level = *game_ptr->m_pLevel;
    if (!level.m_terrain.empty())
        game_ptr->m_pLandmark = level.m_terrain.front();
    game_ptr->m_rng = seed.value_or(level.m_seed);
    auto terrain = grid(level);
    std::vector<int> free;
    for (int i = 0; i < static_cast<int>(terrain.size()); ++i)
        if (open(terrain, i))
            free.push_back(i);
    for (int i = 0; i < level.m_grazerStart + level.m_hunterStart; ++i) {
        const bool h_bool = i >= level.m_grazerStart;
        const int role_index = h_bool ? i - level.m_grazerStart : i;
        const auto* runtime_ptr = g_pBehaviorHost && role_index % 2 == 1
                                  ? &g_pBehaviorHost->ensure(BEHAVIOR_DEFINITIONS[h_bool ? 1 : 0])
                                  : nullptr;
        auto c_ptr = create(h_bool, runtime_ptr);
        if (i < level.m_grazerStart && i % 5 == 0)
            c_ptr->setType(living_types().findCanonicalId("scout"));
        auto index = random(game_ptr->m_rng, static_cast<int>(free.size()));
        int position = free[index];
        free[index] = free.back();
        free.pop_back();
        c_ptr->m_id = game_ptr->m_nextId++;
        c_ptr->m_x = position % level.m_width;
        c_ptr->m_y = position / level.m_width;
        c_ptr->m_energy = 20 + random(game_ptr->m_rng, 15);
        c_ptr->m_thrift = random(game_ptr->m_rng, 3) - 1;
        game_ptr->m_creatures.push_back(c_ptr);
    }
    if (!game_ptr->m_creatures.empty())
        game_ptr->m_pTracked = game_ptr->m_creatures.front();
    return game_ptr;
}
} // namespace alife
