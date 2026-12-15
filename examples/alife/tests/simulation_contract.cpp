/** @file
 * @brief Link and exercise the native simulation independently of the CLI and hosts.
 */
#include "simulation/rules.hpp"
#include <iostream>

namespace {
using namespace alife;

template <class Action> void rejects(Action action) {
    bool rejected_bool = false;
    try {
        action();
    } catch (const std::runtime_error&) {
        rejected_bool = true;
    }
    require(rejected_bool, "invalid simulation input accepted");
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
    auto game_ptr = memory::make_shared<CGame>();
    corridor(game_ptr->m_baseline);
    game_ptr->m_pLevel = memory::make_shared<CLevel>();
    corridor(*game_ptr->m_pLevel);
    auto parent_ptr = create(false);
    parent_ptr->m_id = game_ptr->m_nextId++;
    parent_ptr->m_x = 2;
    parent_ptr->m_y = 3;
    parent_ptr->m_energy = 36;
    game_ptr->m_creatures.push_back(parent_ptr);
    game_ptr->m_pTracked = parent_ptr;
    return game_ptr;
}
void test_turn_order() {
    auto game_ptr = fixture();
    auto other_ptr = fixture();
    advance(*game_ptr, 1);
    advance(*other_ptr, 1);
    require(game_ptr->m_generation == 1 && game_ptr->m_creatures.size() == 2 &&
                game_ptr->m_nextId == 3,
            "newborn not published exactly once");
    const auto& parent = *game_ptr->m_creatures[0];
    const auto& child = *game_ptr->m_creatures[1];
    require(parent.m_age == 1 && child.m_age == 0 && parent.m_energy + child.m_energy == 35 &&
                parent.m_x != child.m_x && child.m_id == 2 && parent.m_id == 1,
            "birth or turn ordering changed");
    require(game_ptr->m_rng == other_ptr->m_rng &&
                game_ptr->m_creatures.size() == other_ptr->m_creatures.size(),
            "seeded generation diverged");
    for (std::size_t i = 0; i < game_ptr->m_creatures.size(); ++i) {
        const auto& a = *game_ptr->m_creatures[i];
        const auto& b = *other_ptr->m_creatures[i];
        require(a.m_x == b.m_x && a.m_y == b.m_y && a.m_energy == b.m_energy &&
                    a.m_thrift == b.m_thrift,
                "native rule replay diverged");
    }
    require(game_ptr->m_baseline.m_terrain.front() != game_ptr->m_pLevel->m_terrain.front(),
            "simulation aliases original terrain");
}
void test_rejected_advance() {
    auto game_ptr = fixture();
    const auto before = game_ptr->m_rng;
    rejects([&] { advance(*game_ptr, -1); });
    rejects([&] { advance(*game_ptr, MAX_GENERATION + 1); });
    require(game_ptr->m_generation == 0 && game_ptr->m_rng == before &&
                game_ptr->m_creatures[0]->m_energy == 36,
            "invalid generation count mutated world");
    game_ptr->m_creatures[0]->m_x = 0;
    rejects([&] { advance(*game_ptr, 1); });
    require(game_ptr->m_generation == 0 && game_ptr->m_rng == before, "invalid world advanced");
}
void test_dead_membership() {
    auto game_ptr = fixture();
    auto dead_ptr = game_ptr->m_creatures.front(); // external owner keeps it alive
    dead_ptr->m_energy = 1;
    auto companion_ptr = std::dynamic_pointer_cast<CEcologicalCreature>(
        create(false, &CEcologicalCreature::GetStaticClassInfo()));
    companion_ptr->m_id = game_ptr->m_nextId++;
    companion_ptr->m_x = 3;
    companion_ptr->m_y = 3;
    companion_ptr->m_energy = 20;
    companion_ptr->m_pCompanion = dead_ptr.get();
    game_ptr->m_creatures.push_back(companion_ptr);
    advance(*game_ptr, 1);
    require(dead_ptr->m_energy <= 0 && game_ptr->m_creatures.size() == 1 &&
                game_ptr->m_creatures[0] == companion_ptr && !companion_ptr->m_pCompanion &&
                game_ptr->m_pTracked.lock() == companion_ptr,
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
