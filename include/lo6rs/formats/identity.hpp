/** @file
 * @brief Canonical decimal spelling of a 32-bit graph identity.
 */
#pragma once
#include <lo6rs/formats/contracts.hpp>
#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>

namespace lo6rs::serialization::detail {
inline std::uint32_t address_identity(std::string_view id) {
    if (id.empty())
        return 0;
    std::uint32_t n{};
    auto parsed = std::from_chars(id.data(), id.data() + id.size(), n);
    if (parsed.ec != std::errc{} || parsed.ptr != id.data() + id.size() || !n ||
        std::to_string(n) != id)
        throw CError("invalid 32-bit object identity");
    return n;
}
} // namespace lo6rs::serialization::detail
