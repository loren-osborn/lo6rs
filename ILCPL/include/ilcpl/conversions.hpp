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
    preferred,
    promotion,
    lossless,
    rounded,
    lossy,
    parsed,
    custom,
    incompatible
};
enum class ConversionError {
    none,
    incompatible,
    out_of_range,
    fractional,
    nonfinite,
    precision_loss,
    invalid_text,
    invalid_enum,
    invalid_policy
};

struct ConversionPolicy {
    long double integer_tolerance = 1.0L / 256;
    bool allow_lossy = true;
    bool allow_nonfinite = false;
};

template <class T> struct ConversionResult {
    std::optional<T> value;
    ConversionRank rank = ConversionRank::incompatible;
    ConversionError error = ConversionError::none;
    [[nodiscard]] explicit operator bool() const noexcept {
        return value.has_value();
    }
};

namespace conversion_detail {

template <class T> ConversionResult<T> failure(ConversionError error) {
    return {{}, ConversionRank::incompatible, error};
}
template <class T> ConversionResult<T> success(T value, ConversionRank rank) {
    return {value, rank, ConversionError::none};
}

inline bool valid_policy(ConversionPolicy policy) noexcept {
    return policy.integer_tolerance >= 0 && policy.integer_tolerance < 0.5L;
}

template <class T> ConversionRank preference_rank(const NumericPreference& preference) noexcept {
    if (preference.native_type)
        return *preference.native_type == type_id<T>() ? ConversionRank::preferred
                                                       : ConversionRank::lossless;
    const auto category = preference.category;
    const bool matches =
        category == NumericCategory::unspecified ||
        (std::is_floating_point_v<T> && category == NumericCategory::floating_point) ||
        (std::is_integral_v<T> &&
         (category == NumericCategory::integer ||
          (std::is_signed_v<T> && category == NumericCategory::signed_integer) ||
          (!std::is_signed_v<T> && category == NumericCategory::unsigned_integer)));
    if (!matches)
        return ConversionRank::lossless;
    if (preference.width_bits && *preference.width_bits != sizeof(T) * CHAR_BIT)
        return *preference.width_bits < sizeof(T) * CHAR_BIT ? ConversionRank::promotion
                                                             : ConversionRank::lossless;
    return ConversionRank::preferred;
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
ConversionResult<T> numeric(S source, const NumericPreference& preference,
                            ConversionPolicy policy) {
    auto rank = preference_rank<T>(preference);
    if constexpr (std::is_integral_v<T>) {
        if constexpr (std::is_integral_v<S>) {
            if (!integral_fits<T>(source))
                return failure<T>(ConversionError::out_of_range);
            return success(static_cast<T>(source), rank);
        } else {
            if (!std::isfinite(source))
                return failure<T>(ConversionError::nonfinite);
            const long double rounded = std::round(source);
            const long double distance = std::fabs(source - rounded);
            if (distance > policy.integer_tolerance)
                return failure<T>(ConversionError::fractional);
            // Use an exclusive power-of-two upper bound: max() converted to a
            // floating type can round upward (notably uint64_t on MSVC).
            const auto upper = std::ldexp(1.0L, std::numeric_limits<T>::digits);
            const auto lower = std::is_signed_v<T> ? -upper : 0.0L;
            if (rounded < lower || rounded >= upper)
                return failure<T>(ConversionError::out_of_range);
            if (distance != 0) {
                if (!policy.allow_lossy)
                    return failure<T>(ConversionError::precision_loss);
                rank = ConversionRank::rounded;
            }
            return success(static_cast<T>(rounded), rank);
        }
    } else {
        const auto wide = static_cast<long double>(source);
        if (!std::isfinite(wide)) {
            if (!policy.allow_nonfinite ||
                (std::isinf(wide) && !std::numeric_limits<T>::has_infinity) ||
                (std::isnan(wide) && !std::numeric_limits<T>::has_quiet_NaN))
                return failure<T>(ConversionError::nonfinite);
            return success(static_cast<T>(source), rank);
        }
        if (std::fabs(wide) > static_cast<long double>(std::numeric_limits<T>::max()))
            return failure<T>(ConversionError::out_of_range);
        const T result = static_cast<T>(source);
        if (source != 0 && result == 0)
            return failure<T>(ConversionError::out_of_range);
        bool exact;
        if constexpr (std::is_integral_v<S>)
            exact = exact_integer_float<T>(source);
        else
            exact = static_cast<long double>(result) == wide;
        if (!exact) {
            if (!policy.allow_lossy)
                return failure<T>(ConversionError::precision_loss);
            rank = ConversionRank::lossy;
        }
        return success(result, rank);
    }
}

inline std::string_view trim(std::string_view text) noexcept {
    constexpr std::string_view spaces = " \t\r\n\f\v";
    const auto first = text.find_first_not_of(spaces);
    if (first == std::string_view::npos)
        return {};
    return text.substr(first, text.find_last_not_of(spaces) - first + 1);
}

inline bool digit(char c) noexcept {
    return c >= '0' && c <= '9';
}

// Only decimal syntax, checked independently of the library's parser.
inline bool decimal_grammar(std::string_view text, bool integer_only) noexcept {
    std::size_t i = 0;
    if (i < text.size() && (text[i] == '+' || text[i] == '-'))
        ++i;
    const auto start = i;
    while (i < text.size() && digit(text[i]))
        ++i;
    bool has_digit = i != start;
    if (i < text.size() && text[i] == '.') {
        ++i;
        const auto fraction = i;
        while (i < text.size() && digit(text[i]))
            ++i;
        if (integer_only && i != fraction)
            return false;
        has_digit = has_digit || i != fraction;
    }
    if (!has_digit)
        return false;
    if (i < text.size() && (text[i] == 'e' || text[i] == 'E')) {
        if (integer_only)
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

template <class T> ConversionResult<T> parse(std::string_view text, ConversionPolicy policy) {
    text = trim(text);
    if (!decimal_grammar(text, std::is_integral_v<T>))
        return failure<T>(ConversionError::invalid_text);
    ConversionResult<T> result;
    if constexpr (std::is_integral_v<T>) {
        if (text.back() == '.')
            text.remove_suffix(1);
        const bool negative = text.front() == '-';
        if (text.front() == '+' || negative)
            text.remove_prefix(1);
        std::uint64_t magnitude = 0;
        const auto parsed = std::from_chars(text.data(), text.data() + text.size(), magnitude);
        if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size())
            return failure<T>(ConversionError::out_of_range);
        if (negative && magnitude != 0) {
            constexpr auto limit = std::uint64_t{1} << 63;
            if (magnitude > limit)
                return failure<T>(ConversionError::out_of_range);
            const auto signed_value = magnitude == limit ? std::numeric_limits<std::int64_t>::min()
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
            return failure<T>(ConversionError::out_of_range);
        if (value == 0) {
            const auto mantissa = text.substr(0, text.find_first_of("eE"));
            if (mantissa.find_first_of("123456789") != std::string_view::npos)
                return failure<T>(ConversionError::out_of_range);
        }
        result = numeric<T>(value, {}, policy);
    }
    if (result)
        result.rank = ConversionRank::parsed;
    return result;
}

} // namespace conversion_detail

/// Specialize for native enums that participate in direct invocation. Member
/// metadata and its names must have static storage duration.
template <class E> struct EnumTraits {};
template <class E>
concept RegisteredEnum = std::is_enum_v<E> && std::is_same_v<E, std::remove_cv_t<E>> &&
                         requires { EnumTraits<E>::members; };
template <class E> class EnumDescriptor;

/// Convert a direct boundary value into a native primitive or registered enum. String views
/// borrow storage from the input, which must remain alive and unchanged.
/// Boolean conversion follows a two-member symbolic domain; no truthiness.
template <class T>
[[nodiscard]] ConversionResult<T> convert(const BoundaryValue& value,
                                          ConversionPolicy policy = {}) {
    static_assert((std::is_arithmetic_v<T> && std::is_same_v<T, std::remove_cv_t<T>>) ||
                  std::is_same_v<T, std::string_view> || std::is_same_v<T, std::nullptr_t> ||
                  std::is_same_v<T, ObjectHandle> || std::is_same_v<T, CallableHandle> ||
                  RegisteredEnum<T>);
    using namespace conversion_detail;
    if (!valid_policy(policy))
        return failure<T>(ConversionError::invalid_policy);
    if constexpr (RegisteredEnum<T>) {
        return EnumDescriptor<T>(EnumTraits<T>::members).convert(value, policy);
    } else if constexpr (std::is_same_v<T, ObjectHandle> || std::is_same_v<T, CallableHandle>) {
        if (const auto* handle = std::get_if<T>(&value); handle && *handle)
            return success(*handle, ConversionRank::preferred);
    } else if constexpr (std::is_same_v<T, std::string_view>) {
        if (const auto* s = std::get_if<std::pmr::string>(&value))
            return success(std::string_view(*s), ConversionRank::preferred);
    } else if constexpr (std::is_same_v<T, std::nullptr_t>) {
        if (std::holds_alternative<Null>(value))
            return success(nullptr, ConversionRank::preferred);
    } else if constexpr (std::is_same_v<T, bool>) {
        if (const auto* b = std::get_if<bool>(&value))
            return success(*b, ConversionRank::preferred);
        if (const auto* s = std::get_if<std::pmr::string>(&value)) {
            if (*s == "true" || *s == "TRUE" || *s == "True")
                return success(true, ConversionRank::parsed);
            if (*s == "false" || *s == "FALSE" || *s == "False")
                return success(false, ConversionRank::parsed);
            return failure<T>(ConversionError::invalid_enum);
        }
        if (const auto* n = std::get_if<Number>(&value)) {
            policy.integer_tolerance = 0;
            auto integer = std::visit(
                [&](auto v) { return numeric<unsigned>(v, n->preference, policy); }, n->storage);
            if (integer && *integer.value <= 1)
                return success(*integer.value != 0, ConversionRank::lossless);
            return failure<T>(ConversionError::invalid_enum);
        }
    } else {
        if (const auto* n = std::get_if<Number>(&value))
            return std::visit([&](auto v) { return numeric<T>(v, n->preference, policy); },
                              n->storage);
        if (const auto* s = std::get_if<std::pmr::string>(&value))
            return parse<T>(*s, policy);
    }
    return failure<T>(ConversionError::incompatible);
}

/// Non-owning enum metadata. The entries and their names must outlive the
/// descriptor. Only actual native enumerator values are represented.
template <class E> struct EnumMember {
    E value;
    std::string_view symbol;
    std::string_view display_name;
};

template <class E> class EnumDescriptor {
    static_assert(std::is_enum_v<E>);
    using Integer = std::underlying_type_t<E>;
    std::span<const EnumMember<E>> members_;

public:
    explicit EnumDescriptor(std::span<const EnumMember<E>> members) noexcept : members_(members) {}
    [[nodiscard]] bool valid() const noexcept {
        for (std::size_t i = 0; i < members_.size(); ++i) {
            const auto& a = members_[i];
            if (a.symbol.empty() && a.display_name.empty())
                return false;
            for (std::size_t j = 0; j < i; ++j) {
                const auto& b = members_[j];
                if (a.value == b.value)
                    continue;
                for (auto x : {a.symbol, a.display_name})
                    for (auto y : {b.symbol, b.display_name})
                        if (!x.empty() && x == y)
                            return false;
            }
        }
        return true;
    }
    [[nodiscard]] std::optional<std::string_view> name(E value) const noexcept {
        if (valid())
            for (const auto& member : members_)
                if (member.value == value)
                    return member.display_name.empty() ? member.symbol : member.display_name;
        return {};
    }
    [[nodiscard]] ConversionResult<E> convert(const BoundaryValue& value,
                                              ConversionPolicy policy = {}) const {
        using namespace conversion_detail;
        if (!valid_policy(policy))
            return failure<E>(ConversionError::invalid_policy);
        if (!valid())
            return failure<E>(ConversionError::invalid_enum);
        if (const auto* s = std::get_if<std::pmr::string>(&value)) {
            for (const auto& member : members_)
                if (!s->empty() && (*s == member.symbol || *s == member.display_name))
                    return success(member.value, ConversionRank::parsed);
            return failure<E>(ConversionError::invalid_enum);
        }
        policy.integer_tolerance = 0;
        ConversionResult<Integer> integer;
        auto rank = ConversionRank::lossless;
        if (const auto* e = std::get_if<EnumerationValue>(&value)) {
            if (e->type != type_id<E>())
                return failure<E>(ConversionError::incompatible);
            integer = std::visit([&](auto v) { return numeric<Integer>(v, {}, policy); }, e->value);
            rank = ConversionRank::preferred;
        } else if (std::holds_alternative<Number>(value)) {
            integer = ilcpl::convert<Integer>(value, policy);
        } else {
            return failure<E>(ConversionError::incompatible);
        }
        if (integer)
            for (const auto& member : members_)
                if (static_cast<Integer>(member.value) == *integer.value)
                    return success(member.value, rank);
        return failure<E>(ConversionError::invalid_enum);
    }
};

} // namespace ilcpl
