#include <lo6rs/reflection/scalar_types.hpp>
#include <lo6rs/reflection/array.hpp>
#include <lo6rs/reflection/sequence.hpp>
#include <lo6rs/reflection/optional.hpp>
#include <lo6rs/reflection/associative.hpp>
#include <lo6rs/reflection/variant.hpp>
#include <lo6rs/reflection/enumeration.hpp>
#include <lo6rs/runtime_value.hpp>
#include <lo6rs/bitfield.hpp>
#include <cstdlib>
#include <cstdio>
#include <source_location>

using namespace lo6rs;
namespace {
void check(bool condition, std::source_location loc = std::source_location::current()) {
    if (!condition) {
        std::fprintf(stderr, "failed at %u\n", loc.line());
        std::abort();
    }
}
template <class T> void expect_default(TypePtr type, const T& expected) {
    CCallStackDebugContext ctx;
    const auto boxed = type->defaultValueImpl(ctx);
    check(boxed.hasValue() && memory::any_cast<const T&>(boxed.value()) == expected);
    auto result = CRuntimeValue::createDefaultImpl(type, ctx);
    check(result.hasValue() && result.value().template get<T>() == expected);
}
// A custom descriptor that opted into value operations but not defaults must
// not silently acquire a zero/default construction contract.
class CNoResultDefault final : public CNativeTypeBase<int> {
public:
    bool supportsResultValueOperations() const noexcept override {
        return true;
    }
};
void test() {
    CCallStackDebugContext ctx;
    auto bounded = integer_type<int>(1, 10, 7);
    expect_default(bounded, 7);
    expect_default(enum_type<int>({{1, {"one", "One"}}, {3, {"three", "Three"}}}, 3), 3);
    expect_default(
        bitfield_type<std::uint16_t>(
            {CBitfieldField({"flag", "Flag"}, 0, 1, boolean_type(true)),
             CBitfieldField({"number", "Number"}, 1, 3, integer_type<unsigned>(0, 7, 3))}),
        std::uint16_t{7});
    expect_default(float_type<double>(1., 5., 2.), 2.);
    expect_default(boolean_type(true), true);
    expect_default(string_type(), std::string{});
    expect_default(value_type(std::string("hello")), std::string("hello"));
    expect_default(array_type<int, 3>(bounded), std::array<int, 3>{7, 7, 7});
    expect_default(array_type<int, 0>(bounded), std::array<int, 0>{});
    expect_default(sequence_type(bounded), std::vector<int>{});
    expect_default(optional_type(bounded), std::optional<int>{});
    expect_default(variant_type(bounded, string_type()),
                   std::variant<int, std::string>(std::in_place_index<0>, 7));
    expect_default(map_type(bounded, string_type()), std::map<int, std::string>{});
    auto result = CRuntimeValue::createDefaultImpl(bounded, ctx);
    check(result.hasValue());
    auto owned = detail::take_fresh_success(std::move(result));
    check(owned.assignImpl(9, ctx).hasValue());
    check(owned.resetImpl(ctx).hasValue() && owned.get<int>() == 7);
    int native = 9;
    check(bounded->resetValueImpl(&native, ctx).hasValue() && native == 7);
    check(bounded->resetValueImpl(nullptr, ctx).encounteredError());
    TypePtr custom = memory::make_shared<CNoResultDefault>();
    auto custom_value = CRuntimeValue::createImpl(custom, 42, ctx);
    check(custom_value.hasValue());
    auto custom_owned = detail::take_fresh_success(std::move(custom_value));
    const auto* address = custom_owned.address();
    auto failed_reset = custom_owned.resetImpl(ctx);
    check(failed_reset.encounteredError() &&
          failed_reset.getError()->code() == ErrorCode::UNSUPPORTED_PROPERTY_OPERATION);
    check(custom_owned.address() == address && custom_owned.get<int>() == 42);
    check(CRuntimeValue::createDefaultImpl(custom, ctx).encounteredError());
    check(array_type<int, 2>(memory::make_shared<CNoResultDefault>())
              ->defaultValueImpl(ctx)
              .encounteredError());

    check(CRuntimeValue::createDefaultImpl({}, ctx).encounteredError());
    check(CRuntimeValue::createDefaultImpl(void_type(), ctx).encounteredError());
    check(bounded->constructDefaultOwnedValueImpl(nullptr, ctx).encounteredError());
    check(bounded->copyConstructOwnedValueImpl(nullptr, owned.address(), ctx).encounteredError());
    auto string = value_type<std::pmr::string>(std::pmr::string(100, 'x'));
    auto pmr = CRuntimeValue::createDefaultImpl(string, ctx);
    check(pmr.hasValue() &&
          pmr.value().get<std::pmr::string>().get_allocator().resource() == memory::resource());
    auto copy = pmr.value().copyImpl(ctx);
    check(copy.hasValue() &&
          copy.value().get<std::pmr::string>().get_allocator().resource() == memory::resource());
}
} // namespace
int main() {
    test();
}
