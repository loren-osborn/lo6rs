#include <ilcpl/bindings/node.hpp>
#include <ilcpl/overload.hpp>
#include <ilcpl/native_classes.hpp>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif
using namespace ilcpl;
enum class Behavior : unsigned { IDLE = 0, FEEDING = 16 };
template <> struct ilcpl::CEnumTraits<Behavior> {
    static constexpr std::array members{CEnumMember{Behavior::IDLE, "IDLE", "Idle"},
                                        CEnumMember{Behavior::FEEDING, "FEEDING", "Feeding"}};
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
struct CCounter {
    int value;
    explicit CCounter(int n) : value(n) {}
    ~CCounter() {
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

static std::unique_ptr<CCounter> make_counter(int n) {
    return std::make_unique<CCounter>(n);
}
static std::shared_ptr<CCounter> make_shared_counter(int n) {
    return std::make_shared<CCounter>(n);
}
static std::shared_ptr<CCounter> echo_shared_counter(std::shared_ptr<CCounter> value) {
    return value;
}
static CCounter& same_counter(CCounter& value) {
    return value;
}
static const CCounter& read_counter(const CCounter& value) {
    return value;
}

struct CGaugeBase {
    int value = 7;
    int read() const {
        return value;
    }
    void write(int n) {
        value = n;
    }
};
static int read_gauge(const CGaugeBase& gauge) {
    return gauge.read();
}
static void write_gauge(CGaugeBase& gauge, int n) {
    gauge.write(n);
}
struct CGaugePrefix {
    int prefix = 3;
};
struct CGauge : CGaugePrefix, CGaugeBase {};

static napi_value initialize(napi_env env, napi_value exports) {
    auto objects = std::make_shared<CObjectRegistry>();
    auto binding = node::CBinding::create(env, objects);
    if (!binding)
        return nullptr;
    napi_value cast{};
    if (!binding->exposeNumericCast(cast) ||
        napi_set_named_property(env, exports, "asNative", cast) != napi_ok)
        return nullptr;
    napi_value reference{}, big_reference{}, bool_reference{}, named_receiver{};
    if (!binding->exposeReferenceCell<int>(reference) ||
        !binding->exposeReferenceCell<unsigned long long>(big_reference) ||
        !binding->exposeReferenceCell<bool>(bool_reference) ||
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
    auto publish = [&](const char* name, CCallableHandle target) {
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
        !publish("named", binding->captureNamed(named_receiver, "ilcplNamed")))
        return nullptr;
    const auto borrowed = objects->borrow(borrowed_value);
    const auto get_borrowed =
        CFunction::bind<&borrowed_reference, ReturnLifetime::REGISTERED_OBJECT>(types);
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
                return CInvocationResult{{}, InvocationError::WRONG_ARITY, {}, ConversionError::NONE};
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
                         return CInvocationResult{
                             {}, InvocationError::WRONG_ARITY, {}, ConversionError::NONE};
                     const auto callback = convert<CCallableHandle>(args[0]);
                     if (!callback)
                         return CInvocationResult{
                             {}, InvocationError::ARGUMENT_CONVERSION, 0, callback.m_error};
                     CTypeCatalog types(resource);
                     const auto result = CScriptFunction<Behavior(Behavior)>::bind(
                                             types, *callback.m_value, {}, resource)
                                             .invoke(Behavior::FEEDING);
                     if (!result)
                         return CInvocationResult{
                             {}, result.m_error, result.m_argumentIndex, result.m_conversionError, {}};
                     return function_detail::return_value(*result.m_value, resource);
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
                     const std::array<COverloadCandidate, 2> candidates{{{integer}, {floating}}};
                     return invoke_overload(candidates, args, {}, resource).m_invocation;
                 })))
        return nullptr;
    if (!publish("echo", make_callable([](std::span<const BoundaryValue> args,
                                          std::pmr::memory_resource* resource) {
                     if (args.size() != 1)
                         return CInvocationResult{
                             {}, InvocationError::WRONG_ARITY, {}, ConversionError::NONE};
                     return CInvocationResult{overload_detail::copy_value(args[0], resource),
                                             InvocationError::NONE,
                                             {},
                                             ConversionError::NONE};
                 })))
        return nullptr;
    if (!publish("apply", make_callable([](std::span<const BoundaryValue> args,
                                           std::pmr::memory_resource* resource) {
                     if (args.size() != 2)
                         return CInvocationResult{
                             {}, InvocationError::WRONG_ARITY, {}, ConversionError::NONE};
                     const auto callback = convert<CCallableHandle>(args[0]);
                     if (!callback)
                         return CInvocationResult{
                             {}, InvocationError::ARGUMENT_CONVERSION, 0, callback.m_error};
                     const auto value = convert<int>(args[1]);
                     if (!value)
                         return CInvocationResult{
                             {}, InvocationError::ARGUMENT_CONVERSION, 1, value.m_error};
                     CTypeCatalog types(resource);
                     auto native =
                         CScriptFunction<int(int)>::bind(types, *callback.m_value, {}, resource)
                             .invoke(*value.m_value);
                     if (!native)
                         return CInvocationResult{{},
                                                 native.m_error,
                                                 native.m_argumentIndex,
                                                 native.m_conversionError,
                                                 std::move(native.m_message)};
                     return CInvocationResult{function_detail::to_boundary(*native.m_value, resource),
                                             InvocationError::NONE,
                                             {},
                                             ConversionError::NONE};
                 })))
        return nullptr;
    static const auto getter = CMethod::bind<&CCounter::read>(types);
    static const auto setter = CMethod::bind<&CCounter::write>(types);
    static const std::array<CMethodCandidate, 2> choose{
        {{CMethod::bind<static_cast<int (CCounter::*)(int)>(&CCounter::select)>(types)},
         {CMethod::bind<static_cast<int (CCounter::*)(double)>(&CCounter::select)>(types)}}};
    static const std::array<CMethodCandidate, 1> add{{{CMethod::bind<&CCounter::add>(types)}}};
    static const std::array<CNamedMethod, 2> methods{{{"choose", choose}, {"add", add}}};
    static const std::array<CNamedProperty, 2> properties{
        {{"value", getter, setter}, {"readonly", getter, {}}}};
    static const std::array<CConstructorCandidate, 1> constructors{
        {{CConstructor::bind<CCounter, int>(types)}}};
    const auto counter = CClass::bind<CCounter>(types, "Counter", methods, properties, constructors);
    napi_value constructor{};
    if (!counter || !binding->exposeClass(*counter, constructor) ||
        napi_set_named_property(env, exports, "Counter", constructor) != napi_ok)
        return nullptr;
    if (!publish("asConst",
                 make_callable([](std::span<const BoundaryValue> args, std::pmr::memory_resource*) {
                     if (args.size() != 1)
                         return CInvocationResult{
                             {}, InvocationError::WRONG_ARITY, {}, ConversionError::NONE};
                     auto handle = convert<CObjectHandle>(args[0]);
                     if (!handle)
                         return CInvocationResult{
                             {}, InvocationError::ARGUMENT_CONVERSION, 0, handle.m_error};
                     return CInvocationResult{BoundaryValue{handle.m_value->asConst()},
                                             InvocationError::NONE,
                                             {},
                                             ConversionError::NONE};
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
    const auto same = CFunction::bind<&same_counter, ReturnLifetime::REGISTERED_OBJECT>(types);
    const auto view = CFunction::bind<&read_counter, ReturnLifetime::REGISTERED_OBJECT>(types);
    if (!publish("sameCounter", make_callable([objects, same](std::span<const BoundaryValue> args,
                                                              std::pmr::memory_resource* resource) {
                     return same.invoke(*objects, args, {}, resource);
                 })) ||
        !publish("viewCounter", make_callable([objects, view](std::span<const BoundaryValue> args,
                                                              std::pmr::memory_resource* resource) {
                     return view.invoke(*objects, args, {}, resource);
                 })))
        return nullptr;
    objects->registerBase<CGauge, CGaugeBase>();
    static const auto gauge_get = CMethod::bind<&CGaugeBase::read>(types);
    static const auto gauge_set = CMethod::bind<&CGaugeBase::write>(types);
    static const std::array<CMethodCandidate, 1> gauge_read{{{gauge_get}}};
    static const std::array<CNamedMethod, 1> gauge_methods{{{"read", gauge_read}}};
    static const std::array<CNamedProperty, 1> gauge_properties{{{"value", gauge_get, gauge_set}}};
    static const std::array<CConstructorCandidate, 1> gauge_constructors{
        {{CConstructor::bind<CGauge>(types)}}};
    const auto gauge = CClass::bind<CGauge, CGaugeBase>(types, "Gauge", gauge_methods,
                                                      gauge_properties, gauge_constructors);
    napi_value gauge_constructor{};
    if (!gauge || !binding->exposeClass(*gauge, gauge_constructor) ||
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
    auto second = node::CBinding::create(env, objects);
    auto state = std::make_shared<CSharedState>();
    napi_value second_constructor{}, shared_a{}, shared_b{};
    if (!second || !second->exposeClass(*counter, second_constructor) ||
        !binding->exposeSharedState(state, shared_a) ||
        !second->exposeSharedState(state, shared_b) ||
        napi_set_named_property(env, exports, "sharedA", shared_a) != napi_ok ||
        napi_set_named_property(env, exports, "sharedB", shared_b) != napi_ok)
        return nullptr;
    return exports;
}
NAPI_MODULE(NODE_GYP_MODULE_NAME, initialize)
