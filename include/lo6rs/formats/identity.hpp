/** @file
 * @brief Canonical decimal spelling of a 32-bit graph identity.
 */
#pragma once
#include <lo6rs/result.hpp>
#include <charconv>
#include <cstdint>
#include <string_view>

namespace lo6rs::serialization {
/// Parse the canonical unsigned decimal address identity. The empty spelling
/// denotes the reserved null identity; explicit zero and leading zeros fail.
[[nodiscard]] inline CResult<std::uint32_t> tryParseAddressIdentity32(std::string_view id) {
    if (id.empty())
        return 0;
    std::uint32_t n{};
    auto parsed = std::from_chars(id.data(), id.data() + id.size(), n);
    if (parsed.ec != std::errc{} || parsed.ptr != id.data() + id.size() || !n ||
        id.front() == '0')
        return CResult<std::uint32_t>::failure(
            std::make_unique<CError>(ErrorCode::INVALID_OBJECT_IDENTITY,
                                     "invalid 32-bit object identity"));
    return n;
}
#if LO6RS_HAS_EXCEPTIONS
namespace detail {
inline std::uint32_t address_identity(std::string_view id) {
    return legacy_result_value(tryParseAddressIdentity32(id));
}
} // namespace detail
#endif
} // namespace lo6rs::serialization
