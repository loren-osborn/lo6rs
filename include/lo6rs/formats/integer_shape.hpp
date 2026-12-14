/** @file
 * @brief Semantic integer width and physical byte significance contracts.
 */
#pragma once

namespace lo6rs::serialization {
// Semantic integer storage, independent of the selected physical encoding.
enum class StreamSignedness { UNSIGNED_VALUE, SIGNED_VALUE };
struct CStreamIntegerShape {
    unsigned m_bytes;
    StreamSignedness m_signedness;
};
/// Octet significance order, independent of the host's byte order.
enum class StreamByteOrder { LITTLE_ENDIAN_ORDER, BIG_ENDIAN_ORDER };
} // namespace lo6rs::serialization
