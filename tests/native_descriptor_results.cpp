#include <lo6rs/reflection/native_type.hpp>
#include <lo6rs/runtime_value.hpp>
#include <lo6rs/reflection/scalar_types.hpp>
#include <cstdio>
#include <cstdlib>
#include <source_location>
#include <sstream>

using namespace lo6rs;
namespace {
void check(bool good, std::source_location where = std::source_location::current()) {
    if (!good) {
        std::fprintf(stderr, "descriptor result failure on line %u\n", where.line());
        std::abort();
    }
}
} // namespace

int main() {
    CCallStackDebugContext ctx;
    check(CType::tryStaticClassInfo().encounteredError());
    check(tryCanonicalType<int>(nullptr).encounteredError());
    auto ptr = value_type<int>();
    auto same = tryCanonicalType<int>(memory::make_shared<CNativeType<int>>());
    check(same.hasValue() && same.value() == ptr);
    check(ptr->tryFallbackFromDouble(2.5).encounteredError());
    check(ptr->tryFallbackFromDouble(4).hasValue());
    check(ptr->tryFallbackFromWord(1ULL << 40).encounteredError());
    check(ptr->bitfieldMemberImpl("absent", ctx).encounteredError());
    const auto value = ptr->defaultValueImpl(ctx);
    check(value.hasValue() && *memory::any_cast<int>(value.getValue()) == 0);
    int target = 42;
    check(ptr->assignValueImpl(&target, memory::any(true), ctx).encounteredError());
    check(target == 42);
    check(ptr->assignValueImpl(&target, memory::any(17), ctx).hasValue());
    check(target == 17);
    check(ptr->assignValueImpl(nullptr, memory::any(2), ctx).encounteredError());
    check(ptr->resetValueImpl(&target, ctx).hasValue() && target == 0);
    const int source = 23;
    check(ptr->assignNativeValueImpl(&target, &source, ctx).hasValue() && target == 23);
    check(ptr->assignNativeValueImpl(&target, &target, ctx).hasValue() && target == 23);
    check(ptr->assignNativeValueImpl(&target, nullptr, ctx).encounteredError() && target == 23);
    check(ptr->restoreNativeValueImpl(nullptr, &source, ctx).encounteredError());
    const int snapshot = 5;
    check(ptr->restoreNativeValueImpl(&target, &snapshot, ctx).hasValue() && target == 5);
    const auto strings = value_type<std::string>();
    std::string text = "before";
    const std::string replacement = "after";
    check(strings->assignNativeValueImpl(&text, &replacement, ctx).hasValue() && text == "after");
    check(strings->restoreNativeValueImpl(&text, &text, ctx).hasValue() && text == "after");
    auto created = CRuntimeValue::createImpl(ptr, memory::any(7), ctx);
    check(created.hasValue());
    auto runtime = detail::take_fresh_success(std::move(created));
    auto typed = runtime.getImpl<int>(ctx);
    check(typed.hasValue() && *typed.value() == 7);
    check(runtime.getImpl<float>(ctx).encounteredError());
    check(runtime.typeImpl(ctx).hasValue());
    auto moved = std::move(runtime);
    check(runtime.typeImpl(ctx).encounteredError() && runtime.getImpl<int>(ctx).encounteredError());
    check(moved.assignImpl(memory::any(9), ctx).hasValue());
    const auto updated = moved.getImpl<int>(ctx);
    check(updated.hasValue() && *updated.value() == 9);
    check(tryIntegerType<int>(10, 1).encounteredError());
    check(tryIntegerType<int>(1, 10, 0).encounteredError());
    const auto range = tryIntegerType<int>(1, 10, 3);
    check(range.hasValue());
    auto bounded = CRuntimeValue::createDefaultImpl(range.value(), ctx);
    check(bounded.hasValue());
    const auto initial = bounded.value().getImpl<int>(ctx);
    check(initial.hasValue() && *initial.value() == 3);
    check(tryFloatType<double>(1.0, -1.0).encounteredError());
    check(tryFloatType<double>(-1.0, 1.0, std::numeric_limits<double>::quiet_NaN())
              .encounteredError());
    const auto floats = tryFloatType<double>(-1.0, 1.0, 0.5);
    check(floats.hasValue());
    const auto fraction = CRuntimeValue::createDefaultImpl(floats.value(), ctx);
    check(fraction.hasValue());
    const auto initial_fraction = fraction.value().getImpl<double>(ctx);
    check(initial_fraction.hasValue() && *initial_fraction.value() == 0.5);
    check(value_type<void>()->defaultValueImpl(ctx).encounteredError());
}
