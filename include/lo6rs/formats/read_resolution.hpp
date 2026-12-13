/** @file
 * @brief Condition-specific application decisions for primitive value reads.
 */
#pragma once
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>

namespace lo6rs::serialization {
/// A fully consumed, invalid Binary/Wire Boolean byte. Its extent is known.
struct CInvalidBoolean {
    std::uint8_t m_stored;
    std::string_view m_fieldName{};
};
/// Return a replacement Boolean, or nullopt to reject. An empty resolver rejects.
/// The callback is synchronous; the evidence is borrowed for the duration of the call.
using BooleanResolver = std::function<std::optional<bool>(const CInvalidBoolean&)>;
} // namespace lo6rs::serialization
