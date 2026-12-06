#pragma once

#include <ilcpl/boundary_value.hpp>

#include <bit>
#include <charconv>
#include <climits>
#include <cmath>
#include <limits>
#include <locale>
#include <span>
#include <sstream>
#include <string_view>
#include <type_traits>

namespace ilcpl {

/// Lower ranks are better. Overload resolution adds per-argument tie-breakers.
enum class ConversionRank {
    PREFERRED,
    PROMOTION,
    LOSSLESS,
    ROUNDED,
    LOSSY,
    PARSED,
    CUSTOM,
    INCOMPATIBLE
};
enum class ConversionError {
    NONE,
    INCOMPATIBLE,
    OUT_OF_RANGE,
    FRACTIONAL,
    NONFINITE,
    PRECISION_LOSS,
    INVALID_TEXT,
    INVALID_ENUM,
    INVALID_POLICY
};

struct CConversionPolicy {
    long double m_integerTolerance = 1.0L / 256;
    bool m_bAllowLossy = true;
    bool m_bAllowNonfinite = false;
};

template <class T> struct CConversionResult {
    std::optional<T> m_value;
    ConversionRank m_rank = ConversionRank::INCOMPATIBLE;
    ConversionError m_error = ConversionError::NONE;
    [[nodiscard]] explicit operator bool() const noexcept {
        return m_value.has_value();
    }
};

namespace conversion_detail {

// Numeric preferences encode a width as unsigned, whereas sizeof yields
// size_t. Prove representability before converting to the transport type.
template <class T> constexpr unsigned native_width_bits() noexcept {
    static_assert(sizeof(T) <= std::numeric_limits<unsigned>::max() / CHAR_BIT);
    return static_cast<unsigned>(sizeof(T) * CHAR_BIT);
}

template <class T> CConversionResult<T> failure(ConversionError error) {
    return {{}, ConversionRank::INCOMPATIBLE, error};
}
template <class T> CConversionResult<T> success(T value, ConversionRank rank) {
    return {value, rank, ConversionError::NONE};
}

inline bool valid_policy(CConversionPolicy policy) noexcept {
    return policy.m_integerTolerance >= 0 && policy.m_integerTolerance < 0.5L;
}

template <class T> ConversionRank preference_rank(const CNumericPreference& preference) noexcept {
    if (preference.m_nativeType)
        return *preference.m_nativeType == type_id<T>() ? ConversionRank::PREFERRED
                                                        : ConversionRank::LOSSLESS;
    const auto category = preference.m_category;
    const bool matches_bool =
        category == NumericCategory::UNSPECIFIED ||
        (std::is_floating_point_v<T> && category == NumericCategory::FLOATING_POINT) ||
        (std::is_integral_v<T> &&
         (category == NumericCategory::INTEGER ||
          (std::is_signed_v<T> && category == NumericCategory::SIGNED_INTEGER) ||
          (!std::is_signed_v<T> && category == NumericCategory::UNSIGNED_INTEGER)));
    if (!matches_bool)
        return ConversionRank::LOSSLESS;
    if (preference.m_widthBits && *preference.m_widthBits != native_width_bits<T>())
        return *preference.m_widthBits < native_width_bits<T>() ? ConversionRank::PROMOTION
                                                                : ConversionRank::LOSSLESS;
    return ConversionRank::PREFERRED;
}

template <class T, class S> bool integral_fits(S value) noexcept {
    static_assert(std::numeric_limits<T>::digits <= 64 && std::numeric_limits<S>::digits <= 64);
    if constexpr (std::is_signed_v<S>) {
        if (value < 0) {
            if constexpr (!std::is_signed_v<T>)
                return false;
            else
                return static_cast<std::int64_t>(value) >=
                       static_cast<std::int64_t>(std::numeric_limits<T>::lowest());
        }
    }
    return static_cast<std::uint64_t>(value) <=
           static_cast<std::uint64_t>(std::numeric_limits<T>::max());
}

template <class T, class S> bool exact_integer_float(S value) noexcept {
    static_assert(std::numeric_limits<T>::radix == 2, "ILCPL requires binary floating point");
    auto magnitude = static_cast<std::uint64_t>(value);
    if constexpr (std::is_signed_v<S>) {
        if (value < 0)
            magnitude = std::uint64_t{0} - magnitude;
    }
    if (!magnitude)
        return true;
    return static_cast<int>(std::bit_width(magnitude)) - std::countr_zero(magnitude) <=
           std::numeric_limits<T>::digits;
}

template <class T, class S>
CConversionResult<T> numeric(S source, const CNumericPreference& preference,
                             CConversionPolicy policy) {
    auto rank = preference_rank<T>(preference);
    if constexpr (std::is_integral_v<T>) {
        if constexpr (std::is_integral_v<S>) {
            if (!integral_fits<T>(source))
                return failure<T>(ConversionError::OUT_OF_RANGE);
            return success(static_cast<T>(source), rank);
        } else {
            if (!std::isfinite(source))
                return failure<T>(ConversionError::NONFINITE);
            const long double rounded = std::round(source);
            const long double distance = std::fabs(source - rounded);
            if (distance > policy.m_integerTolerance)
                return failure<T>(ConversionError::FRACTIONAL);
            // Use an exclusive power-of-two upper bound: max() converted to a
            // floating type can round upward (notably uint64_t on MSVC).
            const auto upper = std::ldexp(1.0L, std::numeric_limits<T>::digits);
            const auto lower = std::is_signed_v<T> ? -upper : 0.0L;
            if (rounded < lower || rounded >= upper)
                return failure<T>(ConversionError::OUT_OF_RANGE);
            if (distance != 0) {
                if (!policy.m_bAllowLossy)
                    return failure<T>(ConversionError::PRECISION_LOSS);
                rank = ConversionRank::ROUNDED;
            }
            return success(static_cast<T>(rounded), rank);
        }
    } else {
        const auto wide = static_cast<long double>(source);
        if (!std::isfinite(wide)) {
            if (!policy.m_bAllowNonfinite ||
                (std::isinf(wide) && !std::numeric_limits<T>::has_infinity) ||
                (std::isnan(wide) && !std::numeric_limits<T>::has_quiet_NaN))
                return failure<T>(ConversionError::NONFINITE);
            return success(static_cast<T>(source), rank);
        }
        if (std::fabs(wide) > static_cast<long double>(std::numeric_limits<T>::max()))
            return failure<T>(ConversionError::OUT_OF_RANGE);
        const T result = static_cast<T>(source);
        if (source != 0 && result == 0)
            return failure<T>(ConversionError::OUT_OF_RANGE);
        bool exact_bool;
        if constexpr (std::is_integral_v<S>)
            exact_bool = exact_integer_float<T>(source);
        else
            exact_bool = static_cast<long double>(result) == wide;
        if (!exact_bool) {
            if (!policy.m_bAllowLossy)
                return failure<T>(ConversionError::PRECISION_LOSS);
            rank = ConversionRank::LOSSY;
        }
        return success(result, rank);
    }
}

inline std::string_view trim(std::string_view text) noexcept {
    constexpr std::string_view SPACES = " \t\r\n\f\v";
    const auto first = text.find_first_not_of(SPACES);
    if (first == std::string_view::npos)
        return {};
    return text.substr(first, text.find_last_not_of(SPACES) - first + 1);
}

inline bool digit(char c) noexcept {
    return c >= '0' && c <= '9';
}

// Only decimal syntax, checked independently of the library's parser.
inline bool decimal_grammar(std::string_view text, bool integer_only_bool) noexcept {
    std::size_t i = 0;
    if (i < text.size() && (text[i] == '+' || text[i] == '-'))
        ++i;
    const auto start = i;
    while (i < text.size() && digit(text[i]))
        ++i;
    bool has_digit_bool = i != start;
    if (i < text.size() && text[i] == '.') {
        ++i;
        const auto fraction = i;
        while (i < text.size() && digit(text[i]))
            ++i;
        if (integer_only_bool && i != fraction)
            return false;
        has_digit_bool = has_digit_bool || i != fraction;
    }
    if (!has_digit_bool)
        return false;
    if (i < text.size() && (text[i] == 'e' || text[i] == 'E')) {
        if (integer_only_bool)
            return false;
        ++i;
        if (i < text.size() && (text[i] == '+' || text[i] == '-'))
            ++i;
        const auto exponent = i;
        while (i < text.size() && digit(text[i]))
            ++i;
        if (i == exponent)
            return false;
    }
    return i == text.size();
}

template <class T> CConversionResult<T> parse(std::string_view text, CConversionPolicy policy) {
    text = trim(text);
    if (!decimal_grammar(text, std::is_integral_v<T>))
        return failure<T>(ConversionError::INVALID_TEXT);
    CConversionResult<T> result;
    if constexpr (std::is_integral_v<T>) {
        if (text.back() == '.')
            text.remove_suffix(1);
        const bool negative_bool = text.front() == '-';
        if (text.front() == '+' || negative_bool)
            text.remove_prefix(1);
        std::uint64_t magnitude = 0;
        const auto parsed = std::from_chars(text.data(), text.data() + text.size(), magnitude);
        if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size())
            return failure<T>(ConversionError::OUT_OF_RANGE);
        if (negative_bool && magnitude != 0) {
            constexpr auto LIMIT = std::uint64_t{1} << 63;
            if (magnitude > LIMIT)
                return failure<T>(ConversionError::OUT_OF_RANGE);
            const auto signed_value = magnitude == LIMIT ? std::numeric_limits<std::int64_t>::min()
                                                         : -static_cast<std::int64_t>(magnitude);
            result = numeric<T>(signed_value, {}, policy);
        } else {
            result = numeric<T>(magnitude, {}, policy);
        }
    } else {
        // Classic locale avoids process-locale dependence and works on C++20
        // libraries that do not yet implement floating-point from_chars.
        std::istringstream stream{std::string(text)};
        stream.imbue(std::locale::classic());
        long double value = 0;
        stream >> value;
        if (!stream || !stream.eof())
            return failure<T>(ConversionError::OUT_OF_RANGE);
        if (value == 0) {
            const auto mantissa = text.substr(0, text.find_first_of("eE"));
            if (mantissa.find_first_of("123456789") != std::string_view::npos)
                return failure<T>(ConversionError::OUT_OF_RANGE);
        }
        result = numeric<T>(value, {}, policy);
    }
    if (result)
        result.m_rank = ConversionRank::PARSED;
    return result;
}

} // namespace conversion_detail

