/** @file
 * @brief Habitat, pheromone and evolving trail starting worlds.
 */
#include "scenarios/worlds.hpp"
#include "persistence.hpp"
#include "simulation/rules.hpp"

namespace alife {
std::shared_ptr<CGame> ecology_demo() {
    auto game = memory::make_shared<CGame>();
    game->m_pLevel = memory::make_shared<CLevel>(12, 12);
    auto& level = *game->m_pLevel;
    level.m_title = "Color and habitat ecology";
    level.m_grazerStart = 2;
    level.m_hunterStart = 1;
    level.m_hunterLimit = 1;
    level.m_ambientFood = 1;
    auto zone = place<CFertilityZone>(level, 1, 1);
    zone->m_vertices = {{1, 1}, {9, 1}, {9, 3}, {3, 3}, {3, 9}, {1, 9}};
    zone->m_bonus = 3;
    game->m_pLandmark = zone;
    game->m_baseline = *clone_level(level);
    auto add = [&](bool predatory, int x, int y, CRgba8 color) {
        auto creature = std::dynamic_pointer_cast<CEcologicalCreature>(
            create(predatory, &CEcologicalCreature::staticClassInfo()));
        creature->m_id = game->m_nextId++;
        creature->m_x = x;
        creature->m_y = y;
        creature->m_color = color;
        creature->m_energy = 20;
        game->m_creatures.push_back(creature);
        return creature;
    };
    auto red = add(false, 2, 2, {255, 0, 0, 255});
    auto blue = add(false, 8, 8, {0, 0, 255, 255});
    auto predator = add(true, 8, 7, {255, 255, 0, 255});
    predator->m_preferredColor = red->m_color;
    red->m_pCompanion = blue.get();
    red->m_waypoint = CPoint2<int>{2, 2};
    game->m_pTracked = red;
    validate(*game);
    return game;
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
    auto base = ecology_demo();
    auto game = memory::make_shared<CTrailGame>();
    // Transfer the existing independent baseline and world, retaining all aliases.
    static_cast<CGame&>(*game) = *base;
    initialize_trail_image(*game);
    validate(*game);
    return game;
}
std::shared_ptr<CTrailGame> evolving_trail_demo(std::uint32_t seed, TrailHabitat habitat) {
    auto game = memory::make_shared<CTrailGame>();
    game->m_pLevel = memory::make_shared<CLevel>(24, 18);
    auto& level = *game->m_pLevel;
    level.m_title = "Evolving scent ecology";
    level.m_grazerStart = 30;
    level.m_hunterStart = 5;
    level.m_hunterLimit = 10;
    level.m_ambientFood = 1;
    level.m_mutationRate = 25;
    level.m_seed = seed;
    game->m_rng = seed;
    game->m_sensitivity = 0.25;
    // Existing food cells provide shelter; fertile areas outside are exposed.
    for (int y : {3, 9, 15})
        for (int x : {3, 9, 15, 21}) {
            auto food = place<CFood>(level, x, y);
            food->m_nutrition = 4;
        }
    for (int x : {1, 13}) {
        auto area = place<CFertilityZone>(level, x, 1);
        area->m_vertices = {{x, 1}, {x + 9, 1}, {x + 9, 16}, {x, 16}};
        area->m_bonus = habitat == TrailHabitat::LEAN ? 1 : 2;
    }
    game->m_pLandmark = level.m_terrain.front();
    game->m_baseline = *clone_level(level);
    std::vector<int> free;
    for (int i = 0; i < level.m_width * level.m_height; ++i)
        free.push_back(i);
    for (int i = 0; i < level.m_grazerStart + level.m_hunterStart; ++i) {
        const bool h = i >= level.m_grazerStart;
        auto c = std::dynamic_pointer_cast<CEvolvingTrailCreature>(
            create(h, &CEvolvingTrailCreature::staticClassInfo()));
        const auto n = random(game->m_rng, static_cast<int>(free.size()));
        const int p = free[n];
        free[n] = free.back();
        free.pop_back();
        c->m_id = game->m_nextId++;
        c->m_x = p % level.m_width;
        c->m_y = p / level.m_width;
        c->m_energy = 24;
        c->m_trailResponse = random(game->m_rng, 7) - 3;
        c->m_emission = h ? 0 : random(game->m_rng, 4);
        c->m_color = h ? CRgba8{255, 255, 0, 255} : CRgba8{0, 255, 0, 255};
        c->m_senses = 0;
        game->m_creatures.push_back(c);
    }
    game->m_pTracked = game->m_creatures.front();
    initialize_trail_image(*game);
    validate(*game);
    return game;
}
} // namespace alife
