/** @file
 * @brief Habitat, pheromone and evolving trail starting worlds.
 */
#include "scenarios/worlds.hpp"
#include "persistence.hpp"
#include "simulation/rules.hpp"

namespace alife {
std::shared_ptr<CGame> ecology_demo() {
    auto game = memory::make_shared<CGame>();
    game->level = memory::make_shared<CLevel>(12, 12);
    auto& level = *game->level;
    level.title = "Color and habitat ecology";
    level.grazer_start = 2;
    level.hunter_start = 1;
    level.hunter_limit = 1;
    level.ambient_food = 1;
    auto zone = place<CFertilityZone>(level, 1, 1);
    zone->vertices = {{1, 1}, {9, 1}, {9, 3}, {3, 3}, {3, 9}, {1, 9}};
    zone->bonus = 3;
    game->landmark = zone;
    game->baseline = *clone_level(level);
    auto add = [&](bool predatory, int x, int y, CRgba8 color) {
        auto creature = std::dynamic_pointer_cast<CEcologicalCreature>(
            create(predatory, &CEcologicalCreature::staticClassInfo()));
        creature->id = game->next_id++;
        creature->x = x;
        creature->y = y;
        creature->color = color;
        creature->energy = 20;
        game->creatures.push_back(creature);
        return creature;
    };
    auto red = add(false, 2, 2, {255, 0, 0, 255});
    auto blue = add(false, 8, 8, {0, 0, 255, 255});
    auto predator = add(true, 8, 7, {255, 255, 0, 255});
    predator->preferred_color = red->color;
    red->companion = blue.get();
    red->waypoint = CPoint2<int>{2, 2};
    game->tracked = red;
    validate(*game);
    return game;
}
// Exercise geometry, color, raw aliases and packed policies in actual behavior.
void initialize_trail_image(CTrailGame& game) {
    auto& image = game.trails;
    image.m_width = static_cast<unsigned>(game.level->width);
    image.m_height = static_cast<unsigned>(game.level->height);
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
    game->level = memory::make_shared<CLevel>(24, 18);
    auto& level = *game->level;
    level.title = "Evolving scent ecology";
    level.grazer_start = 30;
    level.hunter_start = 5;
    level.hunter_limit = 10;
    level.ambient_food = 1;
    level.mutation_rate = 25;
    level.seed = seed;
    game->rng = seed;
    game->sensitivity = 0.25;
    // Existing food cells provide shelter; fertile areas outside are exposed.
    for (int y : {3, 9, 15})
        for (int x : {3, 9, 15, 21}) {
            auto food = place<CFood>(level, x, y);
            food->nutrition = 4;
        }
    for (int x : {1, 13}) {
        auto area = place<CFertilityZone>(level, x, 1);
        area->vertices = {{x, 1}, {x + 9, 1}, {x + 9, 16}, {x, 16}};
        area->bonus = habitat == TrailHabitat::LEAN ? 1 : 2;
    }
    game->landmark = level.terrain.front();
    game->baseline = *clone_level(level);
    std::vector<int> free;
    for (int i = 0; i < level.width * level.height; ++i)
        free.push_back(i);
    for (int i = 0; i < level.grazer_start + level.hunter_start; ++i) {
        const bool h = i >= level.grazer_start;
        auto c = std::dynamic_pointer_cast<CEvolvingTrailCreature>(
            create(h, &CEvolvingTrailCreature::staticClassInfo()));
        const auto n = random(game->rng, static_cast<int>(free.size()));
        const int p = free[n];
        free[n] = free.back();
        free.pop_back();
        c->id = game->next_id++;
        c->x = p % level.width;
        c->y = p / level.width;
        c->energy = 24;
        c->trail_response = random(game->rng, 7) - 3;
        c->emission = h ? 0 : random(game->rng, 4);
        c->color = h ? CRgba8{255, 255, 0, 255} : CRgba8{0, 255, 0, 255};
        c->senses = 0;
        game->creatures.push_back(c);
    }
    game->tracked = game->creatures.front();
    initialize_trail_image(*game);
    validate(*game);
    return game;
}
} // namespace alife