/// Specialize for native enums that participate in direct invocation. Member
/// metadata and its names must have static storage duration.
template <class E> struct CEnumTraits {};
template <class E>
concept RegisteredEnum = std::is_enum_v<E> && std::is_same_v<E, std::remove_cv_t<E>> &&
                         requires { CEnumTraits<E>::MEMBERS; };
template <class E> class CEnumDescriptor;

/// Convert a direct boundary value into a native primitive or registered enum. String views
/// borrow storage from the input, which must remain alive and unchanged.
/// Boolean conversion follows a two-member symbolic domain; no truthiness.
template <class T>
[[nodiscard]] CConversionResult<T> convert(const BoundaryValue& value,
                                           CConversionPolicy policy = {}) {
    static_assert((std::is_arithmetic_v<T> && std::is_same_v<T, std::remove_cv_t<T>>) ||
                  std::is_same_v<T, std::string_view> || std::is_same_v<T, std::nullptr_t> ||
                  std::is_same_v<T, CObjectHandle> || std::is_same_v<T, CCallableHandle> ||
                  RegisteredEnum<T>);
    using namespace conversion_detail;
    if (!valid_policy(policy))
        return failure<T>(ConversionError::INVALID_POLICY);
    if constexpr (RegisteredEnum<T>) {
        return CEnumDescriptor<T>(CEnumTraits<T>::MEMBERS).convert(value, policy);
    } else if constexpr (std::is_same_v<T, CObjectHandle> || std::is_same_v<T, CCallableHandle>) {
        if (const auto* handle_ptr = std::get_if<T>(&value); handle_ptr && *handle_ptr)
            return success(*handle_ptr, ConversionRank::PREFERRED);
    } else if constexpr (std::is_same_v<T, std::string_view>) {
        if (const auto* text_ptr = std::get_if<std::pmr::string>(&value))
            return success(std::string_view(*text_ptr), ConversionRank::PREFERRED);
    } else if constexpr (std::is_same_v<T, std::nullptr_t>) {
        if (std::holds_alternative<CNull>(value))
            return success(nullptr, ConversionRank::PREFERRED);
    } else if constexpr (std::is_same_v<T, bool>) {
        if (const auto* boolean_ptr = std::get_if<bool>(&value))
            return success(*boolean_ptr, ConversionRank::PREFERRED);
        if (const auto* text_ptr = std::get_if<std::pmr::string>(&value)) {
            if (*text_ptr == "true" || *text_ptr == "TRUE" || *text_ptr == "True")
                return success(true, ConversionRank::PARSED);
            if (*text_ptr == "false" || *text_ptr == "FALSE" || *text_ptr == "False")
                return success(false, ConversionRank::PARSED);
            return failure<T>(ConversionError::INVALID_ENUM);
        }
        if (const auto* number_ptr = std::get_if<CNumber>(&value)) {
            policy.m_integerTolerance = 0;
            auto integer = std::visit(
                [&](auto v) { return numeric<unsigned>(v, number_ptr->m_preference, policy); },
                number_ptr->m_storage);
            if (integer && *integer.m_value <= 1)
                return success(*integer.m_value != 0, ConversionRank::LOSSLESS);
            return failure<T>(ConversionError::INVALID_ENUM);
        }
    } else {
        if (const auto* number_ptr = std::get_if<CNumber>(&value))
            return std::visit(
                [&](auto v) { return numeric<T>(v, number_ptr->m_preference, policy); },
                number_ptr->m_storage);
        if (const auto* text_ptr = std::get_if<std::pmr::string>(&value))
            return parse<T>(*text_ptr, policy);
    }
    return failure<T>(ConversionError::INCOMPATIBLE);
}

