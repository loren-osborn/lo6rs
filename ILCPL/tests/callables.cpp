#include <ilcpl/ilcpl.hpp>
#include <array>
#include <cstdio>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__)) {                                                                      \
            std::fprintf(stderr, "callable check failed at %d: %s\n", __LINE__, #__VA_ARGS__);     \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)
using namespace ilcpl;
static InvocationResult number(int n) {
    return {BoundaryValue{Number{std::int64_t{n}, {}}},
            InvocationError::none,
            {},
            ConversionError::none};
}
static int run_callback(CallableHandle callback, int n) {
    const std::array<BoundaryValue, 1> args{Number{std::int64_t{n}, {}}};
    auto result = invoke_callable(callback, args);
    if (!result || !result.value)
        return -1;
    const auto converted = convert<int>(*result.value);
    return converted ? *converted.value : -2;
}
int main() {
    CTypeCatalog types;
    CallableDirectory functions;
    int calls = 0;
    auto first = make_callable([&](std::span<const BoundaryValue> args,
                                   std::pmr::memory_resource*) {
        ++calls;
        if (args.size() != 1)
            return InvocationResult{{}, InvocationError::wrong_arity, {}, ConversionError::none};
        auto n = convert<int>(args[0]);
        if (!n)
            return InvocationResult{{}, InvocationError::argument_conversion, 0, n.error};
        return number(*n.value + 1);
    });
    CHECK(first && first.id() != 0);
    CHECK(functions.set("step", first));
    CHECK(!functions.set("", first));
    CHECK(!functions.set("invalid", {}));
    auto retained = ScriptFunction<int(int)>::bind(types, first);
    auto named = ScriptFunction<int(int)>::bind_named(types, functions, "step");
    CHECK(retained.signature().parameters[0].type->id() == type_id<int>());
    CHECK(retained.signature().return_type->id() == type_id<int>());
    CHECK(retained.invoke(5).value == 6);
    CHECK(named.invoke(5).value == 6 && calls == 2);
    auto replacement = make_callable(
        [](std::span<const BoundaryValue>, std::pmr::memory_resource*) { return number(9); });
    CHECK(replacement.id() != first.id());
    CHECK(functions.set("step", replacement));
    CHECK(named.invoke(5).value == 9);
    CHECK(retained.invoke(5).value == 6 && calls == 3);
    CHECK(functions.remove("step") && !functions.remove("step"));
    CHECK(named.invoke(5).error == InvocationError::invalid_callable);
    CHECK(retained.invoke(5).value == 6);
    const auto callback = CFunction::bind<&run_callback>(types);
    const std::array<BoundaryValue, 2> arguments{first, Number{std::int64_t{7}, {}}};
    const auto result = callback.invoke(arguments);
    CHECK(result && convert<int>(*result.value).value == 8);
    CHECK(callback.invoke(std::array<BoundaryValue, 2>{Null{}, arguments[1]}).argument_index == 0);
    CHECK(invoke_callable({}, {}).error == InvocationError::invalid_callable);
    auto text =
        make_callable([](std::span<const BoundaryValue>, std::pmr::memory_resource* resource) {
            return InvocationResult{BoundaryValue{std::pmr::string("56.0", resource)},
                                    InvocationError::none,
                                    {},
                                    ConversionError::none};
        });
    CHECK(ScriptFunction<int()>::bind(types, text).invoke().error ==
          InvocationError::return_conversion);
    CHECK(ScriptFunction<double()>::bind(types, text).invoke().value == 56.0);
    CHECK(ScriptFunction<std::pmr::string()>::bind(types, text).invoke().value ==
          std::pmr::string("56.0"));
    auto empty = make_callable([](std::span<const BoundaryValue>, std::pmr::memory_resource*) {
        return InvocationResult{};
    });
    CHECK(ScriptFunction<void()>::bind(types, empty).invoke());
    CHECK(ScriptFunction<int()>::bind(types, empty).invoke().error ==
          InvocationError::missing_result);
    CHECK(ScriptFunction<void()>::bind(types, text).invoke().error ==
          InvocationError::unexpected_result);
    auto failed =
        make_callable([](std::span<const BoundaryValue>, std::pmr::memory_resource* resource) {
            InvocationResult result;
            result.error = InvocationError::script_exception;
            result.message.emplace("script failed", resource);
            return result;
        });
    auto error = ScriptFunction<int()>::bind(types, failed).invoke();
    CHECK(!error && error.error == InvocationError::script_exception &&
          error.message == std::pmr::string("script failed"));
    CHECK(script_error_category(error.error) == ScriptErrorCategory::runtime_error);
    CHECK(script_error_category(InvocationError::argument_conversion) ==
          ScriptErrorCategory::type_error);
    CHECK(script_error_category(InvocationError::invalid_receiver) ==
          ScriptErrorCategory::reference_error);
    CHECK(script_error_category(InvocationError::ambiguous_overload) ==
          ScriptErrorCategory::type_error);
    CHECK(script_error_category(InvocationError::none) == ScriptErrorCategory::none);
    CHECK(error.conversion_error == ConversionError::none);
    CHECK(ScriptFunction<int()>::bind(types, text).invoke().conversion_error ==
          ConversionError::invalid_text);
    ObjectRegistry objects;
    auto cell = objects.make<int>(42);
    auto echo_handle =
        make_callable([](std::span<const BoundaryValue> args, std::pmr::memory_resource*) {
            return InvocationResult{args.front(), InvocationError::none, {}, ConversionError::none};
        });
    auto echo = ScriptFunction<ObjectHandle(ObjectHandle)>::bind(types, echo_handle);
    CHECK(echo.invoke(cell).value->id() == cell.id());
    auto echo_callback = ScriptFunction<CallableHandle(CallableHandle)>::bind(types, echo_handle);
    CHECK(echo_callback.invoke(first).value->id() == first.id());
    auto state = std::make_shared<int>(0);
    std::weak_ptr<int> lifetime = state;
    auto counter = make_callable([state](std::span<const BoundaryValue>,
                                         std::pmr::memory_resource*) { return number(++*state); });
    state.reset();
    CHECK(functions.set("counter", counter));
    auto counter_copy = counter;
    counter = {};
    CHECK(!lifetime.expired() && convert<int>(*invoke_callable(counter_copy, {}).value).value == 1);
    CHECK(functions.remove("counter"));
    CHECK(convert<int>(*invoke_callable(counter_copy, {}).value).value == 2);
    counter_copy = {};
    CHECK(lifetime.expired());
    auto move_only = make_callable([count = std::make_unique<int>(0)](
                                       std::span<const BoundaryValue>, std::pmr::memory_resource*) {
        return number(++*count);
    });
    CHECK(convert<int>(*invoke_callable(move_only, {}).value).value == 1);
    CHECK(convert<int>(*invoke_callable(move_only, {}).value).value == 2);
    auto rebind = make_callable([&](std::span<const BoundaryValue>, std::pmr::memory_resource*) {
        (void)functions.set("self", replacement);
        return number(1);
    });
    CHECK(functions.set("self", rebind));
    rebind = {};
    auto self = ScriptFunction<int()>::bind_named(types, functions, "self");
    CHECK(self.invoke().value == 1 && self.invoke().value == 9);
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    auto throws = make_callable([](std::span<const BoundaryValue>,
                                   std::pmr::memory_resource*) -> InvocationResult { throw 7; });
    CHECK(ScriptFunction<int()>::bind(types, throws).invoke().error ==
          InvocationError::native_exception);
#endif
    return 0;
}
