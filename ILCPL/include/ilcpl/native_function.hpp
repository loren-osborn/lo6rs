#pragma once

#include <ilcpl/conversions.hpp>
#include <ilcpl/function_signature.hpp>

#include <array>
#include <compare>
#include <functional>
#include <tuple>
#include <utility>

namespace ilcpl {

enum class InvocationError {
    NONE,
    WRONG_ARITY,
    ARGUMENT_CONVERSION,
    NATIVE_EXCEPTION,
    NO_VIABLE_OVERLOAD,
    AMBIGUOUS_OVERLOAD,
    INVALID_RECEIVER,
    HANDLE_EXHAUSTED,
    UNKNOWN_MEMBER,
    READ_ONLY_MEMBER,
    INVALID_CALLABLE,
    SCRIPT_EXCEPTION,
    RETURN_CONVERSION,
    MISSING_RESULT,
    UNEXPECTED_RESULT,
    MISSING_OBJECT_REGISTRY,
    INVALID_RETURN_LIFETIME
};

/// Explicit contract for non-owning pointer and reference results.
enum class ReturnLifetime { NONE, REGISTERED_OBJECT, RECEIVER };

/// A smaller score is preferable for one argument. Never sum scores over arguments.
struct CArgumentScore {
    ConversionRank m_rank = ConversionRank::INCOMPATIBLE;
    unsigned m_notationPenalty = 0;
    unsigned m_narrowingPenalty = 0;
    unsigned m_widthDistance = 0;
    unsigned m_qualificationPenalty = 0;
    auto operator<=>(const CArgumentScore&) const = default;
};

struct CArgumentMatch {
    CArgumentScore m_score;
    ConversionError m_error = ConversionError::NONE;
    [[nodiscard]] explicit operator bool() const noexcept {
        return m_error == ConversionError::NONE;
    }
};

/// A successful void invocation has no value; null is a distinct value.
struct CInvocationResult {
    std::optional<BoundaryValue> m_value;
    InvocationError m_error = InvocationError::NONE;
    std::optional<std::size_t> m_argumentIndex;
    ConversionError m_conversionError = ConversionError::NONE;
    std::optional<std::pmr::string> m_message = {};
    [[nodiscard]] explicit operator bool() const noexcept {
        return m_error == InvocationError::NONE;
    }
};

namespace function_detail {

template <class T>
inline constexpr bool DIRECT_TYPE =
    (std::is_arithmetic_v<T> && std::is_same_v<T, std::remove_cv_t<T>>) ||
    std::is_same_v<T, std::string_view> || std::is_same_v<T, std::nullptr_t> ||
    std::is_same_v<T, CObjectHandle> || std::is_same_v<T, CCallableHandle> || RegisteredEnum<T>;

template <class T> BoundaryValue to_boundary(T value, std::pmr::memory_resource* resource_ptr) {
    if constexpr (RegisteredEnum<T>) {
        using Integer = std::underlying_type_t<T>;
        using Transport =
            std::conditional_t<std::is_signed_v<Integer>, std::int64_t, std::uint64_t>;
        static_assert(std::numeric_limits<Integer>::digits <=
                      std::numeric_limits<Transport>::digits);
        const auto name = CEnumDescriptor<T>(CEnumTraits<T>::MEMBERS).name(value);
        return CEnumerationValue{type_id<T>(), static_cast<Transport>(static_cast<Integer>(value)),
                                 name.value_or(std::string_view{})};
    } else if constexpr (std::is_same_v<T, CObjectHandle> || std::is_same_v<T, CCallableHandle>) {
        return value;
    } else if constexpr (std::is_same_v<T, std::string_view>) {
        return std::pmr::string(value, resource_ptr);
    } else if constexpr (std::is_same_v<T, std::nullptr_t>) {
        return CNull{};
    } else if constexpr (std::is_same_v<T, bool>) {
        return value;
    } else {
        CNumericPreference preference;
        preference.m_widthBits = conversion_detail::native_width_bits<T>();
        preference.m_nativeType = type_id<T>();
        if constexpr (std::is_floating_point_v<T>) {
            preference.m_category = NumericCategory::FLOATING_POINT;
            return CNumber{static_cast<long double>(value), preference};
        } else if constexpr (std::is_signed_v<T>) {
            static_assert(std::numeric_limits<T>::digits <= 63);
            preference.m_category = NumericCategory::SIGNED_INTEGER;
            return CNumber{static_cast<std::int64_t>(value), preference};
        } else {
            static_assert(std::numeric_limits<T>::digits <= 64);
            preference.m_category = NumericCategory::UNSIGNED_INTEGER;
            return CNumber{static_cast<std::uint64_t>(value), preference};
        }
    }
}

// Native enum results must denote an actual declared member. Keep the typed
// value until the destination binding chooses its own representation.
inline bool valid_boundary_enum(const BoundaryValue& value) noexcept {
    const auto* member_ptr = std::get_if<CEnumerationValue>(&value);
    return !member_ptr || !member_ptr->m_name.empty();
}

template <class T>
CInvocationResult return_value(T value, std::pmr::memory_resource* resource_ptr) {
    auto boundary = to_boundary<T>(value, resource_ptr);
    if (!valid_boundary_enum(boundary))
        return {{}, InvocationError::RETURN_CONVERSION, {}, ConversionError::INVALID_ENUM};
    return {std::move(boundary), InvocationError::NONE, {}, ConversionError::NONE};
}

template <class T> CArgumentMatch assess(const BoundaryValue& value, CConversionPolicy policy) {
    const auto converted = convert<T>(value, policy);
    CArgumentMatch match{{converted.m_rank}, converted.m_error};
    if (!converted)
        return match;
    if constexpr (std::is_arithmetic_v<T> && !std::is_same_v<T, bool>) {
        const auto* number_ptr = std::get_if<CNumber>(&value);
        const auto* text_ptr = std::get_if<std::pmr::string>(&value);
        // Integer-shaped strings prefer integer destinations if no string overload exists.
        if constexpr (std::is_floating_point_v<T>) {
            if (text_ptr &&
                conversion_detail::decimal_grammar(conversion_detail::trim(*text_ptr), true))
                match.m_score.m_notationPenalty = 1;
        }
        std::optional<unsigned> width;
        if (number_ptr) {
            const auto category = number_ptr->m_preference.m_category;
            if (category == NumericCategory::UNSPECIFIED ||
                (std::is_floating_point_v<T> && category == NumericCategory::FLOATING_POINT) ||
                (std::is_integral_v<T> && category != NumericCategory::FLOATING_POINT))
                width = number_ptr->m_preference.m_widthBits;
        }
        // Use a real source width when available, otherwise conventional int width.
        // There is no default floating width: an exact float/double tie stays ambiguous.
        if constexpr (std::is_integral_v<T>) {
            if (!width)
                width = conversion_detail::native_width_bits<int>();
        }
        if (width) {
            constexpr unsigned TARGET = conversion_detail::native_width_bits<T>();
            match.m_score.m_narrowingPenalty = TARGET < *width ? 1u : 0u;
            match.m_score.m_widthDistance = TARGET < *width ? *width - TARGET : TARGET - *width;
        }
    }
    return match;
}

} // namespace function_detail

/// Assess a direct native value without executing a callable. External
/// transports use the identical scoring policy as ILCPL's native binders.
template <class T>
[[nodiscard]] CArgumentMatch assess_direct_argument(const BoundaryValue& value,
                                                    CConversionPolicy policy = {}) {
    static_assert(function_detail::DIRECT_TYPE<T>);
    return function_detail::assess<T>(value, policy);
}

/// Invoke an already-prepared native callable. Holders expose get() and own
/// or borrow the exact native arguments for the duration of the invocation.
/// Application adapters may retain their own storage and validation rules.
/// Unlike the neutral BoundaryValue API, this typed seam preserves native
/// reference results and propagates exceptions to the calling adapter.
template <class Callable, class Tuple>
decltype(auto) invoke_prepared(Callable&& callable, Tuple& prepared) {
    return std::apply(
        [&](auto&... holders) -> decltype(auto) {
            return std::invoke(std::forward<Callable>(callable), holders.get()...);
        },
        prepared);
}

/// Runtime-selected member pointers use the same prepared-call path, without
/// requiring a compile-time non-type template argument or an owning handle.
template <class Method, class Receiver, class Tuple>
decltype(auto) invoke_prepared_member(Method method, Receiver& receiver, Tuple& prepared) {
    static_assert(std::is_member_function_pointer_v<Method>);
    return invoke_prepared(
        [&](auto&&... args) -> decltype(auto) {
            return std::invoke(method, receiver, std::forward<decltype(args)>(args)...);
        },
        prepared);
}

namespace object_call_detail {

// Direct primitives use the existing conversion machinery. Native references,
// pointers and copyable class values bind a compatible retained handle instead.
// No copies of native objects are made while assessing overload candidates.
template <class T> struct CArgument {
    using U = std::remove_reference_t<T>;
    static constexpr bool DIRECT = function_detail::DIRECT_TYPE<T>;
    static constexpr bool POINTER = std::is_pointer_v<T>;
    static constexpr bool REFERENCE = std::is_lvalue_reference_v<T>;
    using Target = std::conditional_t<POINTER, std::remove_pointer_t<T>,
                                      std::conditional_t<REFERENCE, U, const U>>;
    using Storage = std::conditional_t<DIRECT, T, Target*>;
    static_assert(DIRECT || (!std::is_rvalue_reference_v<T> && std::is_object_v<Target> &&
                             !std::is_volatile_v<Target> && !std::is_array_v<Target> &&
                             (POINTER || REFERENCE || std::is_copy_constructible_v<T>)),
                  "unsupported native object argument");
    CConversionResult<Storage> m_converted;
    CObjectHandle m_retained;

    static CArgument prepare(const BoundaryValue& value, CConversionPolicy policy) {
        using namespace conversion_detail;
        if constexpr (DIRECT) {
            return {convert<T>(value, policy), {}};
        } else {
            if (!valid_policy(policy))
                return {failure<Storage>(ConversionError::INVALID_POLICY), {}};
            if constexpr (POINTER) {
                if (std::holds_alternative<CNull>(value))
                    return {success(static_cast<Storage>(nullptr), ConversionRank::LOSSLESS), {}};
            }
            if (const auto* handle_ptr = std::get_if<CObjectHandle>(&value)) {
                if (auto* address_ptr = handle_ptr->template getCompatible<Target>()) {
                    const auto rank = handle_ptr->type() != type_id<std::remove_const_t<Target>>()
                                          ? ConversionRank::LOSSLESS
                                      : (POINTER || REFERENCE) && std::is_const_v<Target> &&
                                              !handle_ptr->isConst()
                                          ? ConversionRank::PROMOTION
                                          : ConversionRank::PREFERRED;
                    return {success(address_ptr, rank), *handle_ptr};
                }
            }
            return {failure<Storage>(ConversionError::INCOMPATIBLE), {}};
        }
    }
    static CArgumentMatch assess(const BoundaryValue& value, CConversionPolicy policy) {
        if constexpr (DIRECT) {
            return function_detail::assess<T>(value, policy);
        } else {
            const auto argument = prepare(value, policy);
            CArgumentMatch match{{argument.m_converted.m_rank}, argument.m_converted.m_error};
            if constexpr ((POINTER || REFERENCE) && std::is_const_v<Target>) {
                if (match && argument.m_retained && !argument.m_retained.isConst() &&
                    argument.m_converted.m_rank == ConversionRank::LOSSLESS)
                    match.m_score.m_qualificationPenalty = 1;
            }
            return match;
        }
    }
    decltype(auto) get() {
        if constexpr (DIRECT || POINTER)
            return *m_converted.m_value;
        else if constexpr (REFERENCE)
            return static_cast<T>(**m_converted.m_value);
        else
            return static_cast<const U&>(**m_converted.m_value);
    }
};

// A shared-pointer value uses the pointee handle, not an exposed smart-pointer
// object. Preserve the original control block rather than inventing ownership.
template <class T> struct CArgument<std::shared_ptr<T>> {
    using Storage = std::shared_ptr<T>;
    static_assert(std::is_object_v<T> && !std::is_volatile_v<T> && !std::is_array_v<T>,
                  "unsupported shared pointer argument");
    CConversionResult<Storage> m_converted;
    CObjectHandle m_retained;

    static CArgument prepare(const BoundaryValue& value, CConversionPolicy policy) {
        using namespace conversion_detail;
        if (!valid_policy(policy))
            return {failure<Storage>(ConversionError::INVALID_POLICY), {}};
        if (std::holds_alternative<CNull>(value))
            return {success(Storage{}, ConversionRank::LOSSLESS), {}};
        if (const auto* handle_ptr = std::get_if<CObjectHandle>(&value)) {
            if (auto object = handle_ptr->template getShared<T>()) {
                const auto rank = handle_ptr->type() != type_id<std::remove_const_t<T>>()
                                      ? ConversionRank::LOSSLESS
                                  : std::is_const_v<T> && !handle_ptr->isConst()
                                      ? ConversionRank::PROMOTION
                                      : ConversionRank::PREFERRED;
                return {success(std::move(object), rank), *handle_ptr};
            }
        }
        return {failure<Storage>(ConversionError::INCOMPATIBLE), {}};
    }
    static CArgumentMatch assess(const BoundaryValue& value, CConversionPolicy policy) {
        const auto argument = prepare(value, policy);
        CArgumentMatch match{{argument.m_converted.m_rank}, argument.m_converted.m_error};
        if constexpr (std::is_const_v<T>) {
            if (match && argument.m_retained && !argument.m_retained.isConst() &&
                argument.m_converted.m_rank == ConversionRank::LOSSLESS)
                match.m_score.m_qualificationPenalty = 1;
        }
        return match;
    }
    Storage get() {
        return std::move(*m_converted.m_value);
    }
};

template <class R, bool Noexcept, class... Args> struct CSignature {
    static inline constexpr const CFunctionSignature& SIGNATURE =
        function_signature<R, Noexcept, Args...>();
    static void registerTypes(CTypeCatalog& catalog) {
        register_signature(catalog, SIGNATURE);
    }
    static CArgumentMatch assess(std::size_t index, const BoundaryValue& value,
                                 CConversionPolicy policy) {
        using Assessor = CArgumentMatch (*)(const BoundaryValue&, CConversionPolicy);
        constexpr std::array<Assessor, sizeof...(Args)> ASSESSORS{&CArgument<Args>::assess...};
        if (index >= ASSESSORS.size())
            return {{}, ConversionError::INCOMPATIBLE};
        return ASSESSORS[index](value, policy);
    }
};

inline CInvocationResult failure(InvocationError error) {
    return {{}, error, {}, ConversionError::NONE};
}

// Prepare all arguments before executing user code. The callable returns a
// neutral invocation result, allowing constructors to use the same path.
template <class... Args, class Callable, std::size_t... I>
CInvocationResult call(Callable&& callable, [[maybe_unused]] std::span<const BoundaryValue> values,
                       [[maybe_unused]] CConversionPolicy policy, std::index_sequence<I...>) {
    [[maybe_unused]] auto prepared = std::tuple{CArgument<Args>::prepare(values[I], policy)...};
    CInvocationResult result;
    (
        [&] {
            const auto& converted = std::get<I>(prepared).m_converted;
            if (!converted && result) {
                result.m_error = InvocationError::ARGUMENT_CONVERSION;
                result.m_argumentIndex = I;
                result.m_conversionError = converted.m_error;
            }
        }(),
        ...);
    if (!result)
        return result;
    return invoke_prepared(std::forward<Callable>(callable), prepared);
}

template <class... Args, class Callable>
CInvocationResult invoke(CObjectRegistry& objects, Callable&& callable,
                         std::span<const BoundaryValue> values, CConversionPolicy policy) {
    if (values.size() != sizeof...(Args))
        return failure(InvocationError::WRONG_ARITY);
    auto execution = objects.execution();
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    try {
        return call<Args...>(std::forward<Callable>(callable), values, policy,
                             std::index_sequence_for<Args...>{});
    } catch (...) {
        return failure(InvocationError::NATIVE_EXCEPTION);
    }
#else
    return call<Args...>(std::forward<Callable>(callable), values, policy,
                         std::index_sequence_for<Args...>{});
#endif
}

inline CInvocationResult handle_result(CObjectHandle handle) {
    if (!handle)
        return failure(InvocationError::HANDLE_EXHAUSTED);
    return {BoundaryValue{std::move(handle)}, InvocationError::NONE, {}, ConversionError::NONE};
}

template <class R>
using ReturnTarget =
    std::remove_reference_t<std::conditional_t<std::is_pointer_v<R>, std::remove_pointer_t<R>, R>>;
template <class R>
inline constexpr bool INDIRECT_RETURN =
    (std::is_pointer_v<R> || std::is_lvalue_reference_v<R>) && std::is_object_v<ReturnTarget<R>> &&
    !std::is_volatile_v<ReturnTarget<R>> && !std::is_array_v<ReturnTarget<R>>;

template <class R, ReturnLifetime Lifetime>
CInvocationResult reference_result(CObjectRegistry& objects, R value,
                                   const CObjectHandle& receiver = {}) {
    static_assert(INDIRECT_RETURN<R> && Lifetime != ReturnLifetime::NONE);
    auto* address_ptr = [&] {
        if constexpr (std::is_pointer_v<R>)
            return value;
        else
            return std::addressof(value);
    }();
    if (!address_ptr)
        return {BoundaryValue{CNull{}}, InvocationError::NONE, {}, ConversionError::NONE};
    auto handle = [&] {
        if constexpr (Lifetime == ReturnLifetime::RECEIVER)
            return objects.alias(receiver, *address_ptr);
        else
            return objects.findRegistered(*address_ptr);
    }();
    if (!handle)
        return failure(InvocationError::INVALID_RETURN_LIFETIME);
    return handle_result(std::move(handle));
}

template <class T> struct CUniqueReturn {
    static constexpr bool SUPPORTED = false;
    static constexpr bool UNIQUE = false;
};
template <class T, class D> struct CUniqueReturn<std::unique_ptr<T, D>> {
    static constexpr bool UNIQUE = true;
    static constexpr bool SUPPORTED = std::is_same_v<D, std::default_delete<T>> &&
                                      std::is_object_v<T> && !std::is_const_v<T> &&
                                      !std::is_volatile_v<T> && !std::is_array_v<T>;
};
template <class T> struct CSharedReturn {
    static constexpr bool SUPPORTED = false;
    static constexpr bool SHARED = false;
};
template <class T> struct CSharedReturn<std::shared_ptr<T>> {
    static constexpr bool SHARED = true;
    static constexpr bool SUPPORTED =
        std::is_object_v<T> && !std::is_volatile_v<T> && !std::is_array_v<T>;
};
template <class R>
inline constexpr bool OWNED_CLASS_RETURN =
    std::is_class_v<R> && !std::is_const_v<R> && std::is_move_constructible_v<R> &&
    (!CUniqueReturn<R>::UNIQUE || CUniqueReturn<R>::SUPPORTED) &&
    (!CSharedReturn<R>::SHARED || CSharedReturn<R>::SUPPORTED);

template <class R> CInvocationResult owned_result(CObjectRegistry& objects, R value) {
    if constexpr (CUniqueReturn<R>::SUPPORTED) {
        if (!value)
            return {BoundaryValue{CNull{}}, InvocationError::NONE, {}, ConversionError::NONE};
        return handle_result(objects.adopt(value));
    } else if constexpr (CSharedReturn<R>::SUPPORTED) {
        if (!value)
            return {BoundaryValue{CNull{}}, InvocationError::NONE, {}, ConversionError::NONE};
        if (!value.use_count())
            return failure(InvocationError::INVALID_RETURN_LIFETIME);
        auto handle = objects.share(value);
        if (!handle)
            return failure(InvocationError::INVALID_RETURN_LIFETIME);
        return handle_result(std::move(handle));
    } else {
        return handle_result(objects.make<R>(std::move(value)));
    }
}

// Free and member functions share argument preparation and ranking.
template <auto Function, ReturnLifetime Lifetime, class R, bool Noexcept, class... Args>
struct CFreeFunctionBinding : CSignature<R, Noexcept, Args...> {
    static_assert(
        (Lifetime == ReturnLifetime::NONE &&
         (std::is_void_v<R> || function_detail::DIRECT_TYPE<R> || OWNED_CLASS_RETURN<R>)) ||
            (Lifetime == ReturnLifetime::REGISTERED_OBJECT && INDIRECT_RETURN<R>),
        "non-owning free-function results require the registered_object lifetime contract");
    static constexpr bool REQUIRES_REGISTRY =
        !(function_detail::DIRECT_TYPE<Args> && ...) ||
        (!std::is_void_v<R> && !function_detail::DIRECT_TYPE<R>);
    static void registerTypes(CTypeCatalog& catalog) {
        CSignature<R, Noexcept, Args...>::registerTypes(catalog);
        catalog.registerType<decltype(Function)>();
    }
    static CInvocationResult invoke(CObjectRegistry* objects_ptr,
                                    std::span<const BoundaryValue> arguments,
                                    CConversionPolicy policy,
                                    std::pmr::memory_resource* resource_ptr) {
        if (arguments.size() != sizeof...(Args))
            return failure(InvocationError::WRONG_ARITY);
        if (REQUIRES_REGISTRY && !objects_ptr)
            return failure(InvocationError::MISSING_OBJECT_REGISTRY);
        auto callable = [&](auto&&... args) -> CInvocationResult {
            if constexpr (std::is_void_v<R>) {
                Function(std::forward<decltype(args)>(args)...);
                return {};
            } else if constexpr (function_detail::DIRECT_TYPE<R>) {
                return function_detail::return_value<R>(
                    Function(std::forward<decltype(args)>(args)...), resource_ptr);
            } else if constexpr (INDIRECT_RETURN<R>) {
                return reference_result<R, Lifetime>(
                    *objects_ptr, Function(std::forward<decltype(args)>(args)...));
            } else {
                return owned_result<R>(*objects_ptr,
                                       Function(std::forward<decltype(args)>(args)...));
            }
        };
        if (objects_ptr)
            return object_call_detail::invoke<Args...>(*objects_ptr, callable, arguments, policy);
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
        try {
            return call<Args...>(callable, arguments, policy, std::index_sequence_for<Args...>{});
        } catch (...) {
            return failure(InvocationError::NATIVE_EXCEPTION);
        }
#else
        return call<Args...>(callable, arguments, policy, std::index_sequence_for<Args...>{});
#endif
    }
};

template <auto Function, ReturnLifetime Lifetime, class Pointer = decltype(Function)>
struct CFunctionBinding;
template <auto Function, ReturnLifetime Lifetime, class R, class... Args>
struct CFunctionBinding<Function, Lifetime, R (*)(Args...)>
    : CFreeFunctionBinding<Function, Lifetime, R, false, Args...> {};
template <auto Function, ReturnLifetime Lifetime, class R, class... Args>
struct CFunctionBinding<Function, Lifetime, R (*)(Args...) noexcept>
    : CFreeFunctionBinding<Function, Lifetime, R, true, Args...> {};

} // namespace object_call_detail

/// Descriptor of an explicitly registered ordinary C++ free/static function.
/// The exact typed function is selected by the application at compile time.
/// Signature metadata has static storage and does not borrow the catalog.
class CFunction {
public:
    template <auto Function, ReturnLifetime Lifetime = ReturnLifetime::NONE>
    [[nodiscard]] static CFunction bind(CTypeCatalog& catalog) {
        static_assert(Function != nullptr, "A registered function must not be null");
        using B = object_call_detail::CFunctionBinding<Function, Lifetime>;
        B::registerTypes(catalog);
        return CFunction{&B::SIGNATURE, &B::invoke, &B::assess};
    }
    [[nodiscard]] const CFunctionSignature& signature() const noexcept {
        return *m_pSignature;
    }
    [[nodiscard]] CArgumentMatch assessArgument(std::size_t index, const BoundaryValue& value,
                                                CConversionPolicy policy = {}) const {
        return m_pAssess(index, value, policy);
    }
    [[nodiscard]] CInvocationResult
    invoke(std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
           std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) const {
        return m_pInvoke(nullptr, arguments, policy, resource_ptr);
    }
    [[nodiscard]] CInvocationResult
    invoke(CObjectRegistry& objects, std::span<const BoundaryValue> arguments,
           CConversionPolicy policy = {},
           std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) const {
        return m_pInvoke(&objects, arguments, policy, resource_ptr);
    }

private:
    using Invoker = CInvocationResult (*)(CObjectRegistry*, std::span<const BoundaryValue>,
                                          CConversionPolicy, std::pmr::memory_resource*);
    using Assessor = CArgumentMatch (*)(std::size_t, const BoundaryValue&, CConversionPolicy);
    CFunction(const CFunctionSignature* signature_ptr, Invoker invoke_ptr,
              Assessor assess_ptr) noexcept
        : m_pSignature(signature_ptr), m_pInvoke(invoke_ptr), m_pAssess(assess_ptr) {}
    const CFunctionSignature* m_pSignature;
    Invoker m_pInvoke;
    Assessor m_pAssess;
};

} // namespace ilcpl
