/** @file
 * @brief Native class declaration/registration and generated bridge macros.
 */
#pragma once
#include <lo6rs/reflection/unknown_object.hpp>
#include <lo6rs/reflection/object_view.hpp>
#include <lo6rs/detail/runtime_class_impl.hpp>
#include <mutex>

namespace lo6rs::detail {
// Serialize native builders across classes, including recursive requests.
inline std::recursive_mutex& native_class_build_mutex() {
    static std::recursive_mutex mutex;
    return mutex;
}
struct CNativeClassBuildGuard {
    CClassInfo*& m_pSlot;
    bool m_bComplete = false;
    ~CNativeClassBuildGuard() {
        if (!m_bComplete)
            m_pSlot = nullptr;
    }
};
} // namespace lo6rs::detail

#define LO6RS_DETAIL_JOIN2(a, b) a##b
#define LO6RS_DETAIL_JOIN(a, b) LO6RS_DETAIL_JOIN2(a, b)
/// Declare reflected native identity and promise automatically generated bridges.
/// @param CLASS Native class being declared, inside its class definition.
/// @param PARENT Registered native parent; the reflected hierarchy is single-inheritance.
#define LO6RS_DECLARE_CLASS(CLASS, PARENT) LO6RS_DETAIL_DECLARE_CLASS(CLASS, PARENT, AUTOMATIC)
/// Declare an exceptional native class whose unknown bridge is supplied out of line.
#define LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES(CLASS, PARENT)                                          \
    LO6RS_DETAIL_DECLARE_CLASS(CLASS, PARENT, CUSTOM)
/// Opt out of generated bridges. Such non-final classes cannot be explicit permissive bases.
#define LO6RS_DECLARE_CLASS_NO_BRIDGES(CLASS, PARENT)                                              \
    LO6RS_DETAIL_DECLARE_CLASS(CLASS, PARENT, DISABLED)
#define LO6RS_DETAIL_DECLARE_CLASS(CLASS, PARENT, CONTRACT)                                        \
public:                                                                                            \
    using Lo6rsSelf = CLASS;                                                                       \
    using Lo6rsParent = PARENT;                                                                    \
    static constexpr auto LO6RS_BRIDGE_CONTRACT = ::lo6rs::detail::NativeBridgeContract::CONTRACT; \
    static const ::lo6rs::CClassInfo& staticClassInfo() {                                          \
        return getClassInfo();                                                                     \
    }                                                                                              \
    static const ::lo6rs::CClassInfo& getClassInfo();                                              \
    static std::unique_ptr<::lo6rs::CObject> lo6rsMakeCustomUnknown();                             \
    static std::unique_ptr<::lo6rs::CObject> lo6rsMakeUnknown() {                                  \
        return ::lo6rs::detail::make_unknown(staticClassInfo());                                   \
    }                                                                                              \
    LO6RS_DECLARE_NATIVE_CAST(CLASS, PARENT);                                                      \
    const ::lo6rs::CClassInfo& classInfo() const override {                                        \
        return staticClassInfo();                                                                  \
    }
/// Begin the first-use descriptor builder_ptr; initializes the parent first.
/// Pair with a class terminator in exactly one implementation translation unit.
/// @param HUMAN Canonical human-readable class spelling; not a localized UI label.
#define LO6RS_BEGIN_CLASS(CLASS, HUMAN) LO6RS_BEGIN_CLASS_NAMED(CLASS, #CLASS, HUMAN)
#define LO6RS_BEGIN_CLASS_NAMED(CLASS, PROGRAMMATIC, HUMAN)                                        \
    namespace {                                                                                    \
    [[maybe_unused]] const auto* const LO6RS_DETAIL_JOIN(lo6rs_registrar_,                         \
                                                         __COUNTER__) = &CLASS::getClassInfo();    \
    }                                                                                              \
    const ::lo6rs::CClassInfo& CLASS::getClassInfo() {                                             \
        std::lock_guard lock(::lo6rs::detail::native_class_build_mutex());                         \
        static std::unique_ptr<::lo6rs::CClassInfo> owner_ptr;                                     \
        static ::lo6rs::CClassInfo* info_ptr = nullptr;                                            \
        if (info_ptr)                                                                              \
            return *info_ptr;                                                                      \
        auto builder_ptr = std::make_unique<::lo6rs::CClassInfo>(                                  \
            ::lo6rs::CName{PROGRAMMATIC, HUMAN}, &Lo6rsParent::staticClassInfo());                 \
        ::lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};                                   \
        info_ptr = builder_ptr.get();