/// Non-owning enum metadata. The entries and their names must outlive the
/// descriptor. Only actual native enumerator values are represented.
template <class E> struct CEnumMember {
    E m_value;
    std::string_view m_symbol;
    std::string_view m_displayName;
};

template <class E> class CEnumDescriptor {
    static_assert(std::is_enum_v<E>);
    using Integer = std::underlying_type_t<E>;
    std::span<const CEnumMember<E>> m_members;

public:
    explicit CEnumDescriptor(std::span<const CEnumMember<E>> members) noexcept
        : m_members(members) {}
    [[nodiscard]] bool valid() const noexcept {
        for (std::size_t i = 0; i < m_members.size(); ++i) {
            const auto& a = m_members[i];
            if (a.m_symbol.empty() && a.m_displayName.empty())
                return false;
            for (std::size_t j = 0; j < i; ++j) {
                const auto& b = m_members[j];
                if (a.m_value == b.m_value)
                    continue;
                for (auto x : {a.m_symbol, a.m_displayName})
                    for (auto y : {b.m_symbol, b.m_displayName})
                        if (!x.empty() && x == y)
                            return false;
            }
        }
        return true;
    }
    [[nodiscard]] std::optional<std::string_view> name(E value) const noexcept {
        if (valid())
            for (const auto& member : m_members)
                if (member.m_value == value)
                    return member.m_displayName.empty() ? member.m_symbol : member.m_displayName;
        return {};
    }
    [[nodiscard]] CConversionResult<E> convert(const BoundaryValue& value,
                                               CConversionPolicy policy = {}) const {
        using namespace conversion_detail;
        if (!valid_policy(policy))
            return failure<E>(ConversionError::INVALID_POLICY);
        if (!valid())
            return failure<E>(ConversionError::INVALID_ENUM);
        if (const auto* s_ptr = std::get_if<std::pmr::string>(&value)) {
            for (const auto& member : m_members)
                if (!s_ptr->empty() &&
                    (*s_ptr == member.m_symbol || *s_ptr == member.m_displayName))
                    return success(member.m_value, ConversionRank::PARSED);
            return failure<E>(ConversionError::INVALID_ENUM);
        }
        policy.m_integerTolerance = 0;
        CConversionResult<Integer> integer;
        auto rank = ConversionRank::LOSSLESS;
        if (const auto* e_ptr = std::get_if<CEnumerationValue>(&value)) {
            if (e_ptr->m_type != type_id<E>())
                return failure<E>(ConversionError::INCOMPATIBLE);
            integer =
                std::visit([&](auto v) { return numeric<Integer>(v, {}, policy); }, e_ptr->m_value);
            rank = ConversionRank::PREFERRED;
        } else if (std::holds_alternative<CNumber>(value)) {
            integer = ilcpl::convert<Integer>(value, policy);
        } else {
            return failure<E>(ConversionError::INCOMPATIBLE);
        }
        if (integer)
            for (const auto& member : m_members)
                if (static_cast<Integer>(member.m_value) == *integer.m_value)
                    return success(member.m_value, rank);
        return failure<E>(ConversionError::INVALID_ENUM);
    }
};

} // namespace ilcpl
