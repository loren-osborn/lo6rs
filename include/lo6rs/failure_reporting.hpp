/** @file
 * @brief Source-site failure reporting shared by result and optional throwing APIs.
 */
#pragma once
#include <lo6rs/call_stack_debug_context.hpp>
#include <lo6rs/exception.hpp>
#include <lo6rs/result.hpp>
#include <concepts>
#include <memory>
#include <type_traits>
#include <utility>

namespace lo6rs::detail {
/// Carries a published diagnostic to any compatible result success type.
template <class Err>
    requires std::derived_from<Err, CError>
class CReportedFailure {
    const std::shared_ptr<const Err> m_pError;

public:
    explicit CReportedFailure(std::shared_ptr<const Err> error_ptr)
        : m_pError(std::move(error_ptr)) {}
    template <class T, class E>
        requires std::derived_from<Err, E>
    operator CResult<T, E>() const {
        return CResult<T, E>::fromPublishedError(m_pError);
    }
#if LO6RS_ENABLE_EXCEPTIONS
    /// @throwingoptin
    [[nodiscard]] CSpecificException<Err> exception() const {
        return CSpecificException<Err>(m_pError);
    }
#endif
};

/// Transfer an unpublished error, preserving its concrete static type.
template <class Err>
    requires std::derived_from<Err, CError>
[[nodiscard]] CReportedFailure<Err> prepare_failure(const CCallStackDebugContext& context,
                                                    std::unique_ptr<Err> error_ptr) {
    if (!error_ptr)
        std::terminate();
    auto& error = static_cast<CError&>(*error_ptr);
    error.setContext(context.snapshot(error.sharedContext()));
    return CReportedFailure<Err>(std::shared_ptr<const Err>(std::move(error_ptr)));
}

/// Also accept a concrete error expression, or an already prepared value.
/// Use a typed unique_ptr for immovable errors or to avoid copying lvalues.
template <class Err>
    requires std::derived_from<std::remove_cvref_t<Err>, CError>
[[nodiscard]] auto prepare_failure(const CCallStackDebugContext& context, Err&& error) {
    return prepare_failure(context,
                           std::make_unique<std::remove_cvref_t<Err>>(std::forward<Err>(error)));
}
} // namespace lo6rs::detail

/// Report a terminal failure from a result-returning implementation. Both
/// arguments are evaluated once. The throw expression deliberately lives at
/// the expansion site. Pass a concrete error or an exclusively owned typed pointer.
#if LO6RS_ENABLE_EXCEPTIONS
#define LO6RS_FAIL(context_expr, ...)                                                              \
    do {                                                                                           \
        const auto& lo6rs_failure_context_ = (context_expr);                                       \
        auto lo6rs_reported_failure_ =                                                             \
            ::lo6rs::detail::prepare_failure(lo6rs_failure_context_, (__VA_ARGS__));               \
        if (lo6rs_failure_context_.propagation() == ::lo6rs::ErrorPropagation::THROW_EXCEPTION)    \
            throw lo6rs_reported_failure_.exception();                                             \
        return lo6rs_reported_failure_;                                                            \
    } while (false)
#else
#define LO6RS_FAIL(context_expr, ...)                                                              \
    do {                                                                                           \
        const auto& lo6rs_failure_context_ = (context_expr);                                       \
        return ::lo6rs::detail::prepare_failure(lo6rs_failure_context_, (__VA_ARGS__));            \
    } while (false)
#endif
