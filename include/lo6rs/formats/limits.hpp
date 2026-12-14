/** @file
 * @brief Independent serialization resource budgets.
 */
#pragma once
#include <cstddef>

namespace lo6rs::serialization {
/// Bounds on a single operation; nested values consume remaining depth.
struct CSerializationLimits {
    std::size_t m_maxString = 1u << 20;
    std::size_t m_maxCollection = 1u << 20;
    std::size_t m_maxDepth = 128;
    std::size_t m_maxGraphBytes = 64u << 20;
    // Per bulk value budget, independent of ordinary sequence limits.
    std::size_t m_maxBlobBytes = 16u << 20;
};

} // namespace lo6rs::serialization
