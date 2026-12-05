#include <ilcpl/bindings/node.hpp>
#include <ilcpl/overload.hpp>
#include <ilcpl/native_classes.hpp>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif
using namespace ilcpl;
enum class Behavior : unsigned { idle = 0, feeding = 16 };
template <> struct ilcpl::EnumTraits<Behavior> {
    static constexpr std::array members{EnumMember{Behavior::idle, "IDLE", "Idle"},
                                        EnumMember{Behavior::feeding, "FEEDING", "Feeding"}};
};
static Behavior echo_behavior(Behavior value) {
    return value;
}
static int increment(int value) {
    return value + 1;
}
static int borrowed_value = 21;
static int& borrowed_reference() {
    return borrowed_value;
}
static void increment_reference(int& value) {
    ++value;
}
static int integer_choice(int) {
    return 1;
}
static int floating_choice(double) {
    return 2;
}
static int destroyed = 0;
static int destructions() {
    return destroyed;
}
struct Counter {
    int value;
    explicit Counter(int n) : value(n) {}
    ~Counter() {
        ++destroyed;
    }
    int read() const {
        return value;
    }
    void write(int n) {
        value = n;
    }
    int select(int) {
        return 1;
    }
    int select(double) {
        return 2;
    }
    int add(int n) {
        return value += n;
    }
};

static std::unique_ptr<Counter> make_counter(int n) {
    return std::make_unique<Counter>(n);
}
static std::shared_ptr<Counter> make_shared_counter(int n) {
    return std::make_shared<Counter>(n);
}
static std::shared_ptr<Counter> echo_shared_counter(std::shared_ptr<Counter> value) {
    return value;
}
static Counter& same_counter(Counter& value) {
    return value;
}
static const Counter& read_counter(const Counter& value) {
    return value;
}

struct GaugeBase {
    int value = 7;
    int read() const {
        return value;
    }
    void write(int n) {
        value = n;
    }
};
static int read_gauge(const GaugeBase& gauge) {
    return gauge.read();
}
static void write_gauge(GaugeBase& gauge, int n) {
    gauge.write(n);
}
struct GaugePrefix {
    int prefix = 3;
};
struct Gauge : GaugePrefix, GaugeBase {};

