/** @file
 * @brief Result-driven publication and rollback, with a temporary legacy boundary.
 */
#pragma once
#include <lo6rs/failure_reporting.hpp>
#include <functional>
#include <string_view>

namespace lo6rs::detail {
// Native compound failure keeps the primary diagnostic and describes restoration.
// Legacy entry points can supply their historical compound-error adapter instead,
// without duplicating the rollback and publication control flow.
struct CCompoundPublicationFailure {
    CResult<std::monostate> operator()(const CResult<std::monostate>& primary,
                                       const CResult<std::monostate>& restoration,
                                       CCallStackDebugContext& ctx,
                                       std::string_view message) const {
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSPECIFIED,
                               std::string(message) + ": " + restoration.describeError(),
                               primary.shareError()));
    }
};
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
struct CLegacyNestedPublicationFailure {
    /// @exceptionsonly
    CResult<std::monostate> operator()(const CResult<std::monostate>& primary,
                                       const CResult<std::monostate>& restoration,
                                       CCallStackDebugContext&, std::string_view message) const {
        try {
            throw CLegacyException(primary.shareError(), primary.shareContext());
        } catch (...) {
            std::throw_with_nested(CLegacyException(
                ErrorCode::UNSPECIFIED, std::string(message) + ": " + restoration.describeError(),
                restoration.shareError()));
        }
    }
};
#endif
/// Apply a staged transaction once. On failure restore once, including when
/// the application selected source-site throwing propagation. Rollback must
/// attempt its independent restorations and return its first operational error;
/// allocation failure is not recoverable. No exception is needed for the
/// native result path. The legacy handler preserves the primary exception.
/// The current single-cause CError retains the primary result and includes
/// the restoration diagnostic in the compound failure message.
template <class Apply, class Restore, class CompoundFailure = CCompoundPublicationFailure>
[[nodiscard]] CResult<std::monostate>
publish_with_rollback_impl(Apply&& apply, Restore&& restore, CCallStackDebugContext& ctx,
                           std::string_view rollback_message = "rollback failed",
                           CompoundFailure compound_failure = {}) {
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
                                                        std::string(rollback_message) + ": " +
                                                            restored.describeError(),
                                                        restored.shareError()));
            throw;
        }
#endif
    }();
    if (applied.hasValue())
        return applied;
    const auto restored = rollback();
    if (restored.encounteredError())
        return std::invoke(compound_failure, applied, restored, ctx, rollback_message);
    return applied;
}
} // namespace lo6rs::detail
