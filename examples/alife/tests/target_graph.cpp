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
    auto food = place<CFood>(*game.m_pLevel, 5, 2);
    auto other_food = place<CFood>(*game.m_pLevel, 1, 1);
    game.m_baseline = *clone_level(*game.m_pLevel);
    auto spawn = [&](bool predator, int x, int y) {
        auto c = create(predator);
        c->m_id = game.m_nextId++;
        c->m_x = x;
        c->m_y = y;
        game.m_creatures.push_back(c);
        return c;
    };
    auto a = spawn(false, 2, 2), b = spawn(false, 2, 3), h = spawn(true, 1, 2);
    a->m_pCreatureTarget = h;
    b->m_pCreatureTarget = h;
    h->m_pCreatureTarget = a;
    a->m_pFoodTarget = food;
    b->m_pFoodTarget = food;
    validate(game);
    choose_targets(*a, game, *game.m_pLevel);
    require(a->m_pFoodTarget.lock() == food, "existing food intention replaced by nearer food");
    require(target_bias(*a, 3, 2) > target_bias(*a, 2, 2), "food/threat steering ignored");
    require(target_bias(*h, 2, 2) > target_bias(*h, 1, 2), "pursuit steering ignored");
    for (auto f : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
        auto bytes = encode(game, *f, false);
        std::istringstream in(bytes, std::ios::binary);
        auto copy = decode<CGame>(in, *f, false);
        validate(*copy);
        auto x = copy->m_creatures[0], y = copy->m_creatures[1], predator = copy->m_creatures[2];
        auto patch = std::dynamic_pointer_cast<CFood>(copy->m_pLevel->m_terrain[0]);
        require(x->m_pCreatureTarget.lock() == predator && y->m_pCreatureTarget.lock() == predator &&
                    predator->m_pCreatureTarget.lock() == x && x->m_pFoodTarget.lock() == patch &&
                    y->m_pFoodTarget.lock() == patch && patch != food && predator != h,
                "creature/food aliases did not resolve to reconstructed objects");
        patch->m_nutrition = 17;
        require(x->m_pFoodTarget.lock()->m_nutrition == 17 && y->m_pFoodTarget.lock()->m_nutrition == 17,
                "shared food mutation invisible through alias");
        // Use the actual LO6RS editor to select another existing object.
        editor::CSession session;
        session.bind("a", *x);
        session.bind("b", *y);
        session.bind("h", *predator);
        session.bind("food", *patch);
        session.bind("other", *copy->m_pLevel->m_terrain[1]);
        session.select(*x);
        require(session.text("food_target") == "\"food\"", "editor cannot display reference");
        session.editText("food_target", "\"other\"");
        require(x->m_pFoodTarget.lock() == copy->m_pLevel->m_terrain[1] && y->m_pFoodTarget.lock() == patch,
                "editing one intention modified another");
        session.undo();
        require(x->m_pFoodTarget.lock() == patch, "reference undo failed");
        session.redo();
        require(x->m_pFoodTarget.lock() == copy->m_pLevel->m_terrain[1], "reference redo failed");
        session.editText("creature_target", "\"a\"");
        bool rejected = false;
        try {
            validate(*copy);
        } catch (const std::runtime_error&) {
            rejected = true;
        }
        require(rejected, "self target accepted");
        session.undo();
        validate(*copy);
        // Neither a mutual weak reference nor editor bindings keep a dead target alive.
        std::weak_ptr<CCreature> dead = predator;
        predator.reset();
        copy->m_creatures.pop_back();
        require(dead.expired() && x->m_pCreatureTarget.expired() && y->m_pCreatureTarget.expired(),
                "target references prevented destruction");
    }
    (void)other_food;
}
} // namespace alife
