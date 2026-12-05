#pragma once

#include <ilcpl/conversions.hpp>
#include <ilcpl/type_catalog.hpp>

#include <array>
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

enum class InvocationError { none, wrong_arity, argument_conversion, native_exception };

/// A successful void invocation has no value; null is a distinct value.
struct InvocationResult {
    std::optional<BoundaryValue> value;
    InvocationError error = InvocationError::none;
    std::optional<std::size_t> argument_index;
    ConversionError conversion_error = ConversionError::none;
    [[nodiscard]] explicit operator bool() const noexcept { return error == InvocationError::none; }
};

namespace function_detail {

template <class T>
inline constexpr bool direct_type = (std::is_arithmetic_v<T> && std::is_same_v<T, std::remove_cv_t<T>>) ||
    std::is_same_v<T, std::string_view> || std::is_same_v<T, std::nullptr_t>;

template <class T> BoundaryValue to_boundary(T value, std::pmr::memory_resource* resource) {
    if constexpr (std::is_same_v<T, std::string_view>) {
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

template <auto Function, class R, bool Noexcept, class... Args> struct Binding {
    static_assert((direct_type<Args> && ...), "B6 supports direct by-value primitive parameters");
    static_assert(std::is_void_v<R> || direct_type<R>, "B6 supports void and direct primitive results");
    static inline constexpr std::array<CParameter, sizeof...(Args)> parameters{{{&native_type<Args>()}...}};
    static inline constexpr CFunctionSignature signature{&native_type<R>(), parameters, Noexcept};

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
            result.value.emplace(to_boundary<R>(Function(*std::get<I>(converted).value...), resource));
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
        return CFunction{&B::signature, &B::invoke};
    }
    [[nodiscard]] const CFunctionSignature& signature() const noexcept { return *signature_; }
    [[nodiscard]] InvocationResult invoke(std::span<const BoundaryValue> arguments, ConversionPolicy policy = {},
                                          std::pmr::memory_resource* resource = std::pmr::get_default_resource()) const {
        return invoke_(arguments, policy, resource);
    }
private:
    using Invoker = InvocationResult (*)(std::span<const BoundaryValue>, ConversionPolicy, std::pmr::memory_resource*);
    CFunction(const CFunctionSignature* signature, Invoker invoke) noexcept : signature_(signature), invoke_(invoke) {}
    const CFunctionSignature* signature_;
    Invoker invoke_;
};

} // namespace ilcpl
