/** @file
 * @brief Application authorization for external Binary version aliases.
 */
#pragma once
#include <lo6rs/failure_reporting.hpp>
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
namespace detail {
/// Matching versions never invoke the callback. A mismatch needs affirmative
/// application authorization; no resolver (or false) is a terminal failure.
/// Evidence is borrowed for the synchronous call; the selected layout is not changed.
[[nodiscard]] inline CResult<std::monostate>
authorize_binary_version_impl(const CBinaryVersionMismatch& evidence,
                              const BinaryVersionResolver& resolver,
                              CCallStackDebugContext& context) {
    if (evidence.m_stored == evidence.m_expected || (resolver && resolver(evidence)))
        return std::monostate{};
    CCallStackDebugContext::CFrame frame(
        context, {"external Binary version", {}, {}, std::string(evidence.m_className)});
    LO6RS_FAIL(context, CError(ErrorCode::BINARY_VERSION_MISMATCH,
                               "external binary class version mismatch: " +
                                   std::string(evidence.m_className)));
}
} // namespace detail
[[nodiscard]] inline CResult<std::monostate>
tryAuthorizeBinaryVersion(const CBinaryVersionMismatch& evidence,
                          const BinaryVersionResolver& resolver = {}) {
    CCallStackDebugContext context;
    return detail::authorize_binary_version_impl(evidence, resolver, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
inline void authorizeBinaryVersion(const CBinaryVersionMismatch& evidence,
                                   const BinaryVersionResolver& resolver = {}) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    (void)::lo6rs::detail::take_fresh_success(
        detail::authorize_binary_version_impl(evidence, resolver, context));
}
#endif
} // namespace lo6rs::serialization
