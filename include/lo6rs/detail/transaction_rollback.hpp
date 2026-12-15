/** @file
 * @brief Result-driven publication and rollback, with a temporary legacy boundary.
 */
#pragma once
#include <lo6rs/failure_reporting.hpp>
#include <functional>
#include <string_view>

namespace lo6rs::detail {
/// Apply a staged transaction once. On failure restore once, including when
/// the application selected source-site throwing propagation. Rollback must
/// attempt its independent restorations and return its first operational error;
/// allocation failure is not recoverable. No exception is needed for the
/// native result path. The legacy handler preserves the primary exception.
/// The current single-cause CError retains the primary result and includes
/// the restoration diagnostic in the compound failure message.
template <class Apply, class Restore>
[[nodiscard]] CResult<std::monostate> publish_with_rollback_impl(
    Apply&& apply, Restore&& restore, CCallStackDebugContext& ctx,
    std::string_view rollback_message = "rollback failed") {
    using Status = CResult<std::monostate>;
    auto rollback = [&]() -> Status {
        LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(ctx);
        return std::invoke(restore);
    };
    const auto applied = [&]() -> Status {
#if LO6RS_HAS_EXCEPTIONS
        try {
#endif
            return std::invoke(apply);
#if LO6RS_HAS_EXCEPTIONS
        } catch (...) {
            const auto restored = rollback();
            if (restored.encounteredError())
                std::throw_with_nested(CLegacyException(ErrorCode::UNSPECIFIED,
                    std::string(rollback_message) + ": " + restored.describeError(),
                    restored.shareError()));
            throw;
        }
#endif
    }();
    if (applied.hasValue())
        return applied;
    const auto restored = rollback();
    if (restored.encounteredError())
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSPECIFIED,
            std::string(rollback_message) + ": " + restored.describeError(), applied.shareError()));
    return applied;
}
} // namespace lo6rs::detail
