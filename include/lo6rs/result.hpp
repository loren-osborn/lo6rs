/** @file
 * @brief Immutable operation outcomes and optional result-to-exception convenience.
 */
#pragma once
#include <lo6rs/config.hpp>
#include <lo6rs/error.hpp>
#include <lo6rs/exception.hpp>
#include <lo6rs/result_fwd.hpp>
#include <concepts>
#include <exception>
#include <memory>
#include <utility>
#include <variant> // std::monostate for a successful operation without a payload

namespace lo6rs {
namespace detail {
template <class Err>
    requires std::derived_from<Err, CError>
class CReportedFailure;
template <class T, class Err> T take_fresh_success(CResult<T, Err> result);
}
#if LO6RS_HAS_EXCEPTIONS
namespace serialization::detail {
template <class T, class Err> T legacy_result_value(CResult<T, Err> result);
}
#endif
/// Read-only typed operation outcome. Copy construction shares immutable
/// diagnostics and copies successful values according to T's copy semantics.
/// Moving a whole result may move its successful value; the moved-from success
/// must not be used as the original outcome. Failure moves preserve the error.
/// Immutability is shallow: a pointer-valued success retains T's pointee semantics.
template <class T, class Err>
    requires std::derived_from<Err, CError>
struct [[nodiscard]] CValueOrError {
private:
    template <class U, class E>
        requires std::derived_from<E, CError>
    friend struct CValueOrError;
    template <class E>
        requires std::derived_from<E, CError>
    friend class detail::CReportedFailure;
    template <class U, class E>
    friend U detail::take_fresh_success(CResult<U, E> result);
#if LO6RS_HAS_EXCEPTIONS
    template <class U, class E>
    friend U serialization::detail::legacy_result_value(CResult<U, E> result);
#endif
    struct CFailure {
        // Const owners make moving a failure copy its references instead of
        // emptying it. Only the success alternative can be moved from.
        const std::shared_ptr<const Err> m_pError;
        const std::shared_ptr<const CErrorContext> m_pContext;
    };
    std::variant<T, CFailure> m_value;

    explicit CValueOrError(CFailure failure)
        : m_value(std::in_place_index<1>, std::move(failure)) {}
    [[nodiscard]] const CFailure& failureState() const noexcept {
        if (const auto* ptr = std::get_if<1>(&m_value))
            return *ptr;
        std::terminate();
    }
    // Only the transitional throwing adapters need a by-value base diagnostic.
    [[nodiscard]] CError legacyDiagnostic() const {
        const auto& failure = failureState();
        return static_cast<const CError&>(*failure.m_pError).withContextChain(failure.m_pContext);
    }

    /// Retain a previously published immutable diagnostic.
    [[nodiscard]] static CValueOrError fromPublishedError(std::shared_ptr<const Err> error_ptr) {
        if (!error_ptr)
            std::terminate();
        auto context_ptr = static_cast<const CError&>(*error_ptr).sharedContext();
        return CValueOrError(CFailure{std::move(error_ptr), std::move(context_ptr)});
    }

public:
    // Intentionally implicit: returning T reports success.
    CValueOrError(T value) : m_value(std::in_place_index<0>, std::move(value)) {}
    CValueOrError(const CValueOrError&) = default;
    CValueOrError(CValueOrError&&) = default;
    CValueOrError& operator=(const CValueOrError&) = delete;
    CValueOrError& operator=(CValueOrError&&) = delete;

