#include <lo6rs/detail/checked_continuation.hpp>
#include <cstdio>
#include <cstdlib>
#include <source_location>

using namespace lo6rs;
using Status = CResult<std::monostate>;
using serialization::detail::checked_continuation_impl;

namespace {
void check(bool condition, std::source_location loc = std::source_location::current()) {
    if (!condition) {
        std::fprintf(stderr, "failed at %u\n", static_cast<unsigned>(loc.line()));
        std::abort();
    }
}
} // namespace


int main() {
    CCallStackDebugContext ctx;
    int calls = 0;
    const auto next = [&](int v) -> Status {
        ++calls;
        if (v != 7)
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "bad continuation value"));
        return std::monostate{};
    };
    check(checked_continuation_impl<int>([](const auto& once) { return once(7); }, next, ctx).hasValue());
    check(calls == 1);
    check(checked_continuation_impl<int>([](const auto&) -> Status { return std::monostate{}; }, next, ctx).encounteredError());
    check(calls == 1);
    auto repeated = checked_continuation_impl<int>([](const auto& once) -> Status {
        (void)once(7);
        (void)once(7);
        return std::monostate{};
    }, next, ctx);
    check(repeated.encounteredError() && calls == 2);
    std::shared_ptr<const CError> original;
    auto swallowed = checked_continuation_impl<int>([&](const auto& once) -> Status {
        original = once(0).shareError();
        (void)once(7);
        return std::monostate{};
    }, next, ctx);
    check(swallowed.getError() == original.get() && calls == 3);
    auto hook_failure = checked_continuation_impl<int>([&](const auto&) -> Status {
        LO6RS_FAIL(ctx, CError(ErrorCode::INPUT_FAILURE, "hook failed"));
    }, next, ctx);
    check(hook_failure.getError()->code() == ErrorCode::INPUT_FAILURE && calls == 3);
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)checked_continuation_impl<int>([](const auto& once) { return once(0); },
            [&](int) -> Status { LO6RS_FAIL(throwing, CError(ErrorCode::INPUT_FAILURE, "source")); }, throwing);
    } catch (const CSpecificException<CError>& ex) {
        caught = ex.error().code() == ErrorCode::INPUT_FAILURE;
    }
    check(caught);
#endif
}
