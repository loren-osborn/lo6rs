/** @file
 * @brief Native class declaration/registration and generated bridge macros.
 */
#pragma once
#include <lo6rs/reflection/unknown_object.hpp>
#include <lo6rs/reflection/object_view.hpp>
#include <lo6rs/detail/runtime_class_impl.hpp>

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
    using lo6rs_self = CLASS;                                                                      \
    using lo6rs_parent = PARENT;                                                                   \
    static constexpr auto lo6rs_bridge_contract = ::lo6rs::detail::NativeBridgeContract::CONTRACT; \
    static const ::lo6rs::CClassInfo& static_class_info();                                         \
    static std::unique_ptr<::lo6rs::CObject> lo6rs_make_custom_unknown();                          \
    static std::unique_ptr<::lo6rs::CObject> lo6rs_make_unknown() {                                \
        return ::lo6rs::detail::make_unknown(static_class_info());                                 \
    }                                                                                              \
    const ::lo6rs::CClassInfo& class_info() const override {                                       \
        return static_class_info();                                                                \
    }
/// Begin the first-use descriptor builder; initializes the parent first.
/// Pair with a class terminator in exactly one implementation translation unit.
/// @param HUMAN Canonical human-readable class spelling; not a localized UI label.
#define LO6RS_BEGIN_CLASS(CLASS, HUMAN) LO6RS_BEGIN_CLASS_NAMED(CLASS, #CLASS, HUMAN)
#define LO6RS_BEGIN_CLASS_NAMED(CLASS, PROGRAMMATIC, HUMAN)                                        \
    namespace {                                                                                    \
    [[maybe_unused]] const auto* const LO6RS_DETAIL_JOIN(lo6rs_registrar_,                         \
                                                         __LINE__) = &CLASS::static_class_info();  \
    }                                                                                              \
    const ::lo6rs::CClassInfo& CLASS::static_class_info() {                                        \
        static const auto info = [] { \
            auto builder=std::make_unique<::lo6rs::CClassInfo>(::lo6rs::Name{PROGRAMMATIC,HUMAN}, &lo6rs_parent::static_class_info());
/// Register a property with an explicit PropertyPresentation policy, not native constness.
#define LO6RS_PRESENTED_PROPERTY(MEMBER, HUMAN, PRESENTATION, ...)                                 \
    builder->add_property(::lo6rs::Name{#MEMBER, HUMAN}, &lo6rs_self::MEMBER, (__VA_ARGS__),       \
                          (PRESENTATION))
/// Register a native pointer-to-member and a semantic descriptor of its exact type.
/// The descriptor controls reflected operations, not direct C++ assignment.
#define LO6RS_PROPERTY(MEMBER, HUMAN, ...)                                                         \
    builder->add_property(::lo6rs::Name{#MEMBER, HUMAN}, &lo6rs_self::MEMBER, (__VA_ARGS__))
/// Register a native method with its result descriptor and optional named parameters.
/// Use LO6RS_METHOD_NAMED to disambiguate an overloaded native method pointer.
#define LO6RS_METHOD(MEMBER, HUMAN, ...)                                                           \
    builder->add_method(::lo6rs::Name{#MEMBER, HUMAN}, &lo6rs_self::MEMBER, __VA_ARGS__)
#define LO6RS_METHOD_NAMED(PROGRAMMATIC, HUMAN, POINTER, ...)                                      \
    builder->add_method(::lo6rs::Name{PROGRAMMATIC, HUMAN}, (POINTER), __VA_ARGS__)
/// Register an explicit historical field profile; it does not replace the native schema.
#define LO6RS_PROFILE(PROGRAMMATIC, HUMAN, ...)                                                    \
    builder->add_profile(::lo6rs::Name{PROGRAMMATIC, HUMAN}, __VA_ARGS__)
#define LO6RS_PROFILE_NAMED(PROGRAMMATIC, HUMAN, CLASS_PROGRAMMATIC, CLASS_HUMAN, ...)             \
    builder->add_profile(::lo6rs::Name{PROGRAMMATIC, HUMAN}, __VA_ARGS__,                          \
                         ::lo6rs::Name{CLASS_PROGRAMMATIC, CLASS_HUMAN})
#define LO6RS_CLASS_METADATA(KEY, ...) builder->add_metadata((KEY), (__VA_ARGS__))
#define LO6RS_PROPERTY_METADATA(MEMBER, KEY, ...)                                                  \
    builder->add_property_metadata(#MEMBER, (KEY), (__VA_ARGS__))
// Detect a nonempty scoped X-macro list without requiring an empty default
// definition (which would otherwise conflict with the consumer's #define).
#define LO6RS_DETAIL_METHOD_PROBE(...) , 1
#define LO6RS_DETAIL_METHOD_PRESENT_I(_0, _1, ...) _1
#define LO6RS_DETAIL_METHOD_PRESENT(...) LO6RS_DETAIL_METHOD_PRESENT_I(__VA_ARGS__, 0)
#define LO6RS_DETAIL_HAS_METHODS                                                                   \
    LO6RS_DETAIL_METHOD_PRESENT(DEFINE_EACH_METHOD_FOR_LO6RS(LO6RS_DETAIL_METHOD_PROBE))
#define LO6RS_DETAIL_UNPAREN(...) __VA_ARGS__
#define LO6RS_DETAIL_REGISTER_METHOD(POLICY, RESULT, METHOD, KEY, PARAMS, QUAL, ARGS, HUMAN,       \
                                     FALLBACK, ...)                                                \
    static_assert(::lo6rs::detail::CGeneratedSignature<RESULT(lo6rs_self::*) PARAMS QUAL>::value,   \
                  "generated methods require non-noexcept const or nonconst value signatures");    \
    builder->add_method(::lo6rs::Name{KEY, HUMAN},                                                 \
                        static_cast<RESULT(lo6rs_self::*) PARAMS QUAL>(&lo6rs_self::METHOD),       \
                        __VA_ARGS__);                                                              \
    builder->mark_runtime_extensible(                                                              \
        KEY, ::lo6rs::detail::LO6RS_DETAIL_JOIN(RuntimeOverride_, POLICY));
#define LO6RS_DETAIL_UNKNOWN_METHOD(POLICY, RESULT, METHOD, KEY, PARAMS, QUAL, ARGS, HUMAN,        \
                                    FALLBACK, ...)                                                 \
    RESULT METHOD PARAMS QUAL override FALLBACK
// Select the runtime implementation at preprocessing time. The outer JOIN
// expands aliases before pasting the policy token onto the implementation.
#define LO6RS_DETAIL_RUNTIME_METHOD(POLICY, ...)                                                   \
    LO6RS_DETAIL_JOIN(LO6RS_DETAIL_RUNTIME_METHOD_, POLICY)(__VA_ARGS__)
#define LO6RS_DETAIL_RUNTIME_INVOKE(RESULT, KEY, ARGS)                                             \
    return ::lo6rs::detail::invoke_generated<RESULT>(::lo6rs::CObjectView(*this), KEY,              \
                                                     {LO6RS_DETAIL_UNPAREN ARGS});
#define LO6RS_DETAIL_RUNTIME_METHOD_required(RESULT, METHOD, KEY, PARAMS, QUAL, ARGS, HUMAN,       \
                                             FALLBACK, ...)                                        \
    RESULT METHOD PARAMS QUAL override {                                                           \
        LO6RS_DETAIL_RUNTIME_INVOKE(RESULT, KEY, ARGS)                                             \
    }
#define LO6RS_DETAIL_RUNTIME_METHOD_fallback_allowed(RESULT, METHOD, KEY, PARAMS, QUAL, ARGS,      \
                                                     HUMAN, FALLBACK, ...)                         \
    RESULT METHOD PARAMS QUAL override {                                                           \
        if (::lo6rs::detail::has_generated_implementation(*this, KEY)) {                           \
            LO6RS_DETAIL_RUNTIME_INVOKE(RESULT, KEY, ARGS)                                         \
        }                                                                                          \
        FALLBACK                                                                                   \
    }
/// Publish a header-visible virtual signature list for generated descendant bridges.
/// Place at global namespace scope after CLASS is declared. LIST is expanded
/// here, so it can be undefined immediately afterward. Each row specifies
/// policy, C++ signature, logical method identity, forwarded arguments,
/// explicit fallback body and the ordinary reflected result/parameter descriptors.
#define LO6RS_DECLARE_INHERITABLE_METHODS(CLASS, LIST)                                             \
    template <> struct lo6rs::detail::CGeneratedMethodContract<CLASS> {                             \
        static_assert(!std::is_final_v<CLASS>, "final class cannot expose generated overrides");   \
        static_assert(CLASS::lo6rs_bridge_contract == NativeBridgeContract::AUTOMATIC,             \
                      "inheritable methods require automatic native bridges");                     \
        static constexpr bool present = true;                                                      \
        static void register_methods(::lo6rs::CClassInfo* builder) {                               \
            using lo6rs_self = CLASS;                                                              \
            LIST(LO6RS_DETAIL_REGISTER_METHOD)                                                     \
        }                                                                                          \
        static bool contains(std::string_view key) {                                               \
            const std::initializer_list<std::string_view> keys{LIST(LO6RS_DETAIL_METHOD_KEY)};     \
            return std::find(keys.begin(), keys.end(), key) != keys.end();                         \
        }                                                                                          \
        template <class Native, class Parent> struct Unknown : Parent {                            \
            using lo6rs_self [[maybe_unused]] = Native;                                            \
            using Parent::Parent;                                                                  \
            LIST(LO6RS_DETAIL_UNKNOWN_METHOD)                                                      \
        };                                                                                         \
        template <class Native, class Parent> struct Runtime : Parent {                            \
            using lo6rs_self [[maybe_unused]] = Native;                                            \
            using Parent::Parent;                                                                  \
            LIST(LO6RS_DETAIL_RUNTIME_METHOD)                                                      \
        };                                                                                         \
    };
#define LO6RS_DETAIL_GENERATE_0() ::lo6rs::detail::install_default_bridges<lo6rs_self>(*builder);
#define LO6RS_DETAIL_GENERATE_1()                                                                  \
    DEFINE_EACH_METHOD_FOR_LO6RS(LO6RS_DETAIL_REGISTER_METHOD)                                     \
    [&]<class Native>() {                                                                          \
        if constexpr (!std::is_final_v<Native>) {                                                  \
            static_assert(Native::lo6rs_bridge_contract ==                                         \
                              ::lo6rs::detail::NativeBridgeContract::AUTOMATIC,                    \
                          "scoped generated methods require automatic native bridges");            \
            using lo6rs_self [[maybe_unused]] = Native;                                            \
            using Layers = ::lo6rs::detail::CGeneratedBridgeLayers<Native>;                         \
            using RuntimeParent = typename Layers::Runtime;                                        \
            struct CUnknown_Internal final : Layers::Unknown {                                     \
                DEFINE_EACH_METHOD_FOR_LO6RS(LO6RS_DETAIL_UNKNOWN_METHOD)                          \
            };                                                                                     \
            struct CRuntimeDefined_Internal final : RuntimeParent {                                \
                using RuntimeParent::RuntimeParent;                                                \
                DEFINE_EACH_METHOD_FOR_LO6RS(LO6RS_DETAIL_RUNTIME_METHOD)                          \
            };                                                                                     \
            ::lo6rs::detail::install_method_bridges<CUnknown_Internal, CRuntimeDefined_Internal,   \
                                                    Native>(                                       \
                *builder, {DEFINE_EACH_METHOD_FOR_LO6RS(LO6RS_DETAIL_METHOD_KEY)});                \
        } else {                                                                                   \
            static_assert(!std::is_final_v<Native>,                                                \
                          "final class cannot expose generated overrides");                        \
        }                                                                                          \
    }.template operator()<lo6rs_self>();
#define LO6RS_DETAIL_METHOD_KEY(POLICY, RESULT, METHOD, KEY, PARAMS, QUAL, ARGS, HUMAN, FALLBACK,  \
                                ...)                                                               \
    KEY,
/// Finish registration and generate native bridges from the scoped method list, if any.
/// The descriptor is validated and permanently published; no later builder
/// operation is allowed. Incomplete automatic bridges are compile-time errors.
#define LO6RS_END_CLASS()                                                                          \
    ::lo6rs::detail::CGeneratedMethodContract<lo6rs_self>::register_methods(builder.get());         \
    LO6RS_DETAIL_JOIN(LO6RS_DETAIL_GENERATE_, LO6RS_DETAIL_HAS_METHODS)()                          \
        LO6RS_DETAIL_END_CLASS(false)
/// Finish an explicitly recovery-only native descriptor, not an authoritative runtime class.
#define LO6RS_END_UNKNOWN_CLASS()                                                                  \
    static_assert(lo6rs_self::lo6rs_bridge_contract ==                                             \
                      ::lo6rs::detail::NativeBridgeContract::DISABLED,                             \
                  "recovery-only class requires LO6RS_DECLARE_CLASS_NO_BRIDGES");                  \
    builder->mark_recovery_only();                                                                 \
    LO6RS_DETAIL_END_CLASS(true)
#define LO6RS_DETAIL_END_CLASS(INTERNAL)                                                           \
    builder->set_factory<lo6rs_self>();                                                            \
    ::lo6rs::detail::register_native_class(*builder, INTERNAL);                                    \
    return builder;                                                                                \
    }                                                                                              \
    ();                                                                                            \
    return *info;                                                                                  \
    }
/// Explicit archive anchor when a class's translation unit would otherwise be
/// discarded by a static-library linker. Place once at namespace scope.
#define LO6RS_LINK_CLASS(CLASS)                                                                    \
    namespace {                                                                                    \
    [[maybe_unused]] const auto* const LO6RS_DETAIL_JOIN(lo6rs_anchor_,                            \
                                                         __LINE__) = &CLASS::static_class_info();  \
    }

/// Exceptional factories provide an out-of-line symbol. The native class's
/// ordinary definition takes its address, so a missing custom implementation
/// cannot be deferred to recovery. Legacy overrides for otherwise eligible
/// classes remain available through the explicit registration table.
#define LO6RS_REGISTER_UNKNOWN(BASE, PLACEHOLDER)                                                  \
    std::unique_ptr<::lo6rs::CObject> BASE::lo6rs_make_custom_unknown() {                          \
        static_assert(std::derived_from<PLACEHOLDER, BASE> && !std::same_as<PLACEHOLDER, BASE> &&  \
                          std::default_initializable<PLACEHOLDER> &&                               \
                          !std::is_abstract_v<PLACEHOLDER>,                                        \
                      "unknown placeholder must be a concrete compatible subclass");               \
        return std::make_unique<PLACEHOLDER>();                                                    \
    }                                                                                              \
    namespace {                                                                                    \
    [[maybe_unused]] const bool LO6RS_DETAIL_JOIN(lo6rs_unknown_override_, __LINE__) = [] {        \
        ::lo6rs::detail::unknown_factories().emplace_back(&BASE::static_class_info,                \
                                                          &BASE::lo6rs_make_custom_unknown);       \
        return true;                                                                               \
    }();                                                                                           \
    }
#define LO6RS_DEFINE_UNKNOWN_OBJECT(BASE, PLACEHOLDER, HUMAN)                                      \
    struct PLACEHOLDER : BASE {                                                                    \
        LO6RS_DECLARE_CLASS_NO_BRIDGES(PLACEHOLDER, BASE);                                         \
    };                                                                                             \
    LO6RS_BEGIN_CLASS(PLACEHOLDER, HUMAN)                                                          \
    LO6RS_END_UNKNOWN_CLASS() LO6RS_REGISTER_UNKNOWN(BASE, PLACEHOLDER)
