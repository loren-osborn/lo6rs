#include <lo6rs/bitfield.hpp>
#include <lo6rs/reflection/scalar_types.hpp>
#include <lo6rs/reflection/enumeration.hpp>
#include <cstdlib>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool good) {
    if (!good)
        std::abort();
}
void testValues() {
    auto type = bitfield_type<std::uint16_t>(
        {CBitfieldField({"flag", "Flag"}, 0, 1, value_type<bool>()),
         CBitfieldField({"signed", "Signed"}, 1, 4, integer_type<int>(-16, 15)),
         CBitfieldField({"limited", "Limited"}, 5, 3, integer_type<unsigned>(0, 5))});
    CCallStackDebugContext ctx;
    const auto& bits = *type;
    check(bits.supportsResultValueOperations());
    auto member = bits.bitfieldMemberImpl("signed", ctx);
    check(member.hasValue() && member.value()->m_width == 4);
    check(bits.bitfieldMemberImpl("missing", ctx).encounteredError());
    check(integer_type<int>()->bitfieldGetImpl(memory::any(0), "x", ctx).encounteredError());
    memory::any initial = std::uint16_t{1};
    auto changed = bits.bitfieldSetImpl(initial, "signed", -8, ctx);
    check(changed.hasValue() && memory::any_cast<std::uint16_t>(changed.value()) == 17);
    auto got = bits.bitfieldGetImpl(changed.value(), "signed", ctx);
    check(got.hasValue() && memory::any_cast<int>(got.value()) == -8);
    check(memory::any_cast<std::uint16_t>(initial) == 1);
    for (int v : {-9, 8}) {
        auto bad = bits.bitfieldSetImpl(initial, "signed", v, ctx);
        check(bad.encounteredError() &&
              bad.getError()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION);
    }
    auto bad = bits.bitfieldSetImpl(initial, "limited", 6u, ctx);
    check(bad.encounteredError() && bad.getError()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION);
    check(bits.bitfieldGetImpl(memory::any(std::uint16_t{0x8000}), "flag", ctx).encounteredError());
    check(
        bits.bitfieldGetImpl(memory::any(std::uint16_t{7u << 5}), "flag", ctx).encounteredError());
    check(bits.bitfieldSetImpl(initial, "missing", true, ctx).encounteredError());
    check(bits.bitfieldSetImpl(initial, "flag", 1, ctx).encounteredError());
    check(bits.bitfieldGetImpl(memory::any(1), "flag", ctx).encounteredError());
    std::uint16_t target = 1;
    check(bits.assignValueImpl(&target, changed.value(), ctx).hasValue() && target == 17);
    check(
        bits.assignValueImpl(&target, memory::any(std::uint16_t{0x8000}), ctx).encounteredError() &&
        target == 17);
    check(bits.restoreValueImpl(&target, memory::any(std::uint16_t{0x8000}), ctx).hasValue() &&
          target == 0x8000);
    for (auto f : formats()) {
        if (f->m_bHumanReadable)
            continue;
        std::uint16_t value = 17;
        std::ostringstream out, expected;
        check(bits.supportsResultIO(*f, {}));
        check(bits.writeImpl(out, &value, *f, {}, ctx).hasValue());
        check(write_dispatch_impl(*f, expected, value, {}, ctx).hasValue() &&
              expected.str() == out.str());
        std::istringstream input(out.str());
        check(bits.readImpl(input, &target, *f, {}, ctx).hasValue() && target == 17);
        std::ostringstream invalid;
        check(write_dispatch_impl(*f, invalid, std::uint16_t{0x8000}, {}, ctx).hasValue());
        std::istringstream malformed(invalid.str());
        check(bits.readImpl(malformed, &target, *f, {}, ctx).encounteredError() && target == 17);
    }
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)bits.bitfieldSetImpl(initial, "signed", 8, throwing);
    } catch (const CException& e) {
        caught = e.error().code() == ErrorCode::PROPERTY_RANGE_VIOLATION;
    }
    check(caught);
#endif
}
void testNamed() {
    enum class Mode : int { LOW = -2, HIGH = 3 };
    auto type = bitfield_type<std::uint16_t>(
        {CBitfieldField(
             {"mode", "Mode"}, 0, 3,
             enum_type<Mode>({{Mode::LOW, {"low", "Low"}}, {Mode::HIGH, {"high", "High"}}})),
         CBitfieldField({"flag", "Flag"}, 3, 1, value_type<bool>())});
    CCallStackDebugContext ctx;
    std::uint16_t value = 11;
    for (auto f : formats()) {
        check(type->supportsResultIO(*f, {}));
        std::ostringstream out;
        check(type->writeImpl(out, &value, *f, {}, ctx).hasValue());
        if (f->m_bHumanReadable || f->m_bNamedEnumerations)
            check(out.str().find(f->m_bHumanReadable ? "High" : "high") != std::string::npos);
        std::uint16_t target = 6;
        std::istringstream input(out.str());
        check(type->readImpl(input, &target, *f, {}, ctx).hasValue() && target == value);
        for (std::size_t i = 0; i < out.str().size(); ++i) {
            target = 6;
            std::istringstream truncated(out.str().substr(0, i));
            check(type->readImpl(truncated, &target, *f, {}, ctx).encounteredError() &&
                  target == 6);
        }
    }
    const auto& text = format<CText>();
    std::istringstream reordered("{\"Flag\" = true; \"Mode\" = \"High\";}");
    std::uint16_t target = 6;
    check(type->readImpl(reordered, &target, text, {}, ctx).hasValue() && target == 11);
    for (const char* bad : {"{\"Mode\" = \"High\";}", "{\"Mode\" = \"High\"; \"Mode\" = \"Low\";}",
                            "{\"Mode\" = \"Unknown\"; \"Flag\" = true;}",
                            "{\"Other\" = true; \"Mode\" = \"Low\";}"}) {
        std::istringstream input(bad);
        check(type->readImpl(input, &target, text, {}, ctx).encounteredError() && target == 11);
    }
    CContext limited;
    limited.limits().m_maxDepth = 1;
    std::ostringstream bad_out;
    check(type->writeImpl(bad_out, &value, text, limited, ctx).encounteredError() &&
          bad_out.str().empty());
}

} // namespace
int main() {
    testValues();
    testNamed();
}
