/** @file
 * @brief Shared exactly-once contract for synchronous serialization hooks.
 */
#pragma once
#include <lo6rs/formats/contracts.hpp>
#include <lo6rs/failure_reporting.hpp>
#include <optional>
#include <functional>
#include <utility>

namespace lo6rs::serialization::detail {
/** Invoke a consumer hook that must complete its continuation exactly once.
 *
 * The continuation is borrowed for the duration of the call. A hook may not
 * retain it, omit it, repeat it, or turn its failure into success. Counting
 * invocations alone is insufficient: the continuation must actually complete.
 */
/// Result-native exactly-once continuation. A hook cannot turn a reported
/// failure into success, even if it discards the continuation's result.
template <class... Args, class Hook, class Next>
CResult<std::monostate> checked_continuation_impl(Hook&& hook, Next&& next,
                                                  CCallStackDebugContext& ctx) {
    using Status = CResult<std::monostate>;
    bool invoked_bool = false, completed_bool = false, repeated_bool = false;
    std::optional<Status> failure;
    const std::function<Status(Args...)> once = [&](Args... args) -> Status {
        if (invoked_bool) {
            repeated_bool = true;
            if (failure)
                return *failure;
            auto repeated = [&]() -> Status {
                LO6RS_FAIL(ctx, CError("repeated serialization continuation"));
            }();
            failure.emplace(repeated);
            return repeated;
        }
        invoked_bool = true;
        auto status = next(std::forward<Args>(args)...);
        if (status.encounteredError())
            failure.emplace(status);
        else
            completed_bool = true;
        return status;
    };
    const auto status = hook(once);
    if (failure)
        return *failure;
    if (status.encounteredError())
        return status;
    if (!completed_bool || repeated_bool)
        LO6RS_FAIL(ctx, CError("serialization continuation must complete exactly once"));
    return std::monostate{};
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <class... Args, class Hook, class Next>
void checked_continuation(Hook&& hook, Next&& next) {
    bool invoked_bool = false, repeated_bool = false, completed_bool = false;
    const std::function<void(Args...)> once = [&](Args... args) {
        if (invoked_bool) {
            repeated_bool = true;
            throw CLegacyException("repeated serialization continuation");
        }
        invoked_bool = true;
        next(std::forward<Args>(args)...);
        completed_bool = true;
    };
    hook(once);
    if (!completed_bool || repeated_bool)
        throw CLegacyException("serialization continuation must complete exactly once");
}
#endif
} // namespace lo6rs::serialization::detail
