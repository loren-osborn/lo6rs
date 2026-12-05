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
enum class Mode : int { IDLE = 4, PATROL = -3, ATTACK = 20 };
inline constexpr CStaticEnumLabels labels(std::array{CEnumLabel{Mode::PATROL, "patrol", "On Patrol"},
                                                    CEnumLabel{Mode::IDLE, "idle", "Idle"},
                                                    CEnumLabel{Mode::ATTACK, "attack", "Attack"}});
static_assert(labels.size() == 3 && labels.entries()[0].value == Mode::PATROL);
static_assert(labels.find("idle") == Mode::IDLE && labels.find("On Patrol", true) == Mode::PATROL);
static_assert(!labels.find("missing") && labels.name(Mode::ATTACK, true) == "Attack");
static_assert(!labels.name(static_cast<Mode>(0)));
enum class RevisedMode : int { IDLE = 20, PATROL = 4, ATTACK = -3 };
struct CActor : CObject {
    Mode mode = Mode::IDLE;
    LO6RS_DECLARE_CLASS(CActor, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CActor, "Actor", "Static Enum Actor") LO6RS_PROPERTY(mode, "Mode", enum_type(labels));
LO6RS_END_CLASS()
int main() {
    try {
        auto type = enum_type(labels);
        CHECK(type == enum_type(labels));
        CHECK(type->choices()[0].m_programmatic == "patrol" && type->choices()[1].m_human == "Idle");
        CActor a;
        editor::CSession edit;
        edit.select(a);
        edit.editText("mode", "\"On Patrol\"");
        CHECK(a.mode == Mode::PATROL && edit.undo() && a.mode == Mode::IDLE);
        THROWS(edit.editText("mode", "\"patrol\""));
        a.mode = Mode::ATTACK;
        for (auto f : serialization::formats()) {
            std::stringstream out;
            serialization::write_object(out, a, *f);
            CActor b;
            serialization::read_object(out, b, *f);
            CHECK(b.mode == a.mode);
            if (f->m_humanReadable)
                CHECK(out.str().find("Attack") != std::string::npos);
        }
        // Same persistent choice names, different native codes and declaration order.
        auto revised = enum_type<RevisedMode>({{RevisedMode::ATTACK, {"attack", "Attack"}},
                                               {RevisedMode::IDLE, {"idle", "Idle"}},
                                               {RevisedMode::PATROL, {"patrol", "On Patrol"}}});
        auto old_packed = bitfield_type<unsigned>({{{"mode", "Mode"}, 0, 6, type}});
        auto new_packed = bitfield_type<unsigned>({{{"mode", "Mode"}, 2, 6, revised}});
        for (auto f : serialization::formats()) {
            std::stringstream encoded;
            type->writeValue(encoded, Mode::ATTACK, *f, {});
            CHECK(encoded.str().find(f->m_humanReadable ? "Attack" : "attack") != std::string::npos);
            CHECK(memory::any_cast<RevisedMode>(revised->readDefault(encoded, *f, {})) ==
                  RevisedMode::ATTACK);
            std::stringstream packed;
            auto old_value =
                old_packed->bitfieldSet(old_packed->defaultValue(), "mode", Mode::ATTACK);
            old_packed->writeValue(packed, old_value, *f, {});
            auto new_value = new_packed->readDefault(packed, *f, {});
            CHECK(memory::any_cast<RevisedMode>(new_packed->bitfieldGet(new_value, "mode")) ==
                  RevisedMode::ATTACK);
            std::stringstream invalid;
            serialization::write_dispatch(static_cast<serialization::ConfiguredFormats*>(nullptr),
                                          *f, invalid, std::string("unknown"), {});
            THROWS(revised->readDefault(invalid, *f, {}));
        }
        THROWS(edit.edit("mode", static_cast<Mode>(0)));
        CHECK(a.mode == Mode::ATTACK);
        std::cout << "static enum PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
