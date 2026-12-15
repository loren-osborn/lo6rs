/** @file
 * @brief Habitat, pheromone and evolving trail starting worlds.
 */
#include "scenarios/worlds.hpp"
#include "persistence.hpp"
#include "simulation/rules.hpp"

namespace alife {
std::shared_ptr<CGame> ecology_demo() {
    auto game_ptr = memory::make_shared<CGame>();
    game_ptr->m_pLevel = memory::make_shared<CLevel>(12, 12);
    auto& level = *game_ptr->m_pLevel;
    level.m_title = "Color and habitat ecology";
    level.m_grazerStart = 2;
    level.m_hunterStart = 1;
    level.m_hunterLimit = 1;
    level.m_ambientFood = 1;
    auto zone_ptr = place<CFertilityZone>(level, 1, 1);
    zone_ptr->m_vertices = CPolygon<int>({{1, 1}, {9, 1}, {9, 3}, {3, 3}, {3, 9}, {1, 9}});
    zone_ptr->m_bonus = 3;
    game_ptr->m_pLandmark = zone_ptr;
    game_ptr->m_baseline = *clone_level(level);
    auto add = [&](bool predatory_bool, int x, int y, CColor color) {
        auto creature_ptr = std::dynamic_pointer_cast<CEcologicalCreature>(
            create(predatory_bool, &CEcologicalCreature::GetStaticClassInfo()));
        creature_ptr->m_id = game_ptr->m_nextId++;
        creature_ptr->m_x = x;
        creature_ptr->m_y = y;
        creature_ptr->m_color = color;
        creature_ptr->m_energy = 20;
        game_ptr->m_creatures.push_back(creature_ptr);
        return creature_ptr;
    };
    auto red_ptr = add(false, 2, 2, {255, 0, 0, 255});
    auto blue_ptr = add(false, 8, 8, {0, 0, 255, 255});
    auto predator_ptr = add(true, 8, 7, {255, 255, 0, 255});
    predator_ptr->m_preferredColor = red_ptr->m_color;
    red_ptr->m_pCompanion = blue_ptr.get();
    red_ptr->m_waypoint = CPoint<int>{2, 2};
    game_ptr->m_pTracked = red_ptr;
    validate(*game_ptr);
    return game_ptr;
}
// Exercise geometry, color, raw aliases and packed policies in actual behavior.
void initialize_trail_image(CTrailGame& game) {
    auto& image = game.m_trails;
    image.m_width = static_cast<unsigned>(game.m_pLevel->m_width);
    image.m_height = static_cast<unsigned>(game.m_pLevel->m_height);
    image.m_format = PixelFormat::INDEXED8;
    image.m_pixels.m_bytes.resize(image.m_width * image.m_height);
    for (int i = 0; i < 256; ++i) {
        image.m_palette.m_bytes.push_back(0);
        image.m_palette.m_bytes.push_back(static_cast<std::uint8_t>(i));
        image.m_palette.m_bytes.push_back(0);
        image.m_palette.m_bytes.push_back(255);
    }
}
std::shared_ptr<CTrailGame> trail_demo() {
    auto base_ptr = ecology_demo();
    auto game_ptr = memory::make_shared<CTrailGame>();
    // Transfer the existing independent baseline and world, retaining all aliases.
    static_cast<CGame&>(*game_ptr) = *base_ptr;
    initialize_trail_image(*game_ptr);
    validate(*game_ptr);
    return game_ptr;
}
std::shared_ptr<CTrailGame> evolving_trail_demo(std::uint32_t seed, TrailHabitat habitat) {
    auto game_ptr = memory::make_shared<CTrailGame>();
    game_ptr->m_pLevel = memory::make_shared<CLevel>(24, 18);
    auto& level = *game_ptr->m_pLevel;
    level.m_title = "Evolving scent ecology";
    level.m_grazerStart = 30;
    level.m_hunterStart = 5;
    level.m_hunterLimit = 10;
    level.m_ambientFood = 1;
    level.m_mutationRate = 25;
    level.m_seed = seed;
    game_ptr->m_rng = seed;
    game_ptr->m_sensitivity = 0.25;
    // Existing food cells provide shelter; fertile areas outside are exposed.
    for (int y : {3, 9, 15})
        for (int x : {3, 9, 15, 21}) {
            auto food_ptr = place<CFood>(level, x, y);
            food_ptr->m_nutrition = 4;
        }
    for (int x : {1, 13}) {
        auto area_ptr = place<CFertilityZone>(level, x, 1);
        area_ptr->m_vertices = CPolygon<int>({{x, 1}, {x + 9, 1}, {x + 9, 16}, {x, 16}});
        area_ptr->m_bonus = habitat == TrailHabitat::LEAN ? 1 : 2;
    }
    game_ptr->m_pLandmark = level.m_terrain.front();
    game_ptr->m_baseline = *clone_level(level);
    std::vector<int> free;
    for (int i = 0; i < level.m_width * level.m_height; ++i)
        free.push_back(i);
    for (int i = 0; i < level.m_grazerStart + level.m_hunterStart; ++i) {
        const bool h_bool = i >= level.m_grazerStart;
        auto c_ptr = std::dynamic_pointer_cast<CEvolvingTrailCreature>(
            create(h_bool, &CEvolvingTrailCreature::GetStaticClassInfo()));
        const auto n = random(game_ptr->m_rng, static_cast<int>(free.size()));
        const int p = free[n];
        free[n] = free.back();
        free.pop_back();
        c_ptr->m_id = game_ptr->m_nextId++;
        c_ptr->m_x = p % level.m_width;
        c_ptr->m_y = p / level.m_width;
        c_ptr->m_energy = 24;
        c_ptr->m_trailResponse = random(game_ptr->m_rng, 7) - 3;
        c_ptr->m_emission = h_bool ? 0 : random(game_ptr->m_rng, 4);
        c_ptr->m_color = h_bool ? CColor{255, 255, 0, 255} : CColor{0, 255, 0, 255};
        c_ptr->m_senses = 0;
        game_ptr->m_creatures.push_back(c_ptr);
    }
    game_ptr->m_pTracked = game_ptr->m_creatures.front();
    initialize_trail_image(*game_ptr);
    validate(*game_ptr);
    return game_ptr;
}
} // namespace alife
