/** @file
 * @brief Seeded native terrain scenarios and level file generation.
 */
#include "scenarios/level_generation.hpp"
#include "simulation/random.hpp"
#include "persistence.hpp"

namespace alife {
std::shared_ptr<CLevel> generate(int kind, std::uint32_t seed) {
    auto level_ptr = memory::make_shared<CLevel>();
    level_ptr->m_seed = seed;
    auto rng = seed;
    level_ptr->m_title = kind == 0 ? "Maze" : kind == 1 ? "Meadow" : "Volcanic springs";
    level_ptr->m_ambientFood = kind == 2 ? 1 : 2;
    level_ptr->m_mutationRate = kind == 2 ? 15 : 8;
    level_ptr->m_hunterStart = kind == 0 ? 6 : 9;
    level_ptr->m_hunterLimit = kind == 0 ? 12 : kind == 1 ? 18 : 24;
    // Alternating openings in vertical walls make a connected maze.
    for (int x = 0; x < level_ptr->m_width; ++x) {
        if (x == 0 || x == level_ptr->m_width - 1) {
            for (int y = 0; y < level_ptr->m_height; ++y)
                place<CWall>(*level_ptr, x, y);
        } else {
            place<CWall>(*level_ptr, x, 0);
            place<CWall>(*level_ptr, x, level_ptr->m_height - 1);
            if (kind == 0 && x % 5 == 0) {
                int gap = (x / 5 % 2 ? 2 : level_ptr->m_height - 5) + random(rng, 2);
                for (int y = 1; y < level_ptr->m_height - 1; ++y)
                    if (y < gap || y >= gap + 3) {
                        auto wall_ptr = place<CWall>(*level_ptr, x, y);
                        if (y % 7 == 0 || y % 7 == 1) {
                            wall_ptr->setType(
                                wall_types().findCanonicalId(y % 7 == 0 ? "brittle" : "gate"));
                            wall_ptr->m_hp = wall_ptr->m_wallType->m_maxHp;
                        }
                    }
            }
        }
    }
    auto terrain = grid(*level_ptr);
    for (int y = 1; y < level_ptr->m_height - 1; ++y) {
        for (int x = 1; x < level_ptr->m_width - 1; ++x) {
            if (terrain[cell(*level_ptr, x, y)])
                continue;
            int roll = random(rng, 100);
            if (roll < (kind == 1 ? 30 : 19))
                place<CFood>(*level_ptr, x, y)->m_nutrition = 5 + random(rng, 10);
            else if (roll < (kind == 2 ? 42 : 34))
                place<CHazard>(*level_ptr, x, y)->m_damage = 2 + random(rng, 6);
            else if (roll < (kind == 2 ? 60 : 40))
                place<CSpring>(*level_ptr, x, y)->m_healing = 2 + random(rng, 5);
        }
    }
    validate(*level_ptr);
    return level_ptr;
}
void generate_files(const fs::path& directory, std::uint32_t seed) {
    fs::create_directories(directory);
    for (int kind = 0; kind < 3; ++kind) {
        auto level_ptr = generate(kind, seed + static_cast<std::uint32_t>(kind));
        save(directory / FILENAMES[kind], *level_ptr, true);
    }
}
} // namespace alife
