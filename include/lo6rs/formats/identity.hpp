/** @file
 * @brief Canonical decimal spelling of a 32-bit graph identity.
 */
#pragma once
#include <lo6rs/failure_reporting.hpp>
#include <charconv>
#include <cstdint>
#include <string_view>

namespace lo6rs::serialization {
namespace detail {
/// Parse the canonical unsigned decimal address identity. The empty spelling
/// denotes the reserved null identity; explicit zero and leading zeros fail.
[[nodiscard]] inline CResult<std::uint32_t>
parse_address_identity_impl(std::string_view id, CCallStackDebugContext& context) {
    if (id.empty())
        return 0;
    std::uint32_t n{};
    auto parsed = std::from_chars(id.data(), id.data() + id.size(), n);
    if (parsed.ec != std::errc{} || parsed.ptr != id.data() + id.size() || !n || id.front() == '0')
        LO6RS_FAIL(context,
                   CError(ErrorCode::INVALID_OBJECT_IDENTITY, "invalid 32-bit object identity"));
    return n;
}
} // namespace detail
[[nodiscard]] inline CResult<std::uint32_t> tryParseAddressIdentity32(std::string_view id) {
    CCallStackDebugContext context;
    return detail::parse_address_identity_impl(id, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
inline std::uint32_t parseAddressIdentity32(std::string_view id) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    return ::lo6rs::detail::take_fresh_success(detail::parse_address_identity_impl(id, context));
}
#endif
#if LO6RS_HAS_EXCEPTIONS
namespace detail {
/// @exceptionsonly
inline std::uint32_t address_identity(std::string_view id) {
    return legacy_result_value(tryParseAddressIdentity32(id));
}
} // namespace detail
#endif
} // namespace lo6rs::serialization
