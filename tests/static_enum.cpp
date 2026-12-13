#include <lo6rs/static_enum_labels.hpp>
#include <lo6rs/static_enum.hpp>
#include <lo6rs/editor.hpp>
#include <lo6rs/bitfield.hpp>
#include <iostream>

namespace lo6rs_test_static_enum {

using namespace lo6rs;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                     \
    do {                                                                                           \
        bool caught_bool = false;                                                                  \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)
enum class Mode : int { IDLE = 4, PATROL = -3, ATTACK = 20 };
inline constexpr CStaticEnumLabels LABELS(std::array{
    CEnumLabel{Mode::PATROL, "patrol", "On Patrol"}, CEnumLabel{Mode::IDLE, "idle", "Idle"},
    CEnumLabel{Mode::ATTACK, "attack", "Attack"}});
static_assert(LABELS.size() == 3 && LABELS.entries()[0].m_value == Mode::PATROL);
static_assert(LABELS.find("idle") == Mode::IDLE && LABELS.find("On Patrol", true) == Mode::PATROL);
static_assert(!LABELS.find("missing") && LABELS.name(Mode::ATTACK, true) == "Attack");
static_assert(!LABELS.name(static_cast<Mode>(0)));
enum class RevisedMode : int { IDLE = 20, PATROL = 4, ATTACK = -3 };
struct CActor : CObject {
    Mode m_mode = Mode::IDLE;
    LO6RS_DECLARE_CLASS(CActor, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CActor, "Actor", "Static Enum Actor")
LO6RS_PROPERTY_NAMED(m_mode, "mode", "Mode", enum_type(LABELS));
LO6RS_END_CLASS()
int run() {
    try {
        auto type_ptr = enum_type(LABELS);
        LO6RS_TEST_CHECK(type_ptr == enum_type(LABELS));
        LO6RS_TEST_CHECK(type_ptr->choices()[0].m_programmatic == "patrol" &&
                         type_ptr->choices()[1].m_human == "Idle");
        CActor a;
        editor::CSession edit;
        edit.select(a);
        edit.editText("mode", "\"On Patrol\"");
        LO6RS_TEST_CHECK(a.m_mode == Mode::PATROL && edit.undo() && a.m_mode == Mode::IDLE);
        LO6RS_TEST_THROWS(edit.editText("mode", "\"patrol\""));
        a.m_mode = Mode::ATTACK;
        for (auto f_ptr : serialization::formats()) {
            std::stringstream out;
            serialization::write_object(out, a, *f_ptr);
            CActor b;
            serialization::read_object(out, b, *f_ptr);
            LO6RS_TEST_CHECK(b.m_mode == a.m_mode);
            if (f_ptr->m_bHumanReadable)
                LO6RS_TEST_CHECK(out.str().find("Attack") != std::string::npos);
        }
        // Same persistent choice names, different native codes and declaration order.
        auto revised_ptr = enum_type<RevisedMode>({{RevisedMode::ATTACK, {"attack", "Attack"}},
                                                   {RevisedMode::IDLE, {"idle", "Idle"}},
                                                   {RevisedMode::PATROL, {"patrol", "On Patrol"}}});
        auto old_packed_ptr = bitfield_type<unsigned>({{{"mode", "Mode"}, 0, 6, type_ptr}});
        auto new_packed_ptr = bitfield_type<unsigned>({{{"mode", "Mode"}, 2, 6, revised_ptr}});
        for (auto f_ptr : serialization::formats()) {
            std::stringstream encoded;
            type_ptr->writeValue(encoded, Mode::ATTACK, *f_ptr, {});
            LO6RS_TEST_CHECK(encoded.str().find(f_ptr->m_bHumanReadable ? "Attack" : "attack") !=
                             std::string::npos);
            LO6RS_TEST_CHECK(memory::any_cast<RevisedMode>(revised_ptr->readDefault(
                                 encoded, *f_ptr, {})) == RevisedMode::ATTACK);
            std::stringstream packed;
            auto old_value =
                old_packed_ptr->bitfieldSet(old_packed_ptr->defaultValue(), "mode", Mode::ATTACK);
            old_packed_ptr->writeValue(packed, old_value, *f_ptr, {});
            auto new_value = new_packed_ptr->readDefault(packed, *f_ptr, {});
            LO6RS_TEST_CHECK(memory::any_cast<RevisedMode>(new_packed_ptr->bitfieldGet(
                                 new_value, "mode")) == RevisedMode::ATTACK);
            std::stringstream invalid;
            serialization::write_dispatch(static_cast<serialization::ConfiguredFormats*>(nullptr),
                                          *f_ptr, invalid, std::string("unknown"), {});
            LO6RS_TEST_THROWS(revised_ptr->readDefault(invalid, *f_ptr, {}));
        }
        LO6RS_TEST_THROWS(edit.edit("mode", static_cast<Mode>(0)));
        LO6RS_TEST_CHECK(a.m_mode == Mode::ATTACK);
        std::cout << "static enum PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_static_enum

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_static_enum::run();
}
#endif
