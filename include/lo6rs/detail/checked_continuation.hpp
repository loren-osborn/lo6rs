/** @file
 * @brief Shared exactly-once contract for synchronous serialization hooks.
 */
#pragma once
#include <lo6rs/formats/contracts.hpp>
#include <functional>
#include <utility>

namespace lo6rs::serialization::detail {
/** Invoke a consumer hook that must complete its continuation exactly once.
 *
 * The continuation is borrowed for the duration of the call. A hook may not
 * retain it, omit it, repeat it, or turn its failure into success. Counting
 * invocations alone is insufficient: the continuation must actually complete.
 */
template <class... Args, class Hook, class Next>
void checked_continuation(Hook&& hook, Next&& next) {
    bool invoked = false, repeated = false, completed = false;
    const std::function<void(Args...)> once = [&](Args... args) {
        if (invoked) {
            repeated = true;
            throw CError("repeated serialization continuation");
        }
        invoked = true;
        next(std::forward<Args>(args)...);
        completed = true;
    };
    hook(once);
    if (!completed || repeated)
        throw CError("serialization continuation must complete exactly once");
}
} // namespace lo6rs::serialization::detail
