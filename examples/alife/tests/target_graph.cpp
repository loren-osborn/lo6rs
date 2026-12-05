/** @file
 * @brief Target identity and lifetime.
 */
#include "tests/contract_support.hpp"

namespace alife {
void test_target_graph() {
    CGame game;
    game.level = memory::make_shared<CLevel>();
    game.level->title = "Target test";
    game.level->grazer_start = game.level->hunter_start = 0;
    auto food = place<CFood>(*game.level, 5, 2);
    auto other_food = place<CFood>(*game.level, 1, 1);
    game.baseline = *clone_level(*game.level);
    auto spawn = [&](bool predator, int x, int y) {
        auto c = create(predator);
        c->id = game.next_id++;
        c->x = x;
        c->y = y;
        game.creatures.push_back(c);
        return c;
    };
    auto a = spawn(false, 2, 2), b = spawn(false, 2, 3), h = spawn(true, 1, 2);
    a->creature_target = h;
    b->creature_target = h;
    h->creature_target = a;
    a->food_target = food;
    b->food_target = food;
    validate(game);
    choose_targets(*a, game, *game.level);
    require(a->food_target.lock() == food, "existing food intention replaced by nearer food");
    require(target_bias(*a, 3, 2) > target_bias(*a, 2, 2), "food/threat steering ignored");
    require(target_bias(*h, 2, 2) > target_bias(*h, 1, 2), "pursuit steering ignored");
    for (auto f : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
        auto bytes = encode(game, *f, false);
        std::istringstream in(bytes, std::ios::binary);
        auto copy = decode<CGame>(in, *f, false);
        validate(*copy);
        auto x = copy->creatures[0], y = copy->creatures[1], predator = copy->creatures[2];
        auto patch = std::dynamic_pointer_cast<CFood>(copy->level->terrain[0]);
        require(x->creature_target.lock() == predator && y->creature_target.lock() == predator &&
                    predator->creature_target.lock() == x && x->food_target.lock() == patch &&
                    y->food_target.lock() == patch && patch != food && predator != h,
                "creature/food aliases did not resolve to reconstructed objects");
        patch->nutrition = 17;
        require(x->food_target.lock()->nutrition == 17 && y->food_target.lock()->nutrition == 17,
                "shared food mutation invisible through alias");
        // Use the actual LO6RS editor to select another existing object.
        editor::CSession session;
        session.bind("a", *x);
        session.bind("b", *y);
        session.bind("h", *predator);
        session.bind("food", *patch);
        session.bind("other", *copy->level->terrain[1]);
        session.select(*x);
        require(session.text("food_target") == "\"food\"", "editor cannot display reference");
        session.editText("food_target", "\"other\"");
        require(x->food_target.lock() == copy->level->terrain[1] && y->food_target.lock() == patch,
                "editing one intention modified another");
        session.undo();
        require(x->food_target.lock() == patch, "reference undo failed");
        session.redo();
        require(x->food_target.lock() == copy->level->terrain[1], "reference redo failed");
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
        copy->creatures.pop_back();
        require(dead.expired() && x->creature_target.expired() && y->creature_target.expired(),
                "target references prevented destruction");
    }
    (void)other_food;
}
} // namespace alife
