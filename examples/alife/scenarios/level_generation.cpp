/** @file
 * @brief Seeded native terrain scenarios and level file generation.
 */
#include "scenarios/level_generation.hpp"
#include "simulation/random.hpp"
#include "persistence.hpp"

namespace alife {
std::shared_ptr<CLevel> generate(int kind, std::uint32_t seed) {
    auto level = memory::make_shared<CLevel>();
    level->seed = seed;
    auto rng = seed;
    level->title = kind == 0 ? "Maze" : kind == 1 ? "Meadow" : "Volcanic springs";
    level->ambient_food = kind == 2 ? 1 : 2;
    level->mutation_rate = kind == 2 ? 15 : 8;
    level->hunter_start = kind == 0 ? 6 : 9;
    level->hunter_limit = kind == 0 ? 12 : kind == 1 ? 18 : 24;
    // Alternating openings in vertical walls make a connected maze.
    for (int x = 0; x < level->width; ++x) {
        if (x == 0 || x == level->width - 1) {
            for (int y = 0; y < level->height; ++y)
                place<CWall>(*level, x, y);
        } else {
            place<CWall>(*level, x, 0);
            place<CWall>(*level, x, level->height - 1);
            if (kind == 0 && x % 5 == 0) {
                int gap = (x / 5 % 2 ? 2 : level->height - 5) + random(rng, 2);
                for (int y = 1; y < level->height - 1; ++y)
                    if (y < gap || y >= gap + 3) {
                        auto wall = place<CWall>(*level, x, y);
                        if (y % 7 == 0 || y % 7 == 1) {
                            wall->set_type(
                                wall_types().findCanonicalId(y % 7 == 0 ? "brittle" : "gate"));
                            wall->hp = wall->wall_type->max_hp;
                        }
                    }
            }
        }
    }
    auto terrain = grid(*level);
    for (int y = 1; y < level->height - 1; ++y) {
        for (int x = 1; x < level->width - 1; ++x) {
            if (terrain[cell(*level, x, y)])
                continue;
            int roll = random(rng, 100);
            if (roll < (kind == 1 ? 30 : 19))
                place<CFood>(*level, x, y)->nutrition = 5 + random(rng, 10);
            else if (roll < (kind == 2 ? 42 : 34))
                place<CHazard>(*level, x, y)->damage = 2 + random(rng, 6);
            else if (roll < (kind == 2 ? 60 : 40))
                place<CSpring>(*level, x, y)->healing = 2 + random(rng, 5);
        }
    }
    validate(*level);
    return level;
}
void generate_files(const fs::path& directory, std::uint32_t seed) {
    fs::create_directories(directory);
    for (int kind = 0; kind < 3; ++kind) {
        auto level = generate(kind, seed + static_cast<std::uint32_t>(kind));
        save(directory / filenames[kind], *level, true);
    }
}
} // namespace alife
