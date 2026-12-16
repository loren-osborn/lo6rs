#include <ilcpl/ilcpl.hpp>
#include <array>
#include <cstdio>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif
#define ILCPL_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__)) {                                                                      \
            std::fprintf(stderr, "callable check failed at %d: %s\n", __LINE__, #__VA_ARGS__);     \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)
using namespace ilcpl;
static CInvocationResult number(int n) {
    return {BoundaryValue{CNumber{std::int64_t{n}, {}}},
            InvocationError::NONE,
            {},
            ConversionError::NONE};
}
static int run_callback(CCallableHandle callback, int n) {
    const std::array<BoundaryValue, 1> args{CNumber{std::int64_t{n}, {}}};
    auto result = invoke_callable(callback, args);
    if (!result || !result.m_value)
        return -1;
    const auto converted = convert<int>(*result.m_value);
    return converted ? *converted.m_value : -2;
}
template <class F>
concept SafeAdaptedReference = requires(F fn) { CAdaptedCallable<const int&()>::bind(fn); };
static_assert(!SafeAdaptedReference<decltype([] { return 1; })>);
static_assert(SafeAdaptedReference<decltype([]() -> const int& {
    static const int VALUE = 1;
    return VALUE;
})>);
int main() {
    CTypeCatalog types;
    CCallableDirectory functions;
    int calls = 0;
    auto first = make_callable([&](std::span<const BoundaryValue> args,
                                   std::pmr::memory_resource*) {
        ++calls;
        if (args.size() != 1)
            return CInvocationResult{{}, InvocationError::WRONG_ARITY, {}, ConversionError::NONE};
        auto n = convert<int>(args[0]);
        if (!n)
            return CInvocationResult{{}, InvocationError::ARGUMENT_CONVERSION, 0, n.m_error};
        return number(*n.m_value + 1);
    });
    ILCPL_TEST_CHECK(first && first.id() != 0);
    ILCPL_TEST_CHECK(functions.set("step", first));
    ILCPL_TEST_CHECK(!functions.set("", first));
    ILCPL_TEST_CHECK(!functions.set("invalid", {}));
    auto retained = CScriptFunction<int(int)>::bind(types, first);
    auto named = CScriptFunction<int(int)>::bindNamed(types, functions, "step");
    ILCPL_TEST_CHECK(retained.signature().m_parameters[0].m_pType->id() == type_id<int>());
    ILCPL_TEST_CHECK(retained.signature().m_pReturnType->id() == type_id<int>());
    ILCPL_TEST_CHECK(retained.invoke(5).m_value == 6);
    ILCPL_TEST_CHECK(named.invoke(5).m_value == 6 && calls == 2);
    auto replacement = make_callable(
        [](std::span<const BoundaryValue>, std::pmr::memory_resource*) { return number(9); });
    ILCPL_TEST_CHECK(replacement.id() != first.id());
    ILCPL_TEST_CHECK(functions.set("step", replacement));
    ILCPL_TEST_CHECK(named.invoke(5).m_value == 9);
    ILCPL_TEST_CHECK(retained.invoke(5).m_value == 6 && calls == 3);
    ILCPL_TEST_CHECK(functions.remove("step") && !functions.remove("step"));
    ILCPL_TEST_CHECK(named.invoke(5).m_error == InvocationError::INVALID_CALLABLE);
    ILCPL_TEST_CHECK(retained.invoke(5).m_value == 6);
    const auto callback = CFunction::bind<&run_callback>(types);
    const std::array<BoundaryValue, 2> arguments{first, CNumber{std::int64_t{7}, {}}};
    const auto result = callback.invoke(arguments);
    ILCPL_TEST_CHECK(result && convert<int>(*result.m_value).m_value == 8);
    ILCPL_TEST_CHECK(
        callback.invoke(std::array<BoundaryValue, 2>{CNull{}, arguments[1]}).m_argumentIndex == 0);
    ILCPL_TEST_CHECK(invoke_callable({}, {}).m_error == InvocationError::INVALID_CALLABLE);
    auto text =
        make_callable([](std::span<const BoundaryValue>, std::pmr::memory_resource* resource_ptr) {
            return CInvocationResult{BoundaryValue{std::pmr::string("56.0", resource_ptr)},
                                     InvocationError::NONE,
                                     {},
                                     ConversionError::NONE};
        });
    ILCPL_TEST_CHECK(CScriptFunction<int()>::bind(types, text).invoke().m_error ==
                     InvocationError::RETURN_CONVERSION);
    ILCPL_TEST_CHECK(CScriptFunction<double()>::bind(types, text).invoke().m_value == 56.0);
    ILCPL_TEST_CHECK(CScriptFunction<std::pmr::string()>::bind(types, text).invoke().m_value ==
                     std::pmr::string("56.0"));
    auto empty = make_callable([](std::span<const BoundaryValue>, std::pmr::memory_resource*) {
        return CInvocationResult{};
    });
    ILCPL_TEST_CHECK(CScriptFunction<void()>::bind(types, empty).invoke());
    ILCPL_TEST_CHECK(CScriptFunction<int()>::bind(types, empty).invoke().m_error ==
                     InvocationError::MISSING_RESULT);
    ILCPL_TEST_CHECK(CScriptFunction<void()>::bind(types, text).invoke().m_error ==
                     InvocationError::UNEXPECTED_RESULT);
    auto failed =
        make_callable([](std::span<const BoundaryValue>, std::pmr::memory_resource* resource_ptr) {
            CInvocationResult result;
            result.m_error = InvocationError::SCRIPT_EXCEPTION;
            result.m_message.emplace("script failed", resource_ptr);
            return result;
        });
    auto error = CScriptFunction<int()>::bind(types, failed).invoke();
    ILCPL_TEST_CHECK(!error && error.m_error == InvocationError::SCRIPT_EXCEPTION &&
                     error.m_message == std::pmr::string("script failed"));
    ILCPL_TEST_CHECK(script_error_category(error.m_error) == ScriptErrorCategory::RUNTIME_ERROR);
    ILCPL_TEST_CHECK(script_error_category(InvocationError::ARGUMENT_CONVERSION) ==
                     ScriptErrorCategory::TYPE_ERROR);
    ILCPL_TEST_CHECK(script_error_category(InvocationError::INVALID_RECEIVER) ==
                     ScriptErrorCategory::REFERENCE_ERROR);
    ILCPL_TEST_CHECK(script_error_category(InvocationError::AMBIGUOUS_OVERLOAD) ==
                     ScriptErrorCategory::TYPE_ERROR);
    ILCPL_TEST_CHECK(script_error_category(InvocationError::NONE) == ScriptErrorCategory::NONE);
    ILCPL_TEST_CHECK(error.m_conversionError == ConversionError::NONE);
    ILCPL_TEST_CHECK(CScriptFunction<int()>::bind(types, text).invoke().m_conversionError ==
                     ConversionError::INVALID_TEXT);
    CObjectRegistry objects;
    auto cell = objects.make<int>(42);
    auto echo_handle = make_callable([](std::span<const BoundaryValue> args,
                                        std::pmr::memory_resource*) {
        return CInvocationResult{args.front(), InvocationError::NONE, {}, ConversionError::NONE};
    });
    auto echo = CScriptFunction<CObjectHandle(CObjectHandle)>::bind(types, echo_handle);
    ILCPL_TEST_CHECK(echo.invoke(cell).m_value->id() == cell.id());
    auto echo_callback =
        CScriptFunction<CCallableHandle(CCallableHandle)>::bind(types, echo_handle);
    ILCPL_TEST_CHECK(echo_callback.invoke(first).m_value->id() == first.id());
    auto state_ptr = std::make_shared<int>(0);
    std::weak_ptr<int> lifetime_ptr = state_ptr;
    auto counter =
        make_callable([state_ptr](std::span<const BoundaryValue>, std::pmr::memory_resource*) {
            return number(++*state_ptr);
        });
    state_ptr.reset();
    ILCPL_TEST_CHECK(functions.set("counter", counter));
    auto counter_copy = counter;
    counter = {};
    ILCPL_TEST_CHECK(!lifetime_ptr.expired() &&
                     convert<int>(*invoke_callable(counter_copy, {}).m_value).m_value == 1);
    ILCPL_TEST_CHECK(functions.remove("counter"));
    ILCPL_TEST_CHECK(convert<int>(*invoke_callable(counter_copy, {}).m_value).m_value == 2);
    counter_copy = {};
    ILCPL_TEST_CHECK(lifetime_ptr.expired());
    auto move_only = make_callable([count_ptr = std::make_unique<int>(0)](
                                       std::span<const BoundaryValue>, std::pmr::memory_resource*) {
        return number(++*count_ptr);
    });
    ILCPL_TEST_CHECK(convert<int>(*invoke_callable(move_only, {}).m_value).m_value == 1);
    ILCPL_TEST_CHECK(convert<int>(*invoke_callable(move_only, {}).m_value).m_value == 2);
    auto rebind = make_callable([&](std::span<const BoundaryValue>, std::pmr::memory_resource*) {
        (void)functions.set("self", replacement);
        return number(1);
    });
    ILCPL_TEST_CHECK(functions.set("self", rebind));
    rebind = {};
    auto self = CScriptFunction<int()>::bindNamed(types, functions, "self");
    ILCPL_TEST_CHECK(self.invoke().m_value == 1 && self.invoke().m_value == 9);
    // The same callable registry can retain exact, application-owned argument
    // and result transports without requiring those types in BoundaryValue.
    using Adapted = CAdaptedCallable<int(int&)>;
    auto adapted = Adapted::bind([count_ptr = std::make_unique<int>(0)](int& value) {
        value += ++*count_ptr;
        return value;
    });
    ILCPL_TEST_CHECK(adapted);
    ILCPL_TEST_CHECK(functions.set("adapted", adapted->handle()));
    auto copy = Adapted::fromHandle(functions.find("adapted"));
    ILCPL_TEST_CHECK(copy && copy->handle().id() == adapted->handle().id());
    ILCPL_TEST_CHECK(!CAdaptedCallable<int(int)>::fromHandle(adapted->handle()));
    ILCPL_TEST_CHECK(!Adapted::fromHandle(first) && !Adapted::fromHandle({}));
    ILCPL_TEST_CHECK(invoke_callable(adapted->handle(), {}).m_error ==
                     InvocationError::INVALID_CALLABLE);
    int value = 3;
    ILCPL_TEST_CHECK((*adapted)(value) == 4 && value == 4);
    adapted.reset();
    ILCPL_TEST_CHECK(functions.remove("adapted"));
    ILCPL_TEST_CHECK((*copy)(value) == 6 && value == 6);
    auto reference = CAdaptedCallable<int&(int&)>::bind([](int& item) -> int& { return item; });
    ILCPL_TEST_CHECK(reference && &(*reference)(value) == &value);
    auto nothing = CAdaptedCallable<void(int&)>::bind([](int& item) { ++item; });
    ILCPL_TEST_CHECK(nothing);
    (*nothing)(value);
    ILCPL_TEST_CHECK(value == 7);
    auto discarded = CAdaptedCallable<void()>::bind([&] { return ++value; });
    ILCPL_TEST_CHECK(discarded);
    (*discarded)();
    ILCPL_TEST_CHECK(value == 8);
    ILCPL_TEST_CHECK(!CAdaptedCallable<int()>::bind(static_cast<int (*)()>(nullptr)));
    ILCPL_TEST_CHECK(!CAdaptedCallable<int()>::bind(std::function<int()>{}));
    // The checked transport distinguishes empty, void, reference and owning results.
    auto active = std::move(*copy);
    const auto missing = copy->tryInvoke(value);
    ILCPL_TEST_CHECK(missing.encounteredError() &&
                     missing.getError()->code() == InvocationError::INVALID_CALLABLE);
    const auto checked = active.tryInvoke(value);
    ILCPL_TEST_CHECK(checked.hasValue() && checked.value() == 11 && value == 11);
    const auto borrowed = reference->tryInvoke(value);
    ILCPL_TEST_CHECK(borrowed.hasValue() && &borrowed.value().get() == &value);
    ILCPL_TEST_CHECK(nothing->tryInvoke(value).hasValue() && value == 12);
    auto owned =
        CAdaptedCallable<std::unique_ptr<int>()>::bind([] { return std::make_unique<int>(42); });
    const auto owner = owned->tryInvoke();
    ILCPL_TEST_CHECK(owner.hasValue() && *owner.value() == 42);
    static_assert(!std::is_copy_assignable_v<CValueOrError<int>>);
    const auto invalid = try_invoke_callable({}, {});
    ILCPL_TEST_CHECK(invalid.encounteredError() &&
                     invalid.getError()->code() == InvocationError::INVALID_CALLABLE);
    const auto returned = try_invoke_callable(replacement, {});
    ILCPL_TEST_CHECK(returned.hasValue() && returned.value() &&
                     convert<int>(*returned.value()).m_value == 9);
    auto rejected = make_callable([](auto, auto*) {
        return CInvocationResult{{},
                                 InvocationError::ARGUMENT_CONVERSION,
                                 2,
                                 ConversionError::INCOMPATIBLE,
                                 std::pmr::string("bad input")};
    });
    const auto rejected_result = try_invoke_callable(rejected, {});
    const auto* diagnostic = rejected_result.getError();
    ILCPL_TEST_CHECK(diagnostic && diagnostic->argumentIndex() == 2 &&
                     diagnostic->conversionError() == ConversionError::INCOMPATIBLE &&
                     diagnostic->message() == "bad input");
    const auto empty_result =
        try_invoke_callable(make_callable([](auto, auto*) { return CInvocationResult{}; }), {});
    ILCPL_TEST_CHECK(empty_result.hasValue() && !empty_result.value());
    const auto null_result = try_invoke_callable(
        make_callable([](auto, auto*) {
            return CInvocationResult{
                BoundaryValue{CNull{}}, InvocationError::NONE, {}, ConversionError::NONE};
        }),
        {});
    ILCPL_TEST_CHECK(null_result.hasValue() && null_result.value() &&
                     std::holds_alternative<CNull>(*null_result.value()));
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    auto adapted_throw = CAdaptedCallable<void()>::bind([] { throw 7; });
    const auto caught_result = adapted_throw->tryInvoke();
    ILCPL_TEST_CHECK(caught_result.encounteredError() &&
                     caught_result.getError()->code() == InvocationError::NATIVE_EXCEPTION);
    bool caught_bool = false;
    try {
        (*adapted_throw)();
    } catch (int error) {
        caught_bool = error == 7;
    }
    ILCPL_TEST_CHECK(caught_bool);
    auto throws = make_callable([](std::span<const BoundaryValue>,
                                   std::pmr::memory_resource*) -> CInvocationResult { throw 7; });
    ILCPL_TEST_CHECK(CScriptFunction<int()>::bind(types, throws).invoke().m_error ==
                     InvocationError::NATIVE_EXCEPTION);
#endif
    return 0;
}
