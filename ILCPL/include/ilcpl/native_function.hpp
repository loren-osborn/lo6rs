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

enum class InvocationError { none, wrong_arity, argument_conversion, native_exception,
                             no_viable_overload, ambiguous_overload, invalid_receiver, handle_exhausted, unknown_member, read_only_member, invalid_callable, script_exception,
                             return_conversion, missing_result, unexpected_result };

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
    [[nodiscard]] explicit operator bool() const noexcept { return error == ConversionError::none; }
};

/// A successful void invocation has no value; null is a distinct value.
struct InvocationResult {
    std::optional<BoundaryValue> value;
    InvocationError error = InvocationError::none;
    std::optional<std::size_t> argument_index;
    ConversionError conversion_error = ConversionError::none;
    std::optional<std::pmr::string> message = {};
    [[nodiscard]] explicit operator bool() const noexcept { return error == InvocationError::none; }
};

namespace function_detail {

template <class T>
inline constexpr bool direct_type = (std::is_arithmetic_v<T> && std::is_same_v<T, std::remove_cv_t<T>>) ||
    std::is_same_v<T, std::string_view> || std::is_same_v<T, std::nullptr_t> ||
    std::is_same_v<T, ObjectHandle> || std::is_same_v<T, CallableHandle> || RegisteredEnum<T>;

template <class T> BoundaryValue to_boundary(T value, std::pmr::memory_resource* resource) {
    if constexpr (RegisteredEnum<T>) {
        using Integer = std::underlying_type_t<T>;
        using Transport = std::conditional_t<std::is_signed_v<Integer>, std::int64_t, std::uint64_t>;
        static_assert(std::numeric_limits<Integer>::digits <= std::numeric_limits<Transport>::digits);
        const auto name = EnumDescriptor<T>(EnumTraits<T>::members).name(value);
        return EnumerationValue{type_id<T>(), static_cast<Transport>(static_cast<Integer>(value)), name.value_or(std::string_view{})};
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

template <auto Function, class R, bool Noexcept, class... Args> struct Binding {
    static_assert((direct_type<Args> && ...), "B6 supports direct by-value primitive parameters");
    static_assert(std::is_void_v<R> || direct_type<R>, "B6 supports void and direct primitive results");
    static inline constexpr std::array<CParameter, sizeof...(Args)> parameters{{{&native_type<Args>()}...}};
    static inline constexpr CFunctionSignature signature{&native_type<R>(), parameters, Noexcept};

    static ArgumentMatch assess_argument(std::size_t index, const BoundaryValue& value, ConversionPolicy policy) {
        using Assessor = ArgumentMatch (*)(const BoundaryValue&, ConversionPolicy);
        constexpr std::array<Assessor, sizeof...(Args)> assessors{&assess<Args>...};
        if (index >= assessors.size())
            return {{}, ConversionError::incompatible};
        return assessors[index](value, policy);
    }

    static void register_types(TypeCatalog& catalog) {
        catalog.register_type<decltype(Function)>();
        catalog.register_type<R>();
        (catalog.register_type<Args>(), ...);
    }

    template <std::size_t... I>
    static InvocationResult call([[maybe_unused]] std::span<const BoundaryValue> arguments,
                                 [[maybe_unused]] ConversionPolicy policy,
                                 [[maybe_unused]] std::pmr::memory_resource* resource, std::index_sequence<I...>) {
        // Convert every argument before executing any user function.
        [[maybe_unused]] auto converted = std::tuple{convert<Args>(arguments[I], policy)...};
        InvocationResult result;
        ([&] {
            const auto& item = std::get<I>(converted);
            if (!item && result) {
                result.error = InvocationError::argument_conversion;
                result.argument_index = I;
                result.conversion_error = item.error;
            }
        }(), ...);
        if (!result)
            return result;
        if constexpr (std::is_void_v<R>) {
            Function(*std::get<I>(converted).value...);
        } else {
            return return_value<R>(Function(*std::get<I>(converted).value...), resource);
        }
        return result;
    }

    static InvocationResult invoke(std::span<const BoundaryValue> arguments, ConversionPolicy policy,
                                   std::pmr::memory_resource* resource) {
        if (arguments.size() != sizeof...(Args))
            return {{}, InvocationError::wrong_arity, {}, ConversionError::none};
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
        try {
            return call(arguments, policy, resource, std::index_sequence_for<Args...>{});
        } catch (...) {
            return {{}, InvocationError::native_exception, {}, ConversionError::none};
        }
#else
        return call(arguments, policy, resource, std::index_sequence_for<Args...>{});
#endif
    }
};

template <auto Function, class Pointer = decltype(Function)> struct FunctionBinding;
template <auto Function, class R, class... Args>
struct FunctionBinding<Function, R (*)(Args...)> : Binding<Function, R, false, Args...> {};
template <auto Function, class R, class... Args>
struct FunctionBinding<Function, R (*)(Args...) noexcept> : Binding<Function, R, true, Args...> {};

} // namespace function_detail

/// Descriptor of an explicitly registered ordinary C++ free/static function.
/// The exact typed function is selected by the application at compile time.
/// Signature metadata has static storage and does not borrow the catalog.
class CFunction {
public:
    template <auto Function> [[nodiscard]] static CFunction bind(TypeCatalog& catalog) {
        static_assert(Function != nullptr, "A registered function must not be null");
        using B = function_detail::FunctionBinding<Function>;
        B::register_types(catalog);
        return CFunction{&B::signature, &B::invoke, &B::assess_argument};
    }
    [[nodiscard]] const CFunctionSignature& signature() const noexcept { return *signature_; }
    [[nodiscard]] ArgumentMatch assess_argument(std::size_t index, const BoundaryValue& value,
                                                ConversionPolicy policy = {}) const {
        return assess_(index, value, policy);
    }
    [[nodiscard]] InvocationResult invoke(std::span<const BoundaryValue> arguments, ConversionPolicy policy = {},
                                          std::pmr::memory_resource* resource = std::pmr::get_default_resource()) const {
        return invoke_(arguments, policy, resource);
    }
private:
    using Invoker = InvocationResult (*)(std::span<const BoundaryValue>, ConversionPolicy, std::pmr::memory_resource*);
    using Assessor = ArgumentMatch (*)(std::size_t, const BoundaryValue&, ConversionPolicy);
    CFunction(const CFunctionSignature* signature, Invoker invoke, Assessor assess) noexcept
        : signature_(signature), invoke_(invoke), assess_(assess) {}
    const CFunctionSignature* signature_;
    Invoker invoke_;
    Assessor assess_;
};

} // namespace ilcpl