    [[nodiscard]] bool encounteredError() const noexcept {
        return getError() != nullptr;
    }
    [[nodiscard]] bool hasValue() const noexcept {
        return std::holds_alternative<T>(m_value);
    }
    [[nodiscard]] const T* getValue() const noexcept {
        return std::get_if<0>(&m_value);
    }
    /// The original typed diagnostic, without outer propagation frames.
    [[nodiscard]] const Err* getError() const noexcept {
        if (const auto* failure_ptr = std::get_if<1>(&m_value))
            return failure_ptr->m_pError.get();
        return nullptr;
    }
    /// Retain the original immutable diagnostic independently of this result.
    [[nodiscard]] std::shared_ptr<const Err> shareError() const noexcept {
        if (const auto* failure_ptr = std::get_if<1>(&m_value))
            return failure_ptr->m_pError;
        return {};
    }
    /// Complete diagnostic context for this outcome, outermost frame first.
    [[nodiscard]] const CErrorContext* context() const noexcept {
        if (const auto* failure_ptr = std::get_if<1>(&m_value))
            return failure_ptr->m_pContext.get();
        return nullptr;
    }
    /// Retain full diagnostic context independently of the result, including
    /// any migration-era frames appended on ascent.
    [[nodiscard]] std::shared_ptr<const CErrorContext> shareContext() const noexcept {
        if (const auto* failure_ptr = std::get_if<1>(&m_value))
            return failure_ptr->m_pContext;
        return {};
    }
    /// Render the complete failure, including context added by propagation.
    [[nodiscard]] std::string describeError() const {
        return static_cast<const CError&>(*failureState().m_pError).describe(context());
    }
    /// Checked read-only success access; misuse is a programming error.
    [[nodiscard]] const T& value() const& noexcept {
        if (const auto* ptr = getValue())
            return *ptr;
        std::terminate();
    }
    // A reference to a temporary outcome would dangle after its full expression.
    const T& value() const&& = delete;

    /// Publish an exclusively owned diagnostic as immutable shared state.
    [[nodiscard]] static CValueOrError failure(std::unique_ptr<Err> error_ptr) {
        if (!error_ptr)
            std::terminate();
        return fromPublishedError(std::shared_ptr<const Err>(std::move(error_ptr)));
    }
    [[nodiscard]] static CValueOrError failure(std::unique_ptr<Err> error_ptr, CErrorFrame frame) {
        if (!error_ptr)
            std::terminate();
        static_cast<CError&>(*error_ptr).addContext(std::move(frame));
        return failure(std::move(error_ptr));
    }
    /// Propagate a failure without consuming or changing its original result.
    /// Conversion to a base error type is explicit at the destination type.
    template <class U, class E>
        requires std::derived_from<E, Err>
    [[nodiscard]] static CValueOrError propagateFailure(const CValueOrError<U, E>& source) {
        const auto& failure = source.failureState();
        return CValueOrError(CFailure{failure.m_pError, failure.m_pContext});
    }
    template <class U, class E>
        requires std::derived_from<E, Err>
    [[nodiscard]] static CValueOrError propagateFailure(const CValueOrError<U, E>& source,
                                                        CErrorFrame frame) {
        const auto& failure = source.failureState();
        auto context_ptr = std::make_shared<const CErrorContext>(
            CErrorContext{std::move(frame), failure.m_pContext});
        return CValueOrError(CFailure{failure.m_pError, std::move(context_ptr)});
    }
};

namespace detail {
// Only for an unexposed, fresh internal success. A caller must either check
// the result first or establish throwing mode; reaching this check with a
// failure is a contract violation.
// Moving preserves the payload's allocator and supports move-only values.
template <class T, class Err> T take_fresh_success(CResult<T, Err> result) {
    if (!result.hasValue())
        std::terminate();
    return std::move(std::get<0>(result.m_value));
}
} // namespace detail

#if LO6RS_HAS_EXCEPTIONS
namespace serialization::detail {
// Transitional internal adapter for fresh operation temporaries. The local
// by-value result is not exposed to callers; moving its private success avoids
// copying strings (and preserves their allocator). Legacy errors still slice.
template <class T, class Err> T legacy_result_value(CResult<T, Err> result) {
    if (result.encounteredError())
        throw result.legacyDiagnostic();
    return std::move(std::get<0>(result.m_value));
}
} // namespace serialization::detail
#endif
#if LO6RS_ENABLE_EXCEPTIONS
/// Explicit adapter for an already completed result. This cannot recreate
/// the original live failure stack; prefer the operation's throwing entry
/// point. Share the original typed diagnostic and its full result context.
/// Move-only successful values are inspectable but cannot be extracted here.
template <class T, class Err>
    requires std::copy_constructible<T>
T valueOrThrow(const CResult<T, Err>& result) {
    if (result.encounteredError())
        throw CSpecificException<Err>(result.shareError(), result.shareContext());
    return result.value();
}
#endif
} // namespace lo6rs