/// Register a property with independent native and persistent names.
#define LO6RS_PRESENTED_PROPERTY_NAMED(MEMBER, PROGRAMMATIC, HUMAN, PRESENTATION, ...)             \
    builder_ptr->addProperty(::lo6rs::CName{PROGRAMMATIC, HUMAN}, &Lo6rsSelf::MEMBER,              \
                             (__VA_ARGS__), (PRESENTATION))
/// Register a property with an explicit PropertyPresentation policy, not native constness.
#define LO6RS_PRESENTED_PROPERTY(MEMBER, HUMAN, PRESENTATION, ...)                                 \
    LO6RS_PRESENTED_PROPERTY_NAMED(MEMBER, #MEMBER, HUMAN, PRESENTATION, __VA_ARGS__)
/// Register a native member with a persistent name independent of its C++ identifier.
#define LO6RS_PROPERTY_NAMED(MEMBER, PROGRAMMATIC, HUMAN, ...)                                     \
    builder_ptr->addProperty(::lo6rs::CName{PROGRAMMATIC, HUMAN}, &Lo6rsSelf::MEMBER, (__VA_ARGS__))
/// Register a native pointer-to-member and a semantic descriptor of its exact type.
/// The descriptor controls reflected operations, not direct C++ assignment.
#define LO6RS_PROPERTY(MEMBER, HUMAN, ...) LO6RS_PROPERTY_NAMED(MEMBER, #MEMBER, HUMAN, __VA_ARGS__)
/// Attach a property-local validator to a previously declared native member.
/// The result callback takes a const native value reference and active diagnostic
/// context; the legacy one-argument callback throws on rejection.
#define LO6RS_PROPERTY_CONSTRAINT(MEMBER, ...)                                                     \
    builder_ptr->addPropertyConstraint<decltype(Lo6rsSelf::MEMBER)>(#MEMBER, (__VA_ARGS__))
/// Bind an ordinary reflected field's physical codec without changing its semantic type.
#define LO6RS_PROPERTY_FIELD_TYPE(MEMBER, ...)                                                     \
    builder_ptr->setPropertyFieldType(#MEMBER, (__VA_ARGS__))
/// Bind a native property's editor and rich-script value view independently of persistence.
#define LO6RS_PROPERTY_INTERACTION_TYPE(MEMBER, ...)                                               \
    builder_ptr->setPropertyInteractionType(#MEMBER, (__VA_ARGS__))
/// Register a native method with its result descriptor and optional named parameters.
/// Use LO6RS_METHOD_NAMED to disambiguate an overloaded native method pointer.
#define LO6RS_METHOD(MEMBER, HUMAN, ...)                                                           \
    builder_ptr->addMethod(::lo6rs::CName{#MEMBER, HUMAN}, &Lo6rsSelf::MEMBER, __VA_ARGS__)
#define LO6RS_METHOD_NAMED(PROGRAMMATIC, HUMAN, POINTER, ...)                                      \
    builder_ptr->addMethod(::lo6rs::CName{PROGRAMMATIC, HUMAN}, (POINTER), __VA_ARGS__)
/// Register an invocation-only member without manufacturing a serialization type.
#define LO6RS_NATIVE_METHOD(MEMBER, HUMAN, ...)                                                    \
    LO6RS_NATIVE_METHOD_NAMED(#MEMBER, HUMAN, &Lo6rsSelf::MEMBER __VA_OPT__(, ) __VA_ARGS__)
#define LO6RS_NATIVE_METHOD_NAMED(PROGRAMMATIC, HUMAN, POINTER, ...)                               \
    builder_ptr->addNativeMethod(::lo6rs::CName{PROGRAMMATIC, HUMAN},                              \
                                 (POINTER)__VA_OPT__(, ) __VA_ARGS__)
/// Register an explicit historical field profile; it does not replace the native schema.
#define LO6RS_PROFILE(PROGRAMMATIC, HUMAN, ...)                                                    \
    builder_ptr->addProfile(::lo6rs::CName{PROGRAMMATIC, HUMAN}, __VA_ARGS__)
#define LO6RS_PROFILE_NAMED(PROGRAMMATIC, HUMAN, CLASS_PROGRAMMATIC, CLASS_HUMAN, ...)             \
    builder_ptr->addProfile(::lo6rs::CName{PROGRAMMATIC, HUMAN}, __VA_ARGS__,                      \
                            ::lo6rs::CName{CLASS_PROGRAMMATIC, CLASS_HUMAN})
#define LO6RS_CLASS_METADATA(KEY, ...) builder_ptr->addMetadata((KEY), (__VA_ARGS__))
#define LO6RS_PROPERTY_METADATA_NAMED(PROGRAMMATIC, KEY, ...)                                      \
    builder_ptr->addPropertyMetadata((PROGRAMMATIC), (KEY), (__VA_ARGS__))
#define LO6RS_PROPERTY_METADATA(MEMBER, KEY, ...)                                                  \
    LO6RS_PROPERTY_METADATA_NAMED(#MEMBER, KEY, __VA_ARGS__)
// Detect a nonempty scoped X-macro list without requiring an empty default
// definition (which would otherwise conflict with the consumer's #define).
#define LO6RS_DETAIL_METHOD_PROBE(...) , 1
#define LO6RS_DETAIL_METHOD_PRESENT_I(_0, _1, ...) _1
#define LO6RS_DETAIL_METHOD_PRESENT(...) LO6RS_DETAIL_METHOD_PRESENT_I(__VA_ARGS__, 0)
#define LO6RS_DETAIL_HAS_METHODS                                                                   \
    LO6RS_DETAIL_METHOD_PRESENT(DEFINE_EACH_METHOD_FOR_LO6RS(LO6RS_DETAIL_METHOD_PROBE))
#define LO6RS_DETAIL_UNPAREN(...) __VA_ARGS__
// Resolve the two valid tokens before emitting C++. An unrecognized token
// selects 0, which is diagnosed by registration rather than emitted as an
// undefined function-like macro in the generated runtime class.
#define LO6RS_DETAIL_RUNTIME_METHOD_required , 1
#define LO6RS_DETAIL_RUNTIME_METHOD_fallback_allowed , 2
#define LO6RS_DETAIL_RUNTIME_POLICY(POLICY)                                                        \
    LO6RS_DETAIL_METHOD_PRESENT(LO6RS_DETAIL_JOIN(LO6RS_DETAIL_RUNTIME_METHOD_, POLICY))
#define LO6RS_DETAIL_REGISTER_METHOD(POLICY, RESULT, METHOD, KEY, PARAMS, QUAL, ARGS, HUMAN,       \
                                     FALLBACK, ...)                                                \
    static_assert(LO6RS_DETAIL_RUNTIME_POLICY(POLICY) != 0,                                        \
                  "invalid generated runtime override policy: " #POLICY                            \
                  " (expected required or fallback_allowed)");                                     \
    static_assert(::lo6rs::detail::CGeneratedSignature<RESULT(Lo6rsSelf::*) PARAMS QUAL>::value,   \
                  "generated methods require non-noexcept const or nonconst value signatures");    \
    builder_ptr->addGeneratedMethod(                                                               \
        ::lo6rs::CName{KEY, HUMAN},                                                                \
        static_cast<RESULT(Lo6rsSelf::*) PARAMS QUAL>(&Lo6rsSelf::METHOD), __VA_ARGS__);           \
    builder_ptr->markRuntimeExtensible(KEY,                                                        \
                                       LO6RS_DETAIL_RUNTIME_POLICY(POLICY) == 2                    \
                                           ? ::lo6rs::detail::RuntimeOverride_fallback_allowed     \
                                           : ::lo6rs::detail::RuntimeOverride_required);
#define LO6RS_DETAIL_UNKNOWN_METHOD(POLICY, RESULT, METHOD, KEY, PARAMS, QUAL, ARGS, HUMAN,        \
                                    FALLBACK, ...)                                                 \
    RESULT METHOD PARAMS QUAL override FALLBACK
// Select the runtime implementation at preprocessing time. The policy
// selector expands aliases before choosing the implementation.
#define LO6RS_DETAIL_RUNTIME_METHOD(POLICY, ...)                                                   \
    LO6RS_DETAIL_JOIN(LO6RS_DETAIL_RUNTIME_METHOD_,                                                \
                      LO6RS_DETAIL_RUNTIME_POLICY(POLICY))(__VA_ARGS__)
#define LO6RS_DETAIL_RUNTIME_INVOKE(RESULT, KEY, PARAMS, QUAL, ARGS)                               \
    return ::lo6rs::detail::invoke_generated<RESULT, RESULT(Lo6rsDeclaring::*) PARAMS QUAL>(       \
        ::lo6rs::CObjectView(*this), KEY, {LO6RS_DETAIL_UNPAREN ARGS});
#define LO6RS_DETAIL_RUNTIME_METHOD_1(RESULT, METHOD, KEY, PARAMS, QUAL, ARGS, HUMAN, FALLBACK,    \
                                      ...)                                                         \
    RESULT METHOD PARAMS QUAL override {                                                           \
        LO6RS_DETAIL_RUNTIME_INVOKE(RESULT, KEY, PARAMS, QUAL, ARGS)                               \
    }
#define LO6RS_DETAIL_RUNTIME_METHOD_2(RESULT, METHOD, KEY, PARAMS, QUAL, ARGS, HUMAN, FALLBACK,    \
                                      ...)                                                         \
    RESULT METHOD PARAMS QUAL override {                                                           \
        if (::lo6rs::detail::has_generated_implementation<RESULT(Lo6rsDeclaring::*) PARAMS QUAL>(  \
                *this, KEY)) {                                                                     \
            LO6RS_DETAIL_RUNTIME_INVOKE(RESULT, KEY, PARAMS, QUAL, ARGS)                           \
        }                                                                                          \
        FALLBACK                                                                                   \
    }
// Keep rejected rows syntactically well-formed. Registration's static_assert
// makes selector 0 ill-formed; it can never register a required override.
#define LO6RS_DETAIL_RUNTIME_METHOD_0(...) LO6RS_DETAIL_RUNTIME_METHOD_1(__VA_ARGS__)
/// Publish a header-visible virtual signature list for generated descendant bridges.
/// Place at global namespace scope after CLASS is declared. LIST is expanded
/// here, so it can be undefined immediately afterward. Each row specifies
/// policy, C++ signature, logical method identity, forwarded arguments,
/// explicit fallback body and the ordinary reflected result/parameter descriptors.
#define LO6RS_DECLARE_INHERITABLE_METHODS(CLASS, LIST)                                             \
    template <> struct lo6rs::detail::CGeneratedMethodContract<CLASS> {                            \
        static_assert(!std::is_final_v<CLASS>, "final class cannot expose generated overrides");   \
        static_assert(CLASS::LO6RS_BRIDGE_CONTRACT == NativeBridgeContract::AUTOMATIC,             \
                      "inheritable methods require automatic native bridges");                     \
        static constexpr bool PRESENT = true;                                                      \
        static void registerMethods(::lo6rs::CClassInfo* builder_ptr) {                            \
            using Lo6rsSelf = CLASS;                                                               \
            LIST(LO6RS_DETAIL_REGISTER_METHOD)                                                     \
        }                                                                                          \
        static bool contains(std::string_view key) {                                               \
            const std::initializer_list<std::string_view> keys{LIST(LO6RS_DETAIL_METHOD_KEY)};     \
            return std::find(keys.begin(), keys.end(), key) != keys.end();                         \
        }                                                                                          \
        template <class Native, class Parent> struct CUnknown : Parent {                           \
            using Lo6rsSelf [[maybe_unused]] = Native;                                             \
            using Parent::Parent;                                                                  \
            LIST(LO6RS_DETAIL_UNKNOWN_METHOD)                                                      \
        };                                                                                         \
        template <class Native, class Parent> struct CRuntime : Parent {                           \
            using Lo6rsSelf [[maybe_unused]] = Native;                                             \
            using Lo6rsDeclaring = CLASS;                                                          \
            using Parent::Parent;                                                                  \
            LIST(LO6RS_DETAIL_RUNTIME_METHOD)                                                      \
        };                                                                                         \
    };
#define LO6RS_DETAIL_GENERATE_0() ::lo6rs::detail::install_default_bridges<Lo6rsSelf>(*builder_ptr);
// Generated local classes may be abstract for invalid lists; the explicit
// completeness assertion in install_method_bridges diagnoses that contract.
#define LO6RS_DETAIL_GENERATE_1()                                                                  \
    DEFINE_EACH_METHOD_FOR_LO6RS(LO6RS_DETAIL_REGISTER_METHOD)                                     \
    [&]<class Native>() {                                                                          \
        if constexpr (!std::is_final_v<Native>) {                                                  \
            static_assert(Native::LO6RS_BRIDGE_CONTRACT ==                                         \
                              ::lo6rs::detail::NativeBridgeContract::AUTOMATIC,                    \
                          "scoped generated methods require automatic native bridges");            \
            using Lo6rsSelf [[maybe_unused]] = Native;                                             \
            using Layers = ::lo6rs::detail::CGeneratedBridgeLayers<Native>;                        \
            using RuntimeParent = typename Layers::CRuntime;                                       \
            struct CUnknownInternal : Layers::CUnknown {                                           \
                ::lo6rs::detail::CNativeClassId nativeExactClass() const noexcept override {       \
                    return ::lo6rs::detail::native_class_id<CUnknownInternal>();                  \
                }                                                                                  \
                DEFINE_EACH_METHOD_FOR_LO6RS(LO6RS_DETAIL_UNKNOWN_METHOD)                          \
            };                                                                                     \
            struct CRuntimeDefinedInternal : RuntimeParent {                                       \
                using RuntimeParent::RuntimeParent;                                                \
                using Lo6rsDeclaring = Native;                                                     \
                DEFINE_EACH_METHOD_FOR_LO6RS(LO6RS_DETAIL_RUNTIME_METHOD)                          \
            };                                                                                     \
            ::lo6rs::detail::install_method_bridges<CUnknownInternal, CRuntimeDefinedInternal,     \
                                                    Native>(                                       \
                *builder_ptr, {DEFINE_EACH_METHOD_FOR_LO6RS(LO6RS_DETAIL_METHOD_KEY)});            \
        } else {                                                                                   \
            static_assert(!std::is_final_v<Native>,                                                \
                          "final class cannot expose generated overrides");                        \
        }                                                                                          \
    }.template operator()<Lo6rsSelf>();
#define LO6RS_DETAIL_METHOD_KEY(POLICY, RESULT, METHOD, KEY, PARAMS, QUAL, ARGS, HUMAN, FALLBACK,  \
                                ...)                                                               \
    KEY,
/// Finish registration and generate native bridges from the scoped method list, if any.
/// The descriptor is validated and permanently published; no later builder_ptr
/// operation is allowed. Incomplete automatic bridges are compile-time errors.
#define LO6RS_END_CLASS()                                                                          \
    ::lo6rs::detail::CGeneratedMethodContract<Lo6rsSelf>::registerMethods(builder_ptr.get());      \
    LO6RS_DETAIL_JOIN(LO6RS_DETAIL_GENERATE_, LO6RS_DETAIL_HAS_METHODS)()                          \
        LO6RS_DETAIL_END_CLASS(false)
/// Finish an explicitly recovery-only native descriptor, not an authoritative runtime class.
#define LO6RS_END_UNKNOWN_CLASS()                                                                  \
    static_assert(Lo6rsSelf::LO6RS_BRIDGE_CONTRACT ==                                              \
                      ::lo6rs::detail::NativeBridgeContract::DISABLED,                             \
                  "recovery-only class requires LO6RS_DECLARE_CLASS_NO_BRIDGES");                  \
    builder_ptr->markRecoveryOnly();                                                               \
    LO6RS_DETAIL_END_CLASS(true)
#define LO6RS_DETAIL_END_CLASS(INTERNAL)                                                           \
    builder_ptr->setFactory<Lo6rsSelf>();                                                          \
    ::lo6rs::detail::register_native_class(*builder_ptr, INTERNAL);                                \
    owner_ptr = std::move(builder_ptr);                                                            \
    guard.m_bComplete = true;                                                                      \
    return *info_ptr;                                                                              \
    }
/// Explicit archive anchor when a class's translation unit would otherwise be
/// discarded by a static-library linker. Place once at namespace scope.
#define LO6RS_LINK_CLASS(CLASS)                                                                    \
    namespace {                                                                                    \
    [[maybe_unused]] const auto* const LO6RS_DETAIL_JOIN(lo6rs_anchor_,                            \
                                                         __COUNTER__) = &CLASS::getClassInfo();    \
    }

/// Exceptional factories provide an out-of-line symbol. The native class's
/// ordinary definition takes its address, so a missing custom implementation
/// cannot be deferred to recovery. Legacy overrides for otherwise eligible
/// classes remain available through the explicit registration table.
#define LO6RS_REGISTER_UNKNOWN(BASE, PLACEHOLDER)                                                  \
    std::unique_ptr<::lo6rs::CObject> BASE::lo6rsMakeCustomUnknown() {                             \
        static_assert(std::derived_from<PLACEHOLDER, BASE> && !std::same_as<PLACEHOLDER, BASE> &&  \
                          std::default_initializable<PLACEHOLDER> &&                               \
                          !std::is_abstract_v<PLACEHOLDER>,                                        \
                      "unknown placeholder must be a concrete compatible subclass");               \
        return std::make_unique<PLACEHOLDER>();                                                    \
    }                                                                                              \
    namespace {                                                                                    \
    [[maybe_unused]] const bool LO6RS_DETAIL_JOIN(lo6rs_unknown_override_, __COUNTER__) = [] {     \
        ::lo6rs::detail::unknown_factories().emplace_back(&BASE::staticClassInfo,                  \
                                                          &BASE::lo6rsMakeCustomUnknown);          \
        return true;                                                                               \
    }();                                                                                           \
    }
/// Define a recovery-only placeholder while preserving its explicit wire identity.
#define LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(BASE, PLACEHOLDER, PROGRAMMATIC, HUMAN)                  \
    struct PLACEHOLDER : BASE {                                                                    \
        LO6RS_DECLARE_CLASS_NO_BRIDGES(PLACEHOLDER, BASE);                                         \
    };                                                                                             \
    LO6RS_BEGIN_CLASS_NAMED(PLACEHOLDER, PROGRAMMATIC, HUMAN)                                      \
    LO6RS_END_UNKNOWN_CLASS() LO6RS_REGISTER_UNKNOWN(BASE, PLACEHOLDER)

/// Compatibility convenience: the native placeholder name is its wire name.
#define LO6RS_DEFINE_UNKNOWN_OBJECT(BASE, PLACEHOLDER, HUMAN)                                      \
    LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(BASE, PLACEHOLDER, #PLACEHOLDER, HUMAN)
