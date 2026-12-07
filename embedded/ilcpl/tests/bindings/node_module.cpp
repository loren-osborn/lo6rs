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
    static constexpr std::array MEMBERS{CEnumMember{Behavior::IDLE, "IDLE", "Idle"},
                                        CEnumMember{Behavior::FEEDING, "FEEDING", "Feeding"}};
};
static Behavior echo_behavior(Behavior value) {
    return value;
}
static int increment(int value) {
    return value + 1;
}
static int g_borrowedValue = 21;
static int& borrowed_reference() {
    return g_borrowedValue;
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
static int g_destroyed = 0;
static int destructions() {
    return g_destroyed;
}
struct CCounter {
    int m_value;
    explicit CCounter(int n) : m_value(n) {}
    ~CCounter() {
        ++g_destroyed;
    }
    int read() const {
        return m_value;
    }
    void write(int n) {
        m_value = n;
    }
    int select(int) {
        return 1;
    }
    int select(double) {
        return 2;
    }
    int add(int n) {
        return m_value += n;
    }
};

static std::unique_ptr<CCounter> make_counter(int n) {
    return std::make_unique<CCounter>(n);
}
static std::shared_ptr<CCounter> make_shared_counter(int n) {
    return std::make_shared<CCounter>(n);
}
static std::shared_ptr<CCounter> echo_shared_counter(std::shared_ptr<CCounter> value_ptr) {
    return value_ptr;
}
static CCounter& same_counter(CCounter& value) {
    return value;
}
static const CCounter& read_counter(const CCounter& value) {
    return value;
}

struct CGaugeBase {
    int m_value = 7;
    int read() const {
        return m_value;
    }
    void write(int n) {
        m_value = n;
    }
};
static int read_gauge(const CGaugeBase& gauge) {
    return gauge.read();
}
static void write_gauge(CGaugeBase& gauge, int n) {
    gauge.write(n);
}
struct CGaugePrefix {
    int m_prefix = 3;
};
struct CGauge : CGaugePrefix, CGaugeBase {};

static napi_value initialize(napi_env env_ptr, napi_value exports_ptr) {
    auto objects_ptr = std::make_shared<CObjectRegistry>();
    auto binding = node::CBinding::create(env_ptr, objects_ptr);
    if (!binding)
        return nullptr;
    napi_value cast_ptr{};
    if (!binding->exposeNumericCast(cast_ptr) ||
        napi_set_named_property(env_ptr, exports_ptr, "asNative", cast_ptr) != napi_ok)
        return nullptr;
    napi_value reference_ptr{}, big_reference_ptr{}, bool_reference_ptr{}, named_receiver_ptr{};
    if (!binding->exposeReferenceCell<int>(reference_ptr) ||
        !binding->exposeReferenceCell<unsigned long long>(big_reference_ptr) ||
        !binding->exposeReferenceCell<bool>(bool_reference_ptr) ||
        napi_set_named_property(env_ptr, exports_ptr, "intReference", reference_ptr) != napi_ok ||
        napi_set_named_property(env_ptr, exports_ptr, "bigReference", big_reference_ptr) !=
            napi_ok ||
        napi_set_named_property(env_ptr, exports_ptr, "boolReference", bool_reference_ptr) !=
            napi_ok ||
        napi_get_global(env_ptr, &named_receiver_ptr) != napi_ok)
        return nullptr;
    CTypeCatalog types;
    const auto inc = CFunction::bind<&increment>(types);
    const auto count = CFunction::bind<&destructions>(types);
    const auto integer = CFunction::bind<&integer_choice>(types);
    const auto floating = CFunction::bind<&floating_choice>(types);
    auto publish = [&](const char* name_ptr, CCallableHandle target) {
        napi_value value_ptr{};
        return binding->write(BoundaryValue{std::move(target)}, value_ptr) &&
               napi_set_named_property(env_ptr, exports_ptr, name_ptr, value_ptr) == napi_ok;
    };
    const auto increment_ref = CFunction::bind<&increment_reference>(types);
    if (!publish("incrementReference", make_callable([objects_ptr, increment_ref](
                                                         std::span<const BoundaryValue> args,
                                                         std::pmr::memory_resource* resource_ptr) {
                     return increment_ref.invoke(*objects_ptr, args, {}, resource_ptr);
                 })) ||
        !publish("named", binding->captureNamed(named_receiver_ptr, "ilcplNamed")))
        return nullptr;
    const auto borrowed = objects_ptr->borrow(g_borrowedValue);
    const auto get_borrowed =
        CFunction::bind<&borrowed_reference, ReturnLifetime::REGISTERED_OBJECT>(types);
    if (!borrowed ||
        !publish("borrowedReference", make_callable([objects_ptr, get_borrowed](
                                                        std::span<const BoundaryValue> args,
                                                        std::pmr::memory_resource* resource_ptr) {
                     return get_borrowed.invoke(*objects_ptr, args, {}, resource_ptr);
                 })) ||
        !publish("invalidateBorrowed",
                 make_callable([objects_ptr, borrowed](std::span<const BoundaryValue> args,
                                                       std::pmr::memory_resource* resource_ptr) {
                     if (!args.empty())
                         return CInvocationResult{
                             {}, InvocationError::WRONG_ARITY, {}, ConversionError::NONE};
                     return function_detail::return_value(objects_ptr->invalidate(borrowed),
                                                          resource_ptr);
                 })))
        return nullptr;
    const auto behavior = CFunction::bind<&echo_behavior>(types);
    if (!publish("behavior", make_callable([behavior](std::span<const BoundaryValue> args,
                                                      std::pmr::memory_resource* resource_ptr) {
                     return behavior.invoke(args, {}, resource_ptr);
                 })))
        return nullptr;
    if (!publish(
            "applyBehavior", make_callable([](std::span<const BoundaryValue> args,
                                              std::pmr::memory_resource* resource_ptr) {
                if (args.size() != 1)
                    return CInvocationResult{
                        {}, InvocationError::WRONG_ARITY, {}, ConversionError::NONE};
                const auto callback = convert<CCallableHandle>(args[0]);
                if (!callback)
                    return CInvocationResult{
                        {}, InvocationError::ARGUMENT_CONVERSION, 0, callback.m_error};
                CTypeCatalog types(resource_ptr);
                const auto result = CScriptFunction<Behavior(Behavior)>::bind(
                                        types, *callback.m_value, {}, resource_ptr)
                                        .invoke(Behavior::FEEDING);
                if (!result)
                    return CInvocationResult{
                        {}, result.m_error, result.m_argumentIndex, result.m_conversionError, {}};
                return function_detail::return_value(*result.m_value, resource_ptr);
            })))
        return nullptr;
    if (!publish("destructions", make_callable([count](std::span<const BoundaryValue> args,
                                                       std::pmr::memory_resource* resource_ptr) {
                     return count.invoke(args, {}, resource_ptr);
                 })))
        return nullptr;
    if (!publish("increment", make_callable([inc](std::span<const BoundaryValue> args,
                                                  std::pmr::memory_resource* resource_ptr) {
                     return inc.invoke(args, {}, resource_ptr);
                 })))
        return nullptr;
    if (!publish("choose",
                 make_callable([integer, floating](std::span<const BoundaryValue> args,
                                                   std::pmr::memory_resource* resource_ptr) {
                     const std::array<COverloadCandidate, 2> candidates{{{integer}, {floating}}};
                     return invoke_overload(candidates, args, {}, resource_ptr).m_invocation;
                 })))
        return nullptr;
    if (!publish("echo", make_callable([](std::span<const BoundaryValue> args,
                                          std::pmr::memory_resource* resource_ptr) {
                     if (args.size() != 1)
                         return CInvocationResult{
                             {}, InvocationError::WRONG_ARITY, {}, ConversionError::NONE};
                     return CInvocationResult{overload_detail::copy_value(args[0], resource_ptr),
                                              InvocationError::NONE,
                                              {},
                                              ConversionError::NONE};
                 })))
        return nullptr;
    if (!publish("apply", make_callable([](std::span<const BoundaryValue> args,
                                           std::pmr::memory_resource* resource_ptr) {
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
                     CTypeCatalog types(resource_ptr);
                     auto native =
                         CScriptFunction<int(int)>::bind(types, *callback.m_value, {}, resource_ptr)
                             .invoke(*value.m_value);
                     if (!native)
                         return CInvocationResult{{},
                                                  native.m_error,
                                                  native.m_argumentIndex,
                                                  native.m_conversionError,
                                                  std::move(native.m_message)};
                     return CInvocationResult{
                         function_detail::to_boundary(*native.m_value, resource_ptr),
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
    const auto counter =
        CClass::bind<CCounter>(types, "Counter", methods, properties, constructors);
    napi_value constructor_ptr{};
    if (!counter || !binding->exposeClass(*counter, constructor_ptr) ||
        napi_set_named_property(env_ptr, exports_ptr, "Counter", constructor_ptr) != napi_ok)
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
                 make_callable([objects_ptr, factory](std::span<const BoundaryValue> args,
                                                      std::pmr::memory_resource* resource_ptr) {
                     return factory.invoke(*objects_ptr, args, {}, resource_ptr);
                 })))
        return nullptr;
    const auto shared_factory = CFunction::bind<&make_shared_counter>(types);
    const auto shared_echo = CFunction::bind<&echo_shared_counter>(types);
    if (!publish("makeSharedCounter", make_callable([objects_ptr, shared_factory](
                                                        std::span<const BoundaryValue> args,
                                                        std::pmr::memory_resource* resource_ptr) {
                     return shared_factory.invoke(*objects_ptr, args, {}, resource_ptr);
                 })) ||
        !publish("echoSharedCounter",
                 make_callable([objects_ptr, shared_echo](std::span<const BoundaryValue> args,
                                                          std::pmr::memory_resource* resource_ptr) {
                     return shared_echo.invoke(*objects_ptr, args, {}, resource_ptr);
                 })))
        return nullptr;
    const auto same = CFunction::bind<&same_counter, ReturnLifetime::REGISTERED_OBJECT>(types);
    const auto view = CFunction::bind<&read_counter, ReturnLifetime::REGISTERED_OBJECT>(types);
    if (!publish("sameCounter",
                 make_callable([objects_ptr, same](std::span<const BoundaryValue> args,
                                                   std::pmr::memory_resource* resource_ptr) {
                     return same.invoke(*objects_ptr, args, {}, resource_ptr);
                 })) ||
        !publish("viewCounter",
                 make_callable([objects_ptr, view](std::span<const BoundaryValue> args,
                                                   std::pmr::memory_resource* resource_ptr) {
                     return view.invoke(*objects_ptr, args, {}, resource_ptr);
                 })))
        return nullptr;
    objects_ptr->registerBase<CGauge, CGaugeBase>();
    static const auto gauge_get = CMethod::bind<&CGaugeBase::read>(types);
    static const auto gauge_set = CMethod::bind<&CGaugeBase::write>(types);
    static const std::array<CMethodCandidate, 1> gauge_read{{{gauge_get}}};
    static const std::array<CNamedMethod, 1> gauge_methods{{{"read", gauge_read}}};
    static const std::array<CNamedProperty, 1> gauge_properties{{{"value", gauge_get, gauge_set}}};
    static const std::array<CConstructorCandidate, 1> gauge_constructors{
        {{CConstructor::bind<CGauge>(types)}}};
    const auto gauge = CClass::bind<CGauge, CGaugeBase>(types, "Gauge", gauge_methods,
                                                        gauge_properties, gauge_constructors);
    napi_value gauge_constructor_ptr{};
    if (!gauge || !binding->exposeClass(*gauge, gauge_constructor_ptr) ||
        napi_set_named_property(env_ptr, exports_ptr, "Gauge", gauge_constructor_ptr) != napi_ok)
        return nullptr;
    const auto read_free = CFunction::bind<&read_gauge>(types);
    const auto write_free = CFunction::bind<&write_gauge>(types);
    if (!publish("readGauge",
                 make_callable([objects_ptr, read_free](std::span<const BoundaryValue> args,
                                                        std::pmr::memory_resource* resource_ptr) {
                     return read_free.invoke(*objects_ptr, args, {}, resource_ptr);
                 })) ||
        !publish("writeGauge",
                 make_callable([objects_ptr, write_free](std::span<const BoundaryValue> args,
                                                         std::pmr::memory_resource* resource_ptr) {
                     return write_free.invoke(*objects_ptr, args, {}, resource_ptr);
                 })))
        return nullptr;
    auto second = node::CBinding::create(env_ptr, objects_ptr);
    auto state_ptr = std::make_shared<CSharedState>();
    napi_value second_constructor_ptr{}, shared_a_ptr{}, shared_b_ptr{};
    if (!second || !second->exposeClass(*counter, second_constructor_ptr) ||
        !binding->exposeSharedState(state_ptr, shared_a_ptr) ||
        !second->exposeSharedState(state_ptr, shared_b_ptr) ||
        napi_set_named_property(env_ptr, exports_ptr, "sharedA", shared_a_ptr) != napi_ok ||
        napi_set_named_property(env_ptr, exports_ptr, "sharedB", shared_b_ptr) != napi_ok)
        return nullptr;
    return exports_ptr;
}
NAPI_MODULE(NODE_GYP_MODULE_NAME, initialize)
