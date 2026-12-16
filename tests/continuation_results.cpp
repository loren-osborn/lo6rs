#include <lo6rs/detail/checked_continuation.hpp>
#include <lo6rs/detail/transaction_rollback.hpp>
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

static void check_transaction_rollback() {
    using lo6rs::detail::publish_with_rollback_impl;
    CCallStackDebugContext ctx;
    int applications = 0, restorations = 0;
    auto restore = [&]() -> Status {
        ++restorations;
        return std::monostate{};
    };
    check(publish_with_rollback_impl(
              [&]() -> Status {
                  ++applications;
                  return std::monostate{};
              },
              restore, ctx)
              .hasValue());
    check(applications == 1 && restorations == 0);
    const Status primary = lo6rs::detail::prepare_failure(ctx, CError("primary"));
    const Status restoration = lo6rs::detail::prepare_failure(ctx, CError("restoration"));
    auto apply_failure = [&]() -> Status {
        ++applications;
        return primary;
    };
    auto restore_failure = [&]() -> Status {
        ++restorations;
        return restoration;
    };
    const auto failed = publish_with_rollback_impl(apply_failure, restore, ctx);
    check(failed.getError() == primary.getError());
    check(applications == 2 && restorations == 1);
    const auto compound = publish_with_rollback_impl(apply_failure, restore_failure, ctx);
    check(compound.getError()->shareCause() == primary.shareError());
    check(compound.describeError().find("restoration") != std::string::npos);
    check(applications == 3 && restorations == 2);
#if LO6RS_HAS_EXCEPTIONS
    const auto legacy = std::make_exception_ptr(CLegacyException("legacy primary"));
    auto throw_legacy = [&]() -> Status { std::rethrow_exception(legacy); };
    bool caught = false;
    try {
        (void)publish_with_rollback_impl(throw_legacy, restore, ctx);
    } catch (const CLegacyException&) {
        caught = std::current_exception() == legacy;
    }
    check(caught && restorations == 3);
    caught = false;
    try {
        (void)publish_with_rollback_impl(throw_legacy, restore_failure, ctx);
    } catch (const CLegacyException& error) {
        check(error.shareError()->shareCause() == restoration.shareError());
        // Catch the nested base explicitly: rethrow_if_nested requires RTTI.
        const auto compound_exception = std::current_exception();
        try {
            std::rethrow_exception(compound_exception);
        } catch (const std::nested_exception& nested) {
            caught = nested.nested_ptr() == legacy;
        }
    }
    check(caught && restorations == 4);
#endif
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool source_caught = false;
    try {
        (void)publish_with_rollback_impl(
            [&]() -> Status {
                LO6RS_FAIL(throwing, CError(ErrorCode::INPUT_FAILURE, "source-site failure"));
            },
            [&]() -> Status {
                check(throwing.propagation() == ErrorPropagation::RETURN_ERROR);
                ++restorations;
                return std::monostate{};
            },
            throwing);
    } catch (const CSpecificException<CError>& error) {
        source_caught = error.error().code() == ErrorCode::INPUT_FAILURE;
    }
    check(source_caught && restorations == 5);
    check(throwing.propagation() == ErrorPropagation::THROW_EXCEPTION);
#endif
}

int main() {
    check_transaction_rollback();
    CCallStackDebugContext ctx;
    int calls = 0;
    const auto next = [&](int v) -> Status {
        ++calls;
        if (v != 7)
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "bad continuation value"));
        return std::monostate{};
    };
    check(checked_continuation_impl<int>([](const auto& once) { return once(7); }, next, ctx)
              .hasValue());
    check(calls == 1);
    check(checked_continuation_impl<int>([](const auto&) -> Status { return std::monostate{}; },
                                         next, ctx)
              .encounteredError());
    check(calls == 1);
    auto repeated = checked_continuation_impl<int>(
        [](const auto& once) -> Status {
            (void)once(7);
            (void)once(7);
            return std::monostate{};
        },
        next, ctx);
    check(repeated.encounteredError() && calls == 2);
    std::shared_ptr<const CError> original;
    auto swallowed = checked_continuation_impl<int>(
        [&](const auto& once) -> Status {
            original = once(0).shareError();
            (void)once(7);
            return std::monostate{};
        },
        next, ctx);
    check(swallowed.getError() == original.get() && calls == 3);
    auto hook_failure = checked_continuation_impl<int>(
        [&](const auto&) -> Status {
            LO6RS_FAIL(ctx, CError(ErrorCode::INPUT_FAILURE, "hook failed"));
        },
        next, ctx);
    check(hook_failure.getError()->code() == ErrorCode::INPUT_FAILURE && calls == 3);
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)checked_continuation_impl<int>(
            [](const auto& once) { return once(0); },
            [&](int) -> Status {
                LO6RS_FAIL(throwing, CError(ErrorCode::INPUT_FAILURE, "source"));
            },
            throwing);
    } catch (const CSpecificException<CError>& ex) {
        caught = ex.error().code() == ErrorCode::INPUT_FAILURE;
    }
    check(caught);
#endif
}
