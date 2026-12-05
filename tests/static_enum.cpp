#include <lo6rs/static_enum_labels.hpp>
#include <lo6rs/static_enum.hpp>
#include <lo6rs/editor.hpp>
#include <lo6rs/bitfield.hpp>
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
inline constexpr CStaticEnumLabels labels(std::array{CEnumLabel{Mode::patrol, "patrol", "On Patrol"},
                                                    LO6RS_ENUM_LABEL(Mode, idle, "Idle"),
                                                    LO6RS_ENUM_LABEL(Mode, attack, "Attack")});
static_assert(labels.size() == 3 && labels.entries()[0].value == Mode::patrol);
static_assert(labels.find("idle") == Mode::idle && labels.find("On Patrol", true) == Mode::patrol);
static_assert(!labels.find("missing") && labels.name(Mode::attack, true) == "Attack");
static_assert(!labels.name(static_cast<Mode>(0)));
enum class RevisedMode : int { idle = 20, patrol = 4, attack = -3 };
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
        // Same persistent choice names, different native codes and declaration order.
        auto revised = enum_type<RevisedMode>({{RevisedMode::attack, {"attack", "Attack"}},
                                               {RevisedMode::idle, {"idle", "Idle"}},
                                               {RevisedMode::patrol, {"patrol", "On Patrol"}}});
        auto old_packed = bitfield_type<unsigned>({{{"mode", "Mode"}, 0, 6, type}});
        auto new_packed = bitfield_type<unsigned>({{{"mode", "Mode"}, 2, 6, revised}});
        for (auto f : serialization::formats()) {
            std::stringstream encoded;
            type->write_value(encoded, Mode::attack, *f, {});
            CHECK(encoded.str().find(f->human_readable ? "Attack" : "attack") != std::string::npos);
            CHECK(memory::any_cast<RevisedMode>(revised->read_default(encoded, *f, {})) ==
                  RevisedMode::attack);
            std::stringstream packed;
            auto old_value =
                old_packed->bitfield_set(old_packed->default_value(), "mode", Mode::attack);
            old_packed->write_value(packed, old_value, *f, {});
            auto new_value = new_packed->read_default(packed, *f, {});
            CHECK(memory::any_cast<RevisedMode>(new_packed->bitfield_get(new_value, "mode")) ==
                  RevisedMode::attack);
            std::stringstream invalid;
            serialization::write_dispatch(static_cast<serialization::ConfiguredFormats*>(nullptr),
                                          *f, invalid, std::string("unknown"), {});
            THROWS(revised->read_default(invalid, *f, {}));
        }
        THROWS(edit.edit("mode", static_cast<Mode>(0)));
        CHECK(a.mode == Mode::attack);
        std::cout << "static enum PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
