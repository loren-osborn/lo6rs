#include <lo6rs/reflection/enumeration.hpp>
#include <lo6rs/reflection/scalar_types.hpp>
#include <cstdlib>
using namespace lo6rs;
namespace {
enum class Choice : int { FIRST = -3, SECOND = 19 };
void check(bool value) {
    if (!value)
        std::abort();
}
} // namespace
int main() {
    auto type_ptr = enum_type<Choice>({{Choice::FIRST, {"first", "First Choice"}},
                                       {Choice::SECOND, {"second", "Second Choice"}}});
    const CType& type = *type_ptr;
    CCallStackDebugContext ctx;
    auto name = type.enumNameImpl(memory::any(Choice::SECOND), ctx);
    check(name.hasValue() && name.value() == "second");
    auto value = type.enumValueImpl("first", ctx);
    check(value.hasValue() && memory::any_cast<Choice>(value.value()) == Choice::FIRST);
    check(type.enumValueImpl("First Choice", ctx).getError()->code() ==
          ErrorCode::PROPERTY_RANGE_VIOLATION);
    check(type.enumNameImpl(memory::any(19), ctx).getError()->code() ==
          ErrorCode::INVALID_BOXED_PROPERTY_TYPE);
    check(type.enumNameImpl(memory::any(static_cast<Choice>(0)), ctx).getError()->code() ==
          ErrorCode::PROPERTY_RANGE_VIOLATION);
    check(integer_type<int>()->enumValueImpl("first", ctx).getError()->code() ==
          ErrorCode::UNSUPPORTED_PROPERTY_OPERATION);
    auto integral = enum_type<int>({{4, {"four", "Four"}}});
    auto integral_name = integral->enumNameImpl(memory::any(4), ctx);
    check(integral_name.hasValue() && integral_name.value() == "four");
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)type.enumValueImpl("missing", throwing);
    } catch (const CException& error) {
        caught = error.error().code() == ErrorCode::PROPERTY_RANGE_VIOLATION;
    }
    check(caught);
#endif
#if LO6RS_HAS_EXCEPTIONS
    check(type.enumName(memory::any(Choice::FIRST)) == "first");
    bool legacy_caught = false;
    try {
        (void)type.enumValue("missing");
    } catch (const std::out_of_range&) {
        legacy_caught = true;
    }
    check(legacy_caught);
#endif
}