static napi_value initialize(napi_env env, napi_value exports) {
    auto objects = std::make_shared<ObjectRegistry>();
    auto binding = node::Binding::create(env, objects);
    if (!binding)
        return nullptr;
    napi_value cast{};
    if (!binding->expose_numeric_cast(cast) ||
        napi_set_named_property(env, exports, "asNative", cast) != napi_ok)
        return nullptr;
    napi_value reference{}, big_reference{}, bool_reference{}, named_receiver{};
    if (!binding->expose_reference_cell<int>(reference) ||
        !binding->expose_reference_cell<unsigned long long>(big_reference) ||
        !binding->expose_reference_cell<bool>(bool_reference) ||
        napi_set_named_property(env, exports, "intReference", reference) != napi_ok ||
        napi_set_named_property(env, exports, "bigReference", big_reference) != napi_ok ||
        napi_set_named_property(env, exports, "boolReference", bool_reference) != napi_ok ||
        napi_get_global(env, &named_receiver) != napi_ok)
        return nullptr;
    CTypeCatalog types;
    const auto inc = CFunction::bind<&increment>(types);
    const auto count = CFunction::bind<&destructions>(types);
    const auto integer = CFunction::bind<&integer_choice>(types);
    const auto floating = CFunction::bind<&floating_choice>(types);
    auto publish = [&](const char* name, CallableHandle target) {
        napi_value value{};
        return binding->write(BoundaryValue{std::move(target)}, value) &&
               napi_set_named_property(env, exports, name, value) == napi_ok;
    };
    const auto increment_ref = CFunction::bind<&increment_reference>(types);
    if (!publish("incrementReference",
                 make_callable([objects, increment_ref](std::span<const BoundaryValue> args,
                                                        std::pmr::memory_resource* resource) {
                     return increment_ref.invoke(*objects, args, {}, resource);
                 })) ||
        !publish("named", binding->capture_named(named_receiver, "ilcplNamed")))
        return nullptr;
    const auto borrowed = objects->borrow(borrowed_value);
    const auto get_borrowed =
        CFunction::bind<&borrowed_reference, ReturnLifetime::registered_object>(types);
    if (!borrowed ||
        !publish("borrowedReference", make_callable([objects, get_borrowed](
                                                        std::span<const BoundaryValue> args,
                                                        std::pmr::memory_resource* resource) {
            return get_borrowed.invoke(*objects, args, {}, resource);
        })) ||
        !publish("invalidateBorrowed", make_callable([objects, borrowed](
                                                         std::span<const BoundaryValue> args,
                                                         std::pmr::memory_resource* resource) {
            if (!args.empty())
                return InvocationResult{{}, InvocationError::wrong_arity, {}, ConversionError::none};
            return function_detail::return_value(objects->invalidate(borrowed), resource);
        })))
        return nullptr;
    const auto behavior = CFunction::bind<&echo_behavior>(types);
    if (!publish("behavior", make_callable([behavior](std::span<const BoundaryValue> args,
                                                      std::pmr::memory_resource* resource) {
                     return behavior.invoke(args, {}, resource);
                 })))
        return nullptr;
    if (!publish("applyBehavior", make_callable([](std::span<const BoundaryValue> args,
                                                   std::pmr::memory_resource* resource) {
                     if (args.size() != 1)
                         return InvocationResult{
                             {}, InvocationError::wrong_arity, {}, ConversionError::none};
                     const auto callback = convert<CallableHandle>(args[0]);
                     if (!callback)
                         return InvocationResult{
                             {}, InvocationError::argument_conversion, 0, callback.error};
                     CTypeCatalog types(resource);
                     const auto result = ScriptFunction<Behavior(Behavior)>::bind(
                                             types, *callback.value, {}, resource)
                                             .invoke(Behavior::feeding);
                     if (!result)
                         return InvocationResult{
                             {}, result.error, result.argument_index, result.conversion_error, {}};
                     return function_detail::return_value(*result.value, resource);
                 })))
        return nullptr;
    if (!publish("destructions", make_callable([count](std::span<const BoundaryValue> args,
                                                       std::pmr::memory_resource* resource) {
                     return count.invoke(args, {}, resource);
                 })))
        return nullptr;
    if (!publish("increment", make_callable([inc](std::span<const BoundaryValue> args,
                                                  std::pmr::memory_resource* resource) {
                     return inc.invoke(args, {}, resource);
                 })))
        return nullptr;
    if (!publish("choose", make_callable([integer, floating](std::span<const BoundaryValue> args,
                                                             std::pmr::memory_resource* resource) {
                     const std::array<OverloadCandidate, 2> candidates{{{integer}, {floating}}};
                     return invoke_overload(candidates, args, {}, resource).invocation;
                 })))
        return nullptr;
    if (!publish("echo", make_callable([](std::span<const BoundaryValue> args,
                                          std::pmr::memory_resource* resource) {
                     if (args.size() != 1)
                         return InvocationResult{
                             {}, InvocationError::wrong_arity, {}, ConversionError::none};
                     return InvocationResult{overload_detail::copy_value(args[0], resource),
                                             InvocationError::none,
                                             {},
                                             ConversionError::none};
                 })))
        return nullptr;
    if (!publish("apply", make_callable([](std::span<const BoundaryValue> args,
                                           std::pmr::memory_resource* resource) {
                     if (args.size() != 2)
                         return InvocationResult{
                             {}, InvocationError::wrong_arity, {}, ConversionError::none};
                     const auto callback = convert<CallableHandle>(args[0]);
                     if (!callback)
                         return InvocationResult{
                             {}, InvocationError::argument_conversion, 0, callback.error};
                     const auto value = convert<int>(args[1]);
                     if (!value)
                         return InvocationResult{
                             {}, InvocationError::argument_conversion, 1, value.error};
                     CTypeCatalog types(resource);
                     auto native =
                         ScriptFunction<int(int)>::bind(types, *callback.value, {}, resource)
                             .invoke(*value.value);
                     if (!native)
                         return InvocationResult{{},
                                                 native.error,
                                                 native.argument_index,
                                                 native.conversion_error,
                                                 std::move(native.message)};
                     return InvocationResult{function_detail::to_boundary(*native.value, resource),
                                             InvocationError::none,
                                             {},
                                             ConversionError::none};
                 })))
        return nullptr;
    static const auto getter = CMethod::bind<&Counter::read>(types);
    static const auto setter = CMethod::bind<&Counter::write>(types);
    static const std::array<MethodCandidate, 2> choose{
        {{CMethod::bind<static_cast<int (Counter::*)(int)>(&Counter::select)>(types)},
         {CMethod::bind<static_cast<int (Counter::*)(double)>(&Counter::select)>(types)}}};
    static const std::array<MethodCandidate, 1> add{{{CMethod::bind<&Counter::add>(types)}}};
    static const std::array<NamedMethod, 2> methods{{{"choose", choose}, {"add", add}}};
    static const std::array<NamedProperty, 2> properties{
        {{"value", getter, setter}, {"readonly", getter, {}}}};
    static const std::array<ConstructorCandidate, 1> constructors{
        {{CConstructor::bind<Counter, int>(types)}}};
    const auto counter = CClass::bind<Counter>(types, "Counter", methods, properties, constructors);
    napi_value constructor{};
    if (!counter || !binding->expose_class(*counter, constructor) ||
        napi_set_named_property(env, exports, "Counter", constructor) != napi_ok)
        return nullptr;
    if (!publish("asConst",
                 make_callable([](std::span<const BoundaryValue> args, std::pmr::memory_resource*) {
                     if (args.size() != 1)
                         return InvocationResult{
                             {}, InvocationError::wrong_arity, {}, ConversionError::none};
                     auto handle = convert<ObjectHandle>(args[0]);
                     if (!handle)
                         return InvocationResult{
                             {}, InvocationError::argument_conversion, 0, handle.error};
                     return InvocationResult{BoundaryValue{handle.value->as_const()},
                                             InvocationError::none,
                                             {},
                                             ConversionError::none};
                 })))
        return nullptr;
    const auto factory = CFunction::bind<&make_counter>(types);
    if (!publish("makeCounter",
                 make_callable([objects, factory](std::span<const BoundaryValue> args,
                                                  std::pmr::memory_resource* resource) {
                     return factory.invoke(*objects, args, {}, resource);
                 })))
        return nullptr;
    const auto shared_factory = CFunction::bind<&make_shared_counter>(types);
    const auto shared_echo = CFunction::bind<&echo_shared_counter>(types);
    if (!publish("makeSharedCounter",
                 make_callable([objects, shared_factory](std::span<const BoundaryValue> args,
                                                         std::pmr::memory_resource* resource) {
                     return shared_factory.invoke(*objects, args, {}, resource);
                 })) ||
        !publish("echoSharedCounter",
                 make_callable([objects, shared_echo](std::span<const BoundaryValue> args,
                                                      std::pmr::memory_resource* resource) {
                     return shared_echo.invoke(*objects, args, {}, resource);
                 })))
        return nullptr;
    const auto same = CFunction::bind<&same_counter, ReturnLifetime::registered_object>(types);
    const auto view = CFunction::bind<&read_counter, ReturnLifetime::registered_object>(types);
    if (!publish("sameCounter", make_callable([objects, same](std::span<const BoundaryValue> args,
                                                              std::pmr::memory_resource* resource) {
                     return same.invoke(*objects, args, {}, resource);
                 })) ||
        !publish("viewCounter", make_callable([objects, view](std::span<const BoundaryValue> args,
                                                              std::pmr::memory_resource* resource) {
                     return view.invoke(*objects, args, {}, resource);
                 })))
        return nullptr;
    objects->register_base<Gauge, GaugeBase>();
    static const auto gauge_get = CMethod::bind<&GaugeBase::read>(types);
    static const auto gauge_set = CMethod::bind<&GaugeBase::write>(types);
    static const std::array<MethodCandidate, 1> gauge_read{{{gauge_get}}};
    static const std::array<NamedMethod, 1> gauge_methods{{{"read", gauge_read}}};
    static const std::array<NamedProperty, 1> gauge_properties{{{"value", gauge_get, gauge_set}}};
    static const std::array<ConstructorCandidate, 1> gauge_constructors{
        {{CConstructor::bind<Gauge>(types)}}};
    const auto gauge = CClass::bind<Gauge, GaugeBase>(types, "Gauge", gauge_methods,
                                                      gauge_properties, gauge_constructors);
    napi_value gauge_constructor{};
    if (!gauge || !binding->expose_class(*gauge, gauge_constructor) ||
        napi_set_named_property(env, exports, "Gauge", gauge_constructor) != napi_ok)
        return nullptr;
    const auto read_free = CFunction::bind<&read_gauge>(types);
    const auto write_free = CFunction::bind<&write_gauge>(types);
    if (!publish("readGauge",
                 make_callable([objects, read_free](std::span<const BoundaryValue> args,
                                                    std::pmr::memory_resource* resource) {
                     return read_free.invoke(*objects, args, {}, resource);
                 })) ||
        !publish("writeGauge",
                 make_callable([objects, write_free](std::span<const BoundaryValue> args,
                                                     std::pmr::memory_resource* resource) {
                     return write_free.invoke(*objects, args, {}, resource);
                 })))
        return nullptr;
    auto second = node::Binding::create(env, objects);
    auto state = std::make_shared<SharedState>();
    napi_value second_constructor{}, shared_a{}, shared_b{};
    if (!second || !second->expose_class(*counter, second_constructor) ||
        !binding->expose_shared_state(state, shared_a) ||
        !second->expose_shared_state(state, shared_b) ||
        napi_set_named_property(env, exports, "sharedA", shared_a) != napi_ok ||
        napi_set_named_property(env, exports, "sharedB", shared_b) != napi_ok)
        return nullptr;
    return exports;
}
NAPI_MODULE(NODE_GYP_MODULE_NAME, initialize)
