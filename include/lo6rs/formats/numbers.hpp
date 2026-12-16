/** @file
 * @brief Text numbers and exact inference witnesses; compatibility integer helpers.
 */
#pragma once
#include <lo6rs/formats/byte_io.hpp>
#include <lo6rs/formats/integer_io.hpp>
#include <lo6rs/formats/text_scalar_read.hpp>
#include <lo6rs/memory.hpp>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <concepts>
#include <limits>

namespace lo6rs::serialization::detail {
// Only inference witnesses use exact binary-float expansions. Ordinary Text
// writes retain the existing shortest round-trip spelling.
inline int exact_numeric_evidence_slot() {
    static const int slot = std::ios_base::xalloc();
    return slot;
}
template <std::floating_point T>
CResult<std::monostate> exact_float_write_impl(std::ostream& s, T value,
                                               CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"exact numeric evidence"});
    if (!std::isfinite(value) || std::numeric_limits<T>::radix != 2)
        LO6RS_FAIL(context, CError(ErrorCode::INVALID_EXACT_NUMERIC_EVIDENCE,
                                   "no exact binary floating evidence"));
    int exponent = 0;
    (void)std::frexp(value, &exponent);
    // A binary floating value is an integer times a power of two. This
    // many fractional decimal places suffice to express it exactly, even
    // for subnormals; no floating comparison of decimal spellings is needed.
    const int precision = value == T{} ? 0 : std::max(0, std::numeric_limits<T>::digits - exponent);
    memory::Vector<char> buffer(static_cast<std::size_t>(precision) +
                                std::numeric_limits<T>::max_exponent10 + 8);
    auto r = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value,
                           std::chars_format::fixed, precision);
    if (r.ec != std::errc{})
        LO6RS_FAIL(context,
                   CError(ErrorCode::TEXT_NUMBER_OUTPUT_FAILED, "exact numeric conversion failed"));
    if (precision) {
        while (r.ptr[-1] == '0')
            --r.ptr;
        if (r.ptr[-1] == '.')
            --r.ptr;
    }
    return write_bytes_impl(s, {buffer.data(), static_cast<std::size_t>(r.ptr - buffer.data())},
                            context);
}
template <class T>
CResult<std::monostate> number_write_impl(std::ostream& s, T value,
                                          CCallStackDebugContext& context) {
    if constexpr (std::floating_point<T>) {
        if (s.iword(exact_numeric_evidence_slot()))
            return exact_float_write_impl(s, value, context);
    }
    return write_text_number_impl(s, value, context);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <std::floating_point T> void exact_float_write(std::ostream& s, T value) {
    CCallStackDebugContext context;
    legacy_result_value(exact_float_write_impl(s, value, context));
}
/// @exceptionsonly
template <class T> void number_write(std::ostream& s, T value) {
    CCallStackDebugContext context;
    legacy_result_value(number_write_impl(s, value, context));
}
/// @exceptionsonly
template <class T> T number_read(std::istream& s) {
    return legacy_result_value(tryReadTextNumber<T>(s));
}
#endif
} // namespace lo6rs::serialization::detail

namespace lo6rs::serialization {
/// Emit exact finite binary floating-point evidence, not the shortest Text spelling.
/// Uses the application allocator; stream failures preserve the written prefix.
template <std::floating_point T>
[[nodiscard]] CResult<std::monostate> tryWriteExactFloat(std::ostream& s, T value) {
    CCallStackDebugContext context;
    return detail::exact_float_write_impl(s, value, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
template <std::floating_point T> void writeExactFloat(std::ostream& s, T value) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    (void)::lo6rs::detail::take_fresh_success(detail::exact_float_write_impl(s, value, context));
}
#endif
} // namespace lo6rs::serialization
