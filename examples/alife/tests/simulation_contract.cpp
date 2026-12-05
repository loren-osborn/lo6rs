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
void corridor(CLevel& level) {
    level.m_width = level.m_height = 8;
    level.m_title = "Simulation contract";
    level.m_grazerStart = 1;
    level.m_hunterStart = 0;
    level.m_ambientFood = 0;
    level.m_mutationRate = 0;
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
            if (y != 3 || x < 2 || x > 3)
                place<CWall>(level, x, y);
}
std::shared_ptr<CGame> fixture() {
    auto game = memory::make_shared<CGame>();
    corridor(game->m_baseline);
    game->m_pLevel = memory::make_shared<CLevel>();
    corridor(*game->m_pLevel);
    auto parent = create(false);
    parent->m_id = game->m_nextId++;
    parent->m_x = 2;
    parent->m_y = 3;
    parent->m_energy = 36;
    game->m_creatures.push_back(parent);
    game->m_pTracked = parent;
    return game;
}
void test_turn_order() {
    auto game = fixture();
    auto other = fixture();
    advance(*game, 1);
    advance(*other, 1);
    require(game->m_generation == 1 && game->m_creatures.size() == 2 && game->m_nextId == 3,
            "newborn not published exactly once");
    const auto& parent = *game->m_creatures[0];
    const auto& child = *game->m_creatures[1];
    require(parent.m_age == 1 && child.m_age == 0 && parent.m_energy + child.m_energy == 35 &&
                parent.m_x != child.m_x && child.m_id == 2 && parent.m_id == 1,
            "birth or turn ordering changed");
    require(game->m_rng == other->m_rng && game->m_creatures.size() == other->m_creatures.size(),
            "seeded generation diverged");
    for (std::size_t i = 0; i < game->m_creatures.size(); ++i) {
        const auto& a = *game->m_creatures[i];
        const auto& b = *other->m_creatures[i];
        require(a.m_x == b.m_x && a.m_y == b.m_y && a.m_energy == b.m_energy && a.m_thrift == b.m_thrift,
                "native rule replay diverged");
    }
    require(game->m_baseline.m_terrain.front() != game->m_pLevel->m_terrain.front(),
            "simulation aliases original terrain");
}
void test_rejected_advance() {
    auto game = fixture();
    const auto before = game->m_rng;
    rejects([&] { advance(*game, -1); });
    rejects([&] { advance(*game, max_generation + 1); });
    require(game->m_generation == 0 && game->m_rng == before && game->m_creatures[0]->m_energy == 36,
            "invalid generation count mutated world");
    game->m_creatures[0]->m_x = 0;
    rejects([&] { advance(*game, 1); });
    require(game->m_generation == 0 && game->m_rng == before, "invalid world advanced");
}
void test_dead_membership() {
    auto game = fixture();
    auto dead = game->m_creatures.front(); // external owner keeps it alive
    dead->m_energy = 1;
    auto companion = std::dynamic_pointer_cast<CEcologicalCreature>(
        create(false, &CEcologicalCreature::staticClassInfo()));
    companion->m_id = game->m_nextId++;
    companion->m_x = 3;
    companion->m_y = 3;
    companion->m_energy = 20;
    companion->m_pCompanion = dead.get();
    game->m_creatures.push_back(companion);
    advance(*game, 1);
    require(dead->m_energy <= 0 && game->m_creatures.size() == 1 && game->m_creatures[0] == companion &&
                !companion->m_pCompanion && game->m_pTracked.lock() == companion,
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
