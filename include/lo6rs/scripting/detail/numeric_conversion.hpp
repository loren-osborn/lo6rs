/** @file
 * @brief Shared checked conversion between native numbers and the script number algebra.
 */
#pragma once
#include <lo6rs/scripting/value.hpp>
#include <lo6rs/reflection/type.hpp>
#include <ilcpl/native_function.hpp>
#include <ilcpl/type_catalog.hpp>
#include <cmath>
#include <concepts>
#include <limits>
#include <optional>
#include <tuple>

namespace lo6rs::scripting::detail {
// The shared numeric algebra uses double; integral values must round-trip exactly.
inline constexpr double MAX_EXACT_INTEGER = 9007199254740991.0;
template <class T> std::optional<memory::any> number_in(const CType& type, const CValue& value) {
    if (type.nativeType() != ilcpl::type_id<std::remove_cvref_t<T>>())
        return std::nullopt;
    auto ptr = std::get_if<double>(&value);
    if (!ptr || !std::isfinite(*ptr))
        throw std::invalid_argument("expected finite JavaScript number");
    if constexpr (std::integral<T>) {
        if (std::trunc(*ptr) != *ptr || std::abs(*ptr) > MAX_EXACT_INTEGER ||
            static_cast<long double>(*ptr) <
                static_cast<long double>(std::numeric_limits<T>::lowest()) ||
            static_cast<long double>(*ptr) >
                static_cast<long double>(std::numeric_limits<T>::max()))
            throw std::out_of_range("integer not representable");
    } else if (std::abs(*ptr) > std::numeric_limits<T>::max())
        throw std::out_of_range("floating value not representable");
    T result = static_cast<T>(*ptr);
    type.validate(&result);
    return memory::any(result);
}
// Call arguments/results may use ILCPL's numeric coercions. Properties keep
// the exact conversion above: a semantic edit must not silently round or parse.
// Shared transport for conversion and overload assessment. A double does
// not imply an explicit floating-point preference in the current script algebra.
inline std::optional<ilcpl::BoundaryValue> numeric_boundary(const CValue& value) {
    if (const auto* number_ptr = std::get_if<double>(&value))
        return ilcpl::CNumber{static_cast<long double>(*number_ptr), {}};
    if (const auto* text_ptr = std::get_if<std::string>(&value))
        return std::pmr::string(*text_ptr, memory::resource());
    return {};
}

template <class T>
std::optional<ilcpl::CArgumentScore> assess_call_number(const ilcpl::CNativeType* descriptor_ptr,
                                                        const CValue& value,
                                                        ilcpl::CConversionPolicy policy) {
    if (!descriptor_ptr || descriptor_ptr->id() != ilcpl::type_id<T>())
        return {};
    if constexpr (std::integral<T>)
        if (const auto* number_ptr = std::get_if<double>(&value);
            number_ptr && std::abs(*number_ptr) > MAX_EXACT_INTEGER)
            return ilcpl::CArgumentScore{};
    const auto boundary = numeric_boundary(value);
    if (!boundary)
        return ilcpl::CArgumentScore{};
    const auto match = ilcpl::assess_direct_argument<T>(*boundary, policy);
    return match ? match.m_score : ilcpl::CArgumentScore{};
}
template <class T>
std::optional<memory::any> call_number_in(const ilcpl::CNativeType* descriptor_ptr,
                                          const CValue& value, ilcpl::CConversionPolicy policy) {
    if (!descriptor_ptr || descriptor_ptr->id() != ilcpl::type_id<T>())
        return std::nullopt;
    if constexpr (std::integral<T>)
        if (const auto* number_ptr = std::get_if<double>(&value);
            number_ptr && std::abs(*number_ptr) > MAX_EXACT_INTEGER)
            throw std::out_of_range("script integer exceeds exact transport range");
    const auto boundary = numeric_boundary(value);
    if (!boundary)
        throw std::invalid_argument("expected a number or numeric string");
    const auto converted = ilcpl::convert<T>(*boundary, policy);
    if (!converted)
        throw std::invalid_argument("native numeric call conversion failed");
    return memory::any(*converted.m_value);
}
template <class T> CValue number_out(const memory::any& a) {
    auto v = memory::any_cast<T>(a);
    auto d = static_cast<double>(v);
    if (!std::isfinite(d) || (std::integral<T> && std::abs(d) > MAX_EXACT_INTEGER))
        throw std::out_of_range("value not representable as a JavaScript number");
    return CValue(d);
}
template <class T> std::optional<CValue> number_out(const CType& type, const memory::any& a) {
    if (type.nativeType() != ilcpl::type_id<std::remove_cvref_t<T>>())
        return {};
    return number_out<T>(a);
}

// Fundamental types, not aliases such as int32_t: preserve native type identity
// across platforms. Both conversion directions use exactly the same inventory.
using ScriptNumbers =
    std::tuple<signed char, unsigned char, char, short, unsigned short, int, unsigned int, long,
               unsigned long, long long, unsigned long long, float, double>;

template <class Result, class Convert, class... T>
std::optional<Result> convert_number(Convert&& convert, std::tuple<T...>*) {
    std::optional<Result> result;
    ((result ? void() : void(result = convert.template operator()<T>())), ...);
    return result;
}
} // namespace lo6rs::scripting::detail
