#include <lo6rs/static_enum_labels.hpp>
#include <lo6rs/static_enum.hpp>
#include <lo6rs/editor.hpp>
#include <iostream>
using namespace lo6rs;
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
enum class Mode : int { idle = 4, patrol = -3, attack = 20 };
inline constexpr StaticEnumLabels labels(std::array{EnumLabel{Mode::patrol, "patrol", "On Patrol"},
                                                    LO6RS_ENUM_LABEL(Mode, idle, "Idle"),
                                                    LO6RS_ENUM_LABEL(Mode, attack, "Attack")});
static_assert(labels.size() == 3 && labels.entries()[0].value == Mode::patrol);
static_assert(labels.find("idle") == Mode::idle && labels.find("On Patrol", true) == Mode::patrol);
static_assert(!labels.find("missing") && labels.name(Mode::attack, true) == "Attack");
static_assert(!labels.name(static_cast<Mode>(0)));
struct Actor : CObject {
    Mode mode = Mode::idle;
    LO6RS_DECLARE_CLASS(Actor, CObject);
};
LO6RS_BEGIN_CLASS(Actor, "Static Enum Actor") LO6RS_PROPERTY(mode, "Mode", enum_type(labels));
LO6RS_END_CLASS()
int main() {
    try {
        auto type = enum_type(labels);
        CHECK(type == enum_type(labels));
        CHECK(type->choices()[0].programmatic == "patrol" && type->choices()[1].human == "Idle");
        Actor a;
        editor::Session edit;
        edit.select(a);
        edit.edit_text("mode", "\"On Patrol\"");
        CHECK(a.mode == Mode::patrol && edit.undo() && a.mode == Mode::idle);
        THROWS(edit.edit_text("mode", "\"patrol\""));
        a.mode = Mode::attack;
        for (auto f : serialization::formats()) {
            std::stringstream out;
            serialization::write_object(out, a, *f);
            Actor b;
            serialization::read_object(out, b, *f);
            CHECK(b.mode == a.mode);
            if (f->human_readable)
                CHECK(out.str().find("Attack") != std::string::npos);
        }
        THROWS(edit.edit("mode", static_cast<Mode>(0)));
        CHECK(a.mode == Mode::attack);
        std::cout << "static enum PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
