/** @file
 * @brief Application authorization for external Binary version aliases.
 */
#pragma once
#include <lo6rs/result.hpp>
#include <cstdint>
#include <functional>
#include <string_view>

namespace lo6rs::serialization {
/// External version evidence. The application may attest that the stored
/// version uses the already selected layout; LO6RS cannot infer that fact.
struct CBinaryVersionMismatch {
    std::string_view m_className;
    std::uint32_t m_stored;
    std::uint32_t m_expected;
};
using BinaryVersionResolver = std::function<bool(const CBinaryVersionMismatch&)>;
/// Matching versions never invoke the callback. A mismatch needs affirmative
/// application authorization; no resolver (or false) is a terminal failure.
/// Evidence is borrowed for the synchronous call; the selected layout is not changed.
[[nodiscard]] inline CResult<std::monostate>
tryAuthorizeBinaryVersion(const CBinaryVersionMismatch& evidence,
                          const BinaryVersionResolver& resolver = {}) {
    if (evidence.m_stored == evidence.m_expected || (resolver && resolver(evidence)))
        return std::monostate{};
    return CResult<std::monostate>::failure(
        std::make_unique<CError>(ErrorCode::BINARY_VERSION_MISMATCH,
                                 "external binary class version mismatch: " +
                                     std::string(evidence.m_className)),
        {"external Binary version", {}, {}, std::string(evidence.m_className)});
}
} // namespace lo6rs::serialization
