/** @file
 * @brief Target identity and lifetime.
 */
#include "tests/contract_support.hpp"

namespace alife {
void test_target_graph() {
    CGame game;
    game.m_pLevel = memory::make_shared<CLevel>();
    game.m_pLevel->m_title = "Target test";
    game.m_pLevel->m_grazerStart = game.m_pLevel->m_hunterStart = 0;
    auto food_ptr = place<CFood>(*game.m_pLevel, 5, 2);
    auto other_food_ptr = place<CFood>(*game.m_pLevel, 1, 1);
    game.m_baseline = *clone_level(*game.m_pLevel);
    auto spawn = [&](bool predator_bool, int x, int y) {
        auto c_ptr = create(predator_bool);
        c_ptr->m_id = game.m_nextId++;
        c_ptr->m_x = x;
        c_ptr->m_y = y;
        game.m_creatures.push_back(c_ptr);
        return c_ptr;
    };
    auto a_ptr = spawn(false, 2, 2), b_ptr = spawn(false, 2, 3), h_ptr = spawn(true, 1, 2);
    a_ptr->m_pCreatureTarget = h_ptr;
    b_ptr->m_pCreatureTarget = h_ptr;
    h_ptr->m_pCreatureTarget = a_ptr;
    a_ptr->m_pFoodTarget = food_ptr;
    b_ptr->m_pFoodTarget = food_ptr;
    validate(game);
    choose_targets(*a_ptr, game, *game.m_pLevel);
    require(a_ptr->m_pFoodTarget.lock() == food_ptr,
            "existing food intention replaced by nearer food");
    require(target_bias(*a_ptr, 3, 2) > target_bias(*a_ptr, 2, 2), "food/threat steering ignored");
    require(target_bias(*h_ptr, 2, 2) > target_bias(*h_ptr, 1, 2), "pursuit steering ignored");
    for (auto f_ptr : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
        auto bytes = encode(game, *f_ptr, false);
        std::istringstream in(bytes, std::ios::binary);
        auto copy_ptr = decode<CGame>(in, *f_ptr, false);
        validate(*copy_ptr);
        auto x_ptr = copy_ptr->m_creatures[0], y_ptr = copy_ptr->m_creatures[1],
             predator_ptr = copy_ptr->m_creatures[2];
        auto patch_ptr = std::dynamic_pointer_cast<CFood>(copy_ptr->m_pLevel->m_terrain[0]);
        require(x_ptr->m_pCreatureTarget.lock() == predator_ptr &&
                    y_ptr->m_pCreatureTarget.lock() == predator_ptr &&
                    predator_ptr->m_pCreatureTarget.lock() == x_ptr &&
                    x_ptr->m_pFoodTarget.lock() == patch_ptr &&
                    y_ptr->m_pFoodTarget.lock() == patch_ptr && patch_ptr != food_ptr &&
                    predator_ptr != h_ptr,
                "creature/food aliases did not resolve to reconstructed objects");
        patch_ptr->m_nutrition = 17;
        require(x_ptr->m_pFoodTarget.lock()->m_nutrition == 17 &&
                    y_ptr->m_pFoodTarget.lock()->m_nutrition == 17,
                "shared food mutation invisible through alias");
        // Use the actual LO6RS editor to select another existing object.
        editor::CSession session;
        session.bind("a", *x_ptr);
        session.bind("b", *y_ptr);
        session.bind("h", *predator_ptr);
        session.bind("food", *patch_ptr);
        session.bind("other", *copy_ptr->m_pLevel->m_terrain[1]);
        session.select(*x_ptr);
        require(session.text("food_target") == "\"food\"", "editor cannot display reference");
        session.editText("food_target", "\"other\"");
        require(x_ptr->m_pFoodTarget.lock() == copy_ptr->m_pLevel->m_terrain[1] &&
                    y_ptr->m_pFoodTarget.lock() == patch_ptr,
                "editing one intention modified another");
        session.undo();
        require(x_ptr->m_pFoodTarget.lock() == patch_ptr, "reference undo failed");
        session.redo();
        require(x_ptr->m_pFoodTarget.lock() == copy_ptr->m_pLevel->m_terrain[1],
                "reference redo failed");
        session.editText("creature_target", "\"a\"");
        bool rejected_bool = false;
        try {
            validate(*copy_ptr);
        } catch (const std::runtime_error&) {
            rejected_bool = true;
        }
        require(rejected_bool, "self target accepted");
        session.undo();
        validate(*copy_ptr);
        // Neither a mutual weak reference nor editor bindings keep a dead target alive.
        std::weak_ptr<CCreature> dead_ptr = predator_ptr;
        predator_ptr.reset();
        copy_ptr->m_creatures.pop_back();
        require(dead_ptr.expired() && x_ptr->m_pCreatureTarget.expired() &&
                    y_ptr->m_pCreatureTarget.expired(),
                "target references prevented destruction");
    }
    (void)other_food_ptr;
}
} // namespace alife
