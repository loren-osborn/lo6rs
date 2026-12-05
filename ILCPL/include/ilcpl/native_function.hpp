#pragma once

#include <ilcpl/conversions.hpp>
#include <ilcpl/type_catalog.hpp>

#include <array>
#include <compare>
#include <tuple>
#include <utility>

namespace ilcpl {

struct CParameter {
    const CNativeType* type;
};

struct CFunctionSignature {
    const CNativeType* return_type;
    std::span<const CParameter> parameters;
    bool is_noexcept;
};

enum class InvocationError {
    none,
    wrong_arity,
    argument_conversion,
    native_exception,
    no_viable_overload,
    ambiguous_overload,
    invalid_receiver,
    handle_exhausted,
    unknown_member,
    read_only_member,
    invalid_callable,
    script_exception,
    return_conversion,
    missing_result,
    unexpected_result,
    missing_object_registry,
    invalid_return_lifetime
};

/// Explicit contract for non-owning pointer and reference results.
enum class ReturnLifetime { none, registered_object, receiver };

/// A smaller score is preferable for one argument. Never sum scores over arguments.
struct ArgumentScore {
    ConversionRank rank = ConversionRank::incompatible;
    unsigned notation_penalty = 0;
    unsigned narrowing_penalty = 0;
    unsigned width_distance = 0;
    unsigned qualification_penalty = 0;
    auto operator<=>(const ArgumentScore&) const = default;
};

struct ArgumentMatch {
    ArgumentScore score;
    ConversionError error = ConversionError::none;
    [[nodiscard]] explicit operator bool() const noexcept {
        return error == ConversionError::none;
    }
};

/// A successful void invocation has no value; null is a distinct value.
struct InvocationResult {
    std::optional<BoundaryValue> value;
    InvocationError error = InvocationError::none;
    std::optional<std::size_t> argument_index;
    ConversionError conversion_error = ConversionError::none;
    std::optional<std::pmr::string> message = {};
    [[nodiscard]] explicit operator bool() const noexcept {
        return error == InvocationError::none;
    }
};

namespace function_detail {

template <class T>
inline constexpr bool direct_type =
    (std::is_arithmetic_v<T> && std::is_same_v<T, std::remove_cv_t<T>>) ||
    std::is_same_v<T, std::string_view> || std::is_same_v<T, std::nullptr_t> ||
    std::is_same_v<T, ObjectHandle> || std::is_same_v<T, CallableHandle> || RegisteredEnum<T>;

template <class T> BoundaryValue to_boundary(T value, std::pmr::memory_resource* resource) {
    if constexpr (RegisteredEnum<T>) {
        using Integer = std::underlying_type_t<T>;
        using Transport =
            std::conditional_t<std::is_signed_v<Integer>, std::int64_t, std::uint64_t>;
        static_assert(std::numeric_limits<Integer>::digits <=
                      std::numeric_limits<Transport>::digits);
        const auto name = EnumDescriptor<T>(EnumTraits<T>::members).name(value);
        return EnumerationValue{type_id<T>(), static_cast<Transport>(static_cast<Integer>(value)),
                                name.value_or(std::string_view{})};
    } else if constexpr (std::is_same_v<T, ObjectHandle> || std::is_same_v<T, CallableHandle>) {
        return value;
    } else if constexpr (std::is_same_v<T, std::string_view>) {
        return std::pmr::string(value, resource);
    } else if constexpr (std::is_same_v<T, std::nullptr_t>) {
        return Null{};
    } else if constexpr (std::is_same_v<T, bool>) {
        return value;
    } else {
        NumericPreference preference;
        preference.width_bits = sizeof(T) * CHAR_BIT;
        preference.native_type = type_id<T>();
        if constexpr (std::is_floating_point_v<T>) {
            preference.category = NumericCategory::floating_point;
            return Number{static_cast<long double>(value), preference};
        } else if constexpr (std::is_signed_v<T>) {
            static_assert(std::numeric_limits<T>::digits <= 63);
            preference.category = NumericCategory::signed_integer;
            return Number{static_cast<std::int64_t>(value), preference};
        } else {
            static_assert(std::numeric_limits<T>::digits <= 64);
            preference.category = NumericCategory::unsigned_integer;
            return Number{static_cast<std::uint64_t>(value), preference};
        }
    }
}

// Native enum results must denote an actual declared member. Keep the typed
// value until the destination binding chooses its own representation.
inline bool valid_boundary_enum(const BoundaryValue& value) noexcept {
    const auto* member = std::get_if<EnumerationValue>(&value);
    return !member || !member->name.empty();
}

template <class T> InvocationResult return_value(T value, std::pmr::memory_resource* resource) {
    auto boundary = to_boundary<T>(value, resource);
    if (!valid_boundary_enum(boundary))
        return {{}, InvocationError::return_conversion, {}, ConversionError::invalid_enum};
    return {std::move(boundary), InvocationError::none, {}, ConversionError::none};
}

template <class T> ArgumentMatch assess(const BoundaryValue& value, ConversionPolicy policy) {
    const auto converted = convert<T>(value, policy);
    ArgumentMatch match{{converted.rank}, converted.error};
    if (!converted)
        return match;
    if constexpr (std::is_arithmetic_v<T> && !std::is_same_v<T, bool>) {
        const auto* number = std::get_if<Number>(&value);
        const auto* text = std::get_if<std::pmr::string>(&value);
        // Integer-shaped strings prefer integer destinations if no string overload exists.
        if constexpr (std::is_floating_point_v<T>) {
            if (text && conversion_detail::decimal_grammar(conversion_detail::trim(*text), true))
                match.score.notation_penalty = 1;
        }
        std::optional<unsigned> width;
        if (number) {
            const auto category = number->preference.category;
            if (category == NumericCategory::unspecified ||
                (std::is_floating_point_v<T> && category == NumericCategory::floating_point) ||
                (std::is_integral_v<T> && category != NumericCategory::floating_point))
                width = number->preference.width_bits;
        }
        // Use a real source width when available, otherwise conventional int width.
        // There is no default floating width: an exact float/double tie stays ambiguous.
        if constexpr (std::is_integral_v<T>) {
            if (!width)
                width = sizeof(int) * CHAR_BIT;
        }
        if (width) {
            constexpr unsigned target = sizeof(T) * CHAR_BIT;
            match.score.narrowing_penalty = target < *width ? 1u : 0u;
            match.score.width_distance = target < *width ? *width - target : target - *width;
        }
    }
    return match;
}

} // namespace function_detail

namespace object_call_detail {

// Direct primitives use the existing conversion machinery. Native references,
// pointers and copyable class values bind a compatible retained handle instead.
// No copies of native objects are made while assessing overload candidates.
template <class T> struct Argument {
    using U = std::remove_reference_t<T>;
    static constexpr bool direct = function_detail::direct_type<T>;
    static constexpr bool pointer = std::is_pointer_v<T>;
    static constexpr bool reference = std::is_lvalue_reference_v<T>;
    using Target = std::conditional_t<pointer, std::remove_pointer_t<T>,
                                      std::conditional_t<reference, U, const U>>;
    using Storage = std::conditional_t<direct, T, Target*>;
    static_assert(direct || (!std::is_rvalue_reference_v<T> && std::is_object_v<Target> &&
                             !std::is_volatile_v<Target> && !std::is_array_v<Target> &&
                             (pointer || reference || std::is_copy_constructible_v<T>)),
                  "unsupported native object argument");
    ConversionResult<Storage> converted;
    ObjectHandle retained;

    static Argument prepare(const BoundaryValue& value, ConversionPolicy policy) {
        using namespace conversion_detail;
        if constexpr (direct) {
            return {convert<T>(value, policy), {}};
        } else {
            if (!valid_policy(policy))
                return {failure<Storage>(ConversionError::invalid_policy), {}};
            if constexpr (pointer) {
                if (std::holds_alternative<Null>(value))
                    return {success(static_cast<Storage>(nullptr), ConversionRank::lossless), {}};
            }
            if (const auto* handle = std::get_if<ObjectHandle>(&value)) {
                if (auto* address = handle->template get_compatible<Target>()) {
                    const auto rank =
                        handle->type() != type_id<std::remove_const_t<Target>>()
                            ? ConversionRank::lossless
                        : (pointer || reference) && std::is_const_v<Target> && !handle->is_const()
                            ? ConversionRank::promotion
                            : ConversionRank::preferred;
                    return {success(address, rank), *handle};
                }
            }
            return {failure<Storage>(ConversionError::incompatible), {}};
        }
    }
    static ArgumentMatch assess(const BoundaryValue& value, ConversionPolicy policy) {
        if constexpr (direct) {
            return function_detail::assess<T>(value, policy);
        } else {
            const auto argument = prepare(value, policy);
            ArgumentMatch match{{argument.converted.rank}, argument.converted.error};
            if constexpr ((pointer || reference) && std::is_const_v<Target>) {
                if (match && argument.retained && !argument.retained.is_const() &&
                    argument.converted.rank == ConversionRank::lossless)
                    match.score.qualification_penalty = 1;
            }
            return match;
        }
    }
    decltype(auto) get() {
        if constexpr (direct || pointer)
            return *converted.value;
        else if constexpr (reference)
            return static_cast<T>(**converted.value);
        else
            return static_cast<const U&>(**converted.value);
    }
};

// A shared-pointer value uses the pointee handle, not an exposed smart-pointer
// object. Preserve the original control block rather than inventing ownership.
template <class T> struct Argument<std::shared_ptr<T>> {
    using Storage = std::shared_ptr<T>;
    static_assert(std::is_object_v<T> && !std::is_volatile_v<T> && !std::is_array_v<T>,
                  "unsupported shared pointer argument");
    ConversionResult<Storage> converted;
    ObjectHandle retained;

    static Argument prepare(const BoundaryValue& value, ConversionPolicy policy) {
        using namespace conversion_detail;
        if (!valid_policy(policy))
            return {failure<Storage>(ConversionError::invalid_policy), {}};
        if (std::holds_alternative<Null>(value))
            return {success(Storage{}, ConversionRank::lossless), {}};
        if (const auto* handle = std::get_if<ObjectHandle>(&value)) {
            if (auto object = handle->template get_shared<T>()) {
                const auto rank = handle->type() != type_id<std::remove_const_t<T>>()
                                      ? ConversionRank::lossless
                                  : std::is_const_v<T> && !handle->is_const()
                                      ? ConversionRank::promotion
                                      : ConversionRank::preferred;
                return {success(std::move(object), rank), *handle};
            }
        }
        return {failure<Storage>(ConversionError::incompatible), {}};
    }
    static ArgumentMatch assess(const BoundaryValue& value, ConversionPolicy policy) {
        const auto argument = prepare(value, policy);
        ArgumentMatch match{{argument.converted.rank}, argument.converted.error};
        if constexpr (std::is_const_v<T>) {
            if (match && argument.retained && !argument.retained.is_const() &&
                argument.converted.rank == ConversionRank::lossless)
                match.score.qualification_penalty = 1;
        }
        return match;
    }
    Storage get() {
        return std::move(*converted.value);
    }
};

template <class R, bool Noexcept, class... Args> struct Signature {
    static inline constexpr std::array<CParameter, sizeof...(Args)> parameters{
        {{&native_type<Args>()}...}};
    static inline constexpr CFunctionSignature signature{&native_type<R>(), parameters, Noexcept};
    static void register_types(CTypeCatalog& catalog) {
        catalog.registerType<R>();
        (catalog.registerType<Args>(), ...);
    }
    static ArgumentMatch assess(std::size_t index, const BoundaryValue& value,
                                ConversionPolicy policy) {
        using Assessor = ArgumentMatch (*)(const BoundaryValue&, ConversionPolicy);
        constexpr std::array<Assessor, sizeof...(Args)> assessors{&Argument<Args>::assess...};
        if (index >= assessors.size())
            return {{}, ConversionError::incompatible};
        return assessors[index](value, policy);
    }
};

inline InvocationResult failure(InvocationError error) {
    return {{}, error, {}, ConversionError::none};
}

// Prepare all arguments before executing user code. The callable returns a
// neutral invocation result, allowing constructors to use the same path.
template <class... Args, class Callable, std::size_t... I>
InvocationResult call(Callable&& callable, [[maybe_unused]] std::span<const BoundaryValue> values,
                      [[maybe_unused]] ConversionPolicy policy, std::index_sequence<I...>) {
    [[maybe_unused]] auto prepared = std::tuple{Argument<Args>::prepare(values[I], policy)...};
    InvocationResult result;
    (
        [&] {
            const auto& converted = std::get<I>(prepared).converted;
            if (!converted && result) {
                result.error = InvocationError::argument_conversion;
                result.argument_index = I;
                result.conversion_error = converted.error;
            }
        }(),
        ...);
    if (!result)
        return result;
    return std::forward<Callable>(callable)(std::get<I>(prepared).get()...);
}

template <class... Args, class Callable>
InvocationResult invoke(ObjectRegistry& objects, Callable&& callable,
                        std::span<const BoundaryValue> values, ConversionPolicy policy) {
    if (values.size() != sizeof...(Args))
        return failure(InvocationError::wrong_arity);
    auto execution = objects.execution();
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    try {
        return call<Args...>(std::forward<Callable>(callable), values, policy,
                             std::index_sequence_for<Args...>{});
    } catch (...) {
        return failure(InvocationError::native_exception);
    }
#else
    return call<Args...>(std::forward<Callable>(callable), values, policy,
                         std::index_sequence_for<Args...>{});
#endif
}

inline InvocationResult handle_result(ObjectHandle handle) {
    if (!handle)
        return failure(InvocationError::handle_exhausted);
    return {BoundaryValue{std::move(handle)}, InvocationError::none, {}, ConversionError::none};
}

template <class R>
using ReturnTarget =
    std::remove_reference_t<std::conditional_t<std::is_pointer_v<R>, std::remove_pointer_t<R>, R>>;
template <class R>
inline constexpr bool indirect_return =
    (std::is_pointer_v<R> || std::is_lvalue_reference_v<R>) && std::is_object_v<ReturnTarget<R>> &&
    !std::is_volatile_v<ReturnTarget<R>> && !std::is_array_v<ReturnTarget<R>>;

template <class R, ReturnLifetime Lifetime>
InvocationResult reference_result(ObjectRegistry& objects, R value,
                                  const ObjectHandle& receiver = {}) {
    static_assert(indirect_return<R> && Lifetime != ReturnLifetime::none);
    auto* address = [&] {
        if constexpr (std::is_pointer_v<R>)
            return value;
        else
            return std::addressof(value);
    }();
    if (!address)
        return {BoundaryValue{Null{}}, InvocationError::none, {}, ConversionError::none};
    auto handle = [&] {
        if constexpr (Lifetime == ReturnLifetime::receiver)
            return objects.alias(receiver, *address);
        else
            return objects.find_registered(*address);
    }();
    if (!handle)
        return failure(InvocationError::invalid_return_lifetime);
    return handle_result(std::move(handle));
}

template <class T> struct UniqueReturn {
    static constexpr bool supported = false;
    static constexpr bool unique = false;
};
template <class T, class D> struct UniqueReturn<std::unique_ptr<T, D>> {
    static constexpr bool unique = true;
    static constexpr bool supported = std::is_same_v<D, std::default_delete<T>> &&
                                      std::is_object_v<T> && !std::is_const_v<T> &&
                                      !std::is_volatile_v<T> && !std::is_array_v<T>;
};
template <class T> struct SharedReturn {
    static constexpr bool supported = false;
    static constexpr bool shared = false;
};
template <class T> struct SharedReturn<std::shared_ptr<T>> {
    static constexpr bool shared = true;
    static constexpr bool supported =
        std::is_object_v<T> && !std::is_volatile_v<T> && !std::is_array_v<T>;
};
template <class R>
inline constexpr bool owned_class_return =
    std::is_class_v<R> && !std::is_const_v<R> && std::is_move_constructible_v<R> &&
    (!UniqueReturn<R>::unique || UniqueReturn<R>::supported) &&
    (!SharedReturn<R>::shared || SharedReturn<R>::supported);

template <class R> InvocationResult owned_result(ObjectRegistry& objects, R value) {
    if constexpr (UniqueReturn<R>::supported) {
        if (!value)
            return {BoundaryValue{Null{}}, InvocationError::none, {}, ConversionError::none};
        return handle_result(objects.adopt(value));
    } else if constexpr (SharedReturn<R>::supported) {
        if (!value)
            return {BoundaryValue{Null{}}, InvocationError::none, {}, ConversionError::none};
        if (!value.use_count())
            return failure(InvocationError::invalid_return_lifetime);
        auto handle = objects.share(value);
        if (!handle)
            return failure(InvocationError::invalid_return_lifetime);
        return handle_result(std::move(handle));
    } else {
        return handle_result(objects.make<R>(std::move(value)));
    }
}

// Free and member functions share argument preparation and ranking.
template <auto Function, ReturnLifetime Lifetime, class R, bool Noexcept, class... Args>
struct FreeFunctionBinding : Signature<R, Noexcept, Args...> {
    static_assert(
        (Lifetime == ReturnLifetime::none &&
         (std::is_void_v<R> || function_detail::direct_type<R> || owned_class_return<R>)) ||
            (Lifetime == ReturnLifetime::registered_object && indirect_return<R>),
        "non-owning free-function results require the registered_object lifetime contract");
    static constexpr bool requires_registry =
        !(function_detail::direct_type<Args> && ...) ||
        (!std::is_void_v<R> && !function_detail::direct_type<R>);
    static void register_types(CTypeCatalog& catalog) {
        Signature<R, Noexcept, Args...>::register_types(catalog);
        catalog.registerType<decltype(Function)>();
    }
    static InvocationResult invoke(ObjectRegistry* objects,
                                   std::span<const BoundaryValue> arguments,
                                   ConversionPolicy policy, std::pmr::memory_resource* resource) {
        if (arguments.size() != sizeof...(Args))
            return failure(InvocationError::wrong_arity);
        if (requires_registry && !objects)
            return failure(InvocationError::missing_object_registry);
        auto callable = [&](auto&&... args) -> InvocationResult {
            if constexpr (std::is_void_v<R>) {
                Function(std::forward<decltype(args)>(args)...);
                return {};
            } else if constexpr (function_detail::direct_type<R>) {
                return function_detail::return_value<R>(
                    Function(std::forward<decltype(args)>(args)...), resource);
            } else if constexpr (indirect_return<R>) {
                return reference_result<R, Lifetime>(
                    *objects, Function(std::forward<decltype(args)>(args)...));
            } else {
                return owned_result<R>(*objects, Function(std::forward<decltype(args)>(args)...));
            }
        };
        if (objects)
            return object_call_detail::invoke<Args...>(*objects, callable, arguments, policy);
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
        try {
            return call<Args...>(callable, arguments, policy, std::index_sequence_for<Args...>{});
        } catch (...) {
            return failure(InvocationError::native_exception);
        }
#else
        return call<Args...>(callable, arguments, policy, std::index_sequence_for<Args...>{});
#endif
    }
};

template <auto Function, ReturnLifetime Lifetime, class Pointer = decltype(Function)>
struct FunctionBinding;
template <auto Function, ReturnLifetime Lifetime, class R, class... Args>
struct FunctionBinding<Function, Lifetime, R (*)(Args...)>
    : FreeFunctionBinding<Function, Lifetime, R, false, Args...> {};
template <auto Function, ReturnLifetime Lifetime, class R, class... Args>
struct FunctionBinding<Function, Lifetime, R (*)(Args...) noexcept>
    : FreeFunctionBinding<Function, Lifetime, R, true, Args...> {};

} // namespace object_call_detail

/// Descriptor of an explicitly registered ordinary C++ free/static function.
/// The exact typed function is selected by the application at compile time.
/// Signature metadata has static storage and does not borrow the catalog.
class CFunction {
public:
    template <auto Function, ReturnLifetime Lifetime = ReturnLifetime::none>
    [[nodiscard]] static CFunction bind(CTypeCatalog& catalog) {
        static_assert(Function != nullptr, "A registered function must not be null");
        using B = object_call_detail::FunctionBinding<Function, Lifetime>;
        B::register_types(catalog);
        return CFunction{&B::signature, &B::invoke, &B::assess};
    }
    [[nodiscard]] const CFunctionSignature& signature() const noexcept {
        return *signature_;
    }
    [[nodiscard]] ArgumentMatch assess_argument(std::size_t index, const BoundaryValue& value,
                                                ConversionPolicy policy = {}) const {
        return assess_(index, value, policy);
    }
    [[nodiscard]] InvocationResult
    invoke(std::span<const BoundaryValue> arguments, ConversionPolicy policy = {},
           std::pmr::memory_resource* resource = std::pmr::get_default_resource()) const {
        return invoke_(nullptr, arguments, policy, resource);
    }
    [[nodiscard]] InvocationResult
    invoke(ObjectRegistry& objects, std::span<const BoundaryValue> arguments,
           ConversionPolicy policy = {},
           std::pmr::memory_resource* resource = std::pmr::get_default_resource()) const {
        return invoke_(&objects, arguments, policy, resource);
    }

private:
    using Invoker = InvocationResult (*)(ObjectRegistry*, std::span<const BoundaryValue>,
                                         ConversionPolicy, std::pmr::memory_resource*);
    using Assessor = ArgumentMatch (*)(std::size_t, const BoundaryValue&, ConversionPolicy);
    CFunction(const CFunctionSignature* signature, Invoker invoke, Assessor assess) noexcept
        : signature_(signature), invoke_(invoke), assess_(assess) {}
    const CFunctionSignature* signature_;
    Invoker invoke_;
    Assessor assess_;
};

} // namespace ilcpl
