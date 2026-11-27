#include <lo6rs/editor.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::editor;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct Node : CObject {
    int x = 1;
    std::vector<int> values{2, 3};
    LO6RS_DECLARE_CLASS(Node, CObject);
};
LO6RS_BEGIN_CLASS(Node, "Transaction Node") LO6RS_PROPERTY(x, "X", integer_type<int>(0, 10));
LO6RS_PROPERTY(values, "Values", sequence_type<int>(integer_type<int>(0, 10)));
LO6RS_END_CLASS()
struct Controlled : CObject {
    int value = 1;
    bool block = false;
    Session* reenter = nullptr;
    LO6RS_DECLARE_CLASS(Controlled, CObject);
};
LO6RS_BEGIN_CLASS(Controlled, "Controlled")
builder->add_managed_property(Name{"value", "Value"}, &Controlled::value, integer_type<int>(0, 10),
                              [](Controlled& owner, const int& next) {
                                  if (next != owner.value && owner.block)
                                      throw std::runtime_error("blocked");
                                  if (next == 7 && owner.reenter)
                                      owner.reenter->clear_history();
                                  owner.value = next;
                              });
LO6RS_END_CLASS()
int main() {
    try {
        Node a, b;
        Session s;
        s.select(a);
        s.edit("x", 2);
        CHECK(s.undo() && a.x == 1);
        THROWS(s.transaction([&](Session& e) {
            e.edit("x", 3);
            e.select(b);
            e.insert_element("values", 1, 5);
            e.edit("x", 11);
        }));
        CHECK(a.x == 1 && b.x == 1 && b.values == std::vector<int>({2, 3}));
        CHECK(s.redo() && a.x == 2);
        s.transaction([&](Session& e) {
            e.select(a);
            e.edit("x", 4);
            e.edit("x", 5);
            e.select(b);
            e.insert_element("values", 0, 6);
        });
        CHECK(a.x == 5 && b.values == std::vector<int>({6, 2, 3}));
        CHECK(s.undo() && a.x == 2 && b.values == std::vector<int>({2, 3}));
        CHECK(s.redo() && a.x == 5 && b.values == std::vector<int>({6, 2, 3}));
        CHECK(s.undo());
        CHECK(s.undo() && a.x == 1);
        CHECK(!s.undo());
        CHECK(s.redo() && a.x == 2);
        s.transaction([](Session&) {});
        CHECK(s.redo() && a.x == 5);
        THROWS(s.transaction([&](Session& e) {
            e.select(a);
            e.edit("x", 9);
            e.transaction([](Session&) {});
        }));
        CHECK(a.x == 5);
        THROWS(s.transaction([&](Session& e) {
            e.select(a);
            e.edit("x", 8);
            e.undo();
        }));
        CHECK(a.x == 5);
        auto dying = std::make_unique<Node>();
        s.transaction([&](Session& e) {
            e.select(a);
            e.edit("x", 7);
            e.select(*dying);
            e.edit("x", 8);
        });
        dying.reset();
        THROWS(s.undo());
        CHECK(a.x == 7);
        // Generic values and native fields participate in the same history entry.
        Node g;
        serialization::Context c;
        c.unknown_fields = serialization::UnknownFieldPolicy::preserve;
        std::istringstream in(R"({"X"=1;"Values"=[2;2;3;];"Future"=42;})");
        serialization::read_object(in, g, serialization::format<serialization::Text>(), c);
        Session other;
        other.select(g);
        other.transaction([](Session& e) {
            e.edit("x", 9);
            e.edit_generic_text("Future", "99");
        });
        CHECK(g.x == 9 && g.generic_properties()[0].value.render() == "99");
        CHECK(other.undo() && g.x == 1 && g.generic_properties()[0].value.render() == "42");
        CHECK(other.redo() && g.x == 9 && g.generic_properties()[0].value.render() == "99");
        // A failing history replay must restore actual pre-replay values, not
        // necessarily the recorded values (native code may have changed them).
        Controlled first, second;
        Session replay;
        replay.transaction([&](Session& e) {
            e.select(first);
            e.edit("value", 5);
            e.select(second);
            e.edit("value", 6);
        });
        first.block = true;
        second.value = 9;
        THROWS(replay.undo());
        CHECK(first.value == 5 && second.value == 9);
        first.block = false;
        CHECK(replay.undo() && first.value == 1 && second.value == 1);
        second.block = true;
        THROWS(replay.redo());
        CHECK(first.value == 1 && second.value == 1);
        second.block = false;
        CHECK(replay.redo() && first.value == 5 && second.value == 6);
        // A native setter must not invalidate history while the editor applies it.
        replay.select(first);
        first.reenter = &replay;
        THROWS(replay.edit("value", 7));
        CHECK(first.value == 5);
        first.reenter = nullptr;
        CHECK(replay.undo() && first.value == 1 && second.value == 1);
        std::cout << "editor transactions PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
