/** @file
 * @brief Link and exercise the native simulation independently of the CLI and hosts.
 */
#include "simulation/rules.hpp"
#include <iostream>

namespace {
using namespace alife;

template <class Action> void rejects(Action action) {
    bool rejected = false;
    try {
        action();
    } catch (const std::runtime_error&) {
        rejected = true;
    }
    require(rejected, "invalid simulation input accepted");
}

// A deliberately small fixture with exactly two open cells. Separate native
// objects are used for the baseline and live terrain, just as in a saved game.
void corridor(Level& level) {
    level.width = level.height = 8;
    level.title = "Simulation contract";
    level.grazer_start = 1;
    level.hunter_start = 0;
    level.ambient_food = 0;
    level.mutation_rate = 0;
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
            if (y != 3 || x < 2 || x > 3)
                place<Wall>(level, x, y);
}
std::shared_ptr<Game> fixture() {
    auto game = memory::make_shared<Game>();
    corridor(game->baseline);
    game->level = memory::make_shared<Level>();
    corridor(*game->level);
    auto parent = create(false);
    parent->id = game->next_id++;
    parent->x = 2;
    parent->y = 3;
    parent->energy = 36;
    game->creatures.push_back(parent);
    game->tracked = parent;
    return game;
}
void test_turn_order() {
    auto game = fixture();
    auto other = fixture();
    advance(*game, 1);
    advance(*other, 1);
    require(game->generation == 1 && game->creatures.size() == 2 && game->next_id == 3,
            "newborn not published exactly once");
    const auto& parent = *game->creatures[0];
    const auto& child = *game->creatures[1];
    require(parent.age == 1 && child.age == 0 && parent.energy + child.energy == 35 &&
                parent.x != child.x && child.id == 2 && parent.id == 1,
            "birth or turn ordering changed");
    require(game->rng == other->rng && game->creatures.size() == other->creatures.size(),
            "seeded generation diverged");
    for (std::size_t i = 0; i < game->creatures.size(); ++i) {
        const auto& a = *game->creatures[i];
        const auto& b = *other->creatures[i];
        require(a.x == b.x && a.y == b.y && a.energy == b.energy && a.thrift == b.thrift,
                "native rule replay diverged");
    }
    require(game->baseline.terrain.front() != game->level->terrain.front(),
            "simulation aliases original terrain");
}
void test_rejected_advance() {
    auto game = fixture();
    const auto before = game->rng;
    rejects([&] { advance(*game, -1); });
    rejects([&] { advance(*game, max_generation + 1); });
    require(game->generation == 0 && game->rng == before && game->creatures[0]->energy == 36,
            "invalid generation count mutated world");
    game->creatures[0]->x = 0;
    rejects([&] { advance(*game, 1); });
    require(game->generation == 0 && game->rng == before, "invalid world advanced");
}
void test_dead_membership() {
    auto game = fixture();
    auto dead = game->creatures.front(); // external owner keeps it alive
    dead->energy = 1;
    auto companion = std::dynamic_pointer_cast<EcologicalCreature>(
        create(false, &EcologicalCreature::static_class_info()));
    companion->id = game->next_id++;
    companion->x = 3;
    companion->y = 3;
    companion->energy = 20;
    companion->companion = dead.get();
    game->creatures.push_back(companion);
    advance(*game, 1);
    require(dead->energy <= 0 && game->creatures.size() == 1 &&
                game->creatures[0] == companion && !companion->companion &&
                game->tracked.lock() == companion,
            "dead native relationship survived removal");
}
} // namespace

int main() try {
    alife::init_prototypes();
    test_turn_order();
    test_rejected_advance();
    test_dead_membership();
    std::cout << "ALife independent simulation contract PASS\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
