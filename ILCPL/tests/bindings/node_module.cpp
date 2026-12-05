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
static std::shared_ptr<CCounter> echo_shared_counter(std::shared_ptr<CCounter> pValue) {
    return pValue;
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

static napi_value initialize(napi_env pEnv, napi_value pExports) {
    auto pObjects = std::make_shared<CObjectRegistry>();
    auto binding = node::CBinding::create(pEnv, pObjects);
    if (!binding)
        return nullptr;
    napi_value pCast{};
    if (!binding->exposeNumericCast(pCast) ||
        napi_set_named_property(pEnv, pExports, "asNative", pCast) != napi_ok)
        return nullptr;
    napi_value pReference{}, pBigReference{}, pBoolReference{}, pNamedReceiver{};
    if (!binding->exposeReferenceCell<int>(pReference) ||
        !binding->exposeReferenceCell<unsigned long long>(pBigReference) ||
        !binding->exposeReferenceCell<bool>(pBoolReference) ||
        napi_set_named_property(pEnv, pExports, "intReference", pReference) != napi_ok ||
        napi_set_named_property(pEnv, pExports, "bigReference", pBigReference) != napi_ok ||
        napi_set_named_property(pEnv, pExports, "boolReference", pBoolReference) != napi_ok ||
        napi_get_global(pEnv, &pNamedReceiver) != napi_ok)
        return nullptr;
    CTypeCatalog types;
    const auto inc = CFunction::bind<&increment>(types);
    const auto count = CFunction::bind<&destructions>(types);
    const auto integer = CFunction::bind<&integer_choice>(types);
    const auto floating = CFunction::bind<&floating_choice>(types);
    auto publish = [&](const char* pName, CCallableHandle target) {
        napi_value pValue{};
        return binding->write(BoundaryValue{std::move(target)}, pValue) &&
               napi_set_named_property(pEnv, pExports, pName, pValue) == napi_ok;
    };
    const auto increment_ref = CFunction::bind<&increment_reference>(types);
    if (!publish("incrementReference",
                 make_callable([pObjects, increment_ref](std::span<const BoundaryValue> args,
                                                        std::pmr::memory_resource* pResource) {
                     return increment_ref.invoke(*pObjects, args, {}, pResource);
                 })) ||
        !publish("named", binding->captureNamed(pNamedReceiver, "ilcplNamed")))
        return nullptr;
    const auto borrowed = pObjects->borrow(g_borrowedValue);
    const auto get_borrowed =
        CFunction::bind<&borrowed_reference, ReturnLifetime::REGISTERED_OBJECT>(types);
    if (!borrowed ||
        !publish("borrowedReference", make_callable([pObjects, get_borrowed](
                                                        std::span<const BoundaryValue> args,
                                                        std::pmr::memory_resource* pResource) {
            return get_borrowed.invoke(*pObjects, args, {}, pResource);
        })) ||
        !publish("invalidateBorrowed", make_callable([pObjects, borrowed](
                                                         std::span<const BoundaryValue> args,
                                                         std::pmr::memory_resource* pResource) {
            if (!args.empty())
                return CInvocationResult{{}, InvocationError::WRONG_ARITY, {}, ConversionError::NONE};
            return function_detail::return_value(pObjects->invalidate(borrowed), pResource);
        })))
        return nullptr;
    const auto behavior = CFunction::bind<&echo_behavior>(types);
    if (!publish("behavior", make_callable([behavior](std::span<const BoundaryValue> args,
                                                      std::pmr::memory_resource* pResource) {
                     return behavior.invoke(args, {}, pResource);
                 })))
        return nullptr;
    if (!publish("applyBehavior", make_callable([](std::span<const BoundaryValue> args,
                                                   std::pmr::memory_resource* pResource) {
                     if (args.size() != 1)
                         return CInvocationResult{
                             {}, InvocationError::WRONG_ARITY, {}, ConversionError::NONE};
                     const auto callback = convert<CCallableHandle>(args[0]);
                     if (!callback)
                         return CInvocationResult{
                             {}, InvocationError::ARGUMENT_CONVERSION, 0, callback.m_error};
                     CTypeCatalog types(pResource);
                     const auto result = CScriptFunction<Behavior(Behavior)>::bind(
                                             types, *callback.m_value, {}, pResource)
                                             .invoke(Behavior::FEEDING);
                     if (!result)
                         return CInvocationResult{
                             {}, result.m_error, result.m_argumentIndex, result.m_conversionError, {}};
                     return function_detail::return_value(*result.m_value, pResource);
                 })))
        return nullptr;
    if (!publish("destructions", make_callable([count](std::span<const BoundaryValue> args,
                                                       std::pmr::memory_resource* pResource) {
                     return count.invoke(args, {}, pResource);
                 })))
        return nullptr;
    if (!publish("increment", make_callable([inc](std::span<const BoundaryValue> args,
                                                  std::pmr::memory_resource* pResource) {
                     return inc.invoke(args, {}, pResource);
                 })))
        return nullptr;
    if (!publish("choose", make_callable([integer, floating](std::span<const BoundaryValue> args,
                                                             std::pmr::memory_resource* pResource) {
                     const std::array<COverloadCandidate, 2> candidates{{{integer}, {floating}}};
                     return invoke_overload(candidates, args, {}, pResource).m_invocation;
                 })))
        return nullptr;
    if (!publish("echo", make_callable([](std::span<const BoundaryValue> args,
                                          std::pmr::memory_resource* pResource) {
                     if (args.size() != 1)
                         return CInvocationResult{
                             {}, InvocationError::WRONG_ARITY, {}, ConversionError::NONE};
                     return CInvocationResult{overload_detail::copy_value(args[0], pResource),
                                             InvocationError::NONE,
                                             {},
                                             ConversionError::NONE};
                 })))
        return nullptr;
    if (!publish("apply", make_callable([](std::span<const BoundaryValue> args,
                                           std::pmr::memory_resource* pResource) {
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
                     CTypeCatalog types(pResource);
                     auto native =
                         CScriptFunction<int(int)>::bind(types, *callback.m_value, {}, pResource)
                             .invoke(*value.m_value);
                     if (!native)
                         return CInvocationResult{{},
                                                 native.m_error,
                                                 native.m_argumentIndex,
                                                 native.m_conversionError,
                                                 std::move(native.m_message)};
                     return CInvocationResult{function_detail::to_boundary(*native.m_value, pResource),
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
    napi_value pConstructor{};
    if (!counter || !binding->exposeClass(*counter, pConstructor) ||
        napi_set_named_property(pEnv, pExports, "Counter", pConstructor) != napi_ok)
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
                 make_callable([pObjects, factory](std::span<const BoundaryValue> args,
                                                  std::pmr::memory_resource* pResource) {
                     return factory.invoke(*pObjects, args, {}, pResource);
                 })))
        return nullptr;
    const auto shared_factory = CFunction::bind<&make_shared_counter>(types);
    const auto shared_echo = CFunction::bind<&echo_shared_counter>(types);
    if (!publish("makeSharedCounter",
                 make_callable([pObjects, shared_factory](std::span<const BoundaryValue> args,
                                                         std::pmr::memory_resource* pResource) {
                     return shared_factory.invoke(*pObjects, args, {}, pResource);
                 })) ||
        !publish("echoSharedCounter",
                 make_callable([pObjects, shared_echo](std::span<const BoundaryValue> args,
                                                      std::pmr::memory_resource* pResource) {
                     return shared_echo.invoke(*pObjects, args, {}, pResource);
                 })))
        return nullptr;
    const auto same = CFunction::bind<&same_counter, ReturnLifetime::REGISTERED_OBJECT>(types);
    const auto view = CFunction::bind<&read_counter, ReturnLifetime::REGISTERED_OBJECT>(types);
    if (!publish("sameCounter", make_callable([pObjects, same](std::span<const BoundaryValue> args,
                                                              std::pmr::memory_resource* pResource) {
                     return same.invoke(*pObjects, args, {}, pResource);
                 })) ||
        !publish("viewCounter", make_callable([pObjects, view](std::span<const BoundaryValue> args,
                                                              std::pmr::memory_resource* pResource) {
                     return view.invoke(*pObjects, args, {}, pResource);
                 })))
        return nullptr;
    pObjects->registerBase<CGauge, CGaugeBase>();
    static const auto gauge_get = CMethod::bind<&CGaugeBase::read>(types);
    static const auto gauge_set = CMethod::bind<&CGaugeBase::write>(types);
    static const std::array<CMethodCandidate, 1> gauge_read{{{gauge_get}}};
    static const std::array<CNamedMethod, 1> gauge_methods{{{"read", gauge_read}}};
    static const std::array<CNamedProperty, 1> gauge_properties{{{"value", gauge_get, gauge_set}}};
    static const std::array<CConstructorCandidate, 1> gauge_constructors{
        {{CConstructor::bind<CGauge>(types)}}};
    const auto gauge = CClass::bind<CGauge, CGaugeBase>(types, "Gauge", gauge_methods,
                                                      gauge_properties, gauge_constructors);
    napi_value pGaugeConstructor{};
    if (!gauge || !binding->exposeClass(*gauge, pGaugeConstructor) ||
        napi_set_named_property(pEnv, pExports, "Gauge", pGaugeConstructor) != napi_ok)
        return nullptr;
    const auto read_free = CFunction::bind<&read_gauge>(types);
    const auto write_free = CFunction::bind<&write_gauge>(types);
    if (!publish("readGauge",
                 make_callable([pObjects, read_free](std::span<const BoundaryValue> args,
                                                    std::pmr::memory_resource* pResource) {
                     return read_free.invoke(*pObjects, args, {}, pResource);
                 })) ||
        !publish("writeGauge",
                 make_callable([pObjects, write_free](std::span<const BoundaryValue> args,
                                                     std::pmr::memory_resource* pResource) {
                     return write_free.invoke(*pObjects, args, {}, pResource);
                 })))
        return nullptr;
    auto second = node::CBinding::create(pEnv, pObjects);
    auto pState = std::make_shared<CSharedState>();
    napi_value pSecondConstructor{}, pSharedA{}, pSharedB{};
    if (!second || !second->exposeClass(*counter, pSecondConstructor) ||
        !binding->exposeSharedState(pState, pSharedA) ||
        !second->exposeSharedState(pState, pSharedB) ||
        napi_set_named_property(pEnv, pExports, "sharedA", pSharedA) != napi_ok ||
        napi_set_named_property(pEnv, pExports, "sharedB", pSharedB) != napi_ok)
        return nullptr;
    return pExports;
}
NAPI_MODULE(NODE_GYP_MODULE_NAME, initialize)
