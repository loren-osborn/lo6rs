/** @file
 * @brief Owned operation errors and optional result-to-exception convenience.
 */
#pragma once
#include <lo6rs/config.hpp>
#include <lo6rs/error.hpp>
#include <concepts>
#include <exception>
#include <memory>
#include <utility>
#include <variant> // std::monostate for a successful operation without a payload

namespace lo6rs {
/// The error pointer is the sole outcome discriminator. A successful pointer
/// value may itself be null, or may own an error object as ordinary data.
/// T must be default-initializable: failure constructs an unused T{}. Use an
/// owning pointer or optional value for payloads requiring other construction.
/// Results are move-only. A moved-from result is not an operation outcome.
/// Do not inspect m_value after failure or mutate m_pError to manufacture success.
template <class T> struct [[nodiscard]] CValueOrError {
    static_assert(std::default_initializable<T>);
    std::unique_ptr<CError> m_pError;
    T m_value;

    // Intentionally implicit: returning a T from a result-returning function
    // reports success. A returned error object can also be a successful T.
    CValueOrError(T value) : m_value(std::move(value)) {}

    [[nodiscard]] bool encounteredError() const noexcept {
        return m_pError != nullptr;
    }

    /// Transfer an existing diagnostic, preserving its identity and subtype.
    /// Null is a programming error, not a valid failure. Reject it in all builds.
    [[nodiscard]] static CValueOrError failure(std::unique_ptr<CError> error_ptr) {
        if (!error_ptr)
            std::terminate();
        return CValueOrError(std::move(error_ptr), CFailureTag{});
    }

    /// Transfer a diagnostic while recording an additional propagation frame.
    [[nodiscard]] static CValueOrError failure(std::unique_ptr<CError> error_ptr,
                                               CErrorFrame frame) {
        if (!error_ptr)
            std::terminate();
        error_ptr->addContext(std::move(frame));
        return failure(std::move(error_ptr));
    }

private:
    struct CFailureTag {};
    CValueOrError(std::unique_ptr<CError> error_ptr, CFailureTag)
        : m_pError(std::move(error_ptr)), m_value{} {}
};

/// Transitional spelling used by the already migrated readers.
template <class T> using CResult = CValueOrError<T>;

#if LO6RS_HAS_EXCEPTIONS
namespace serialization::detail {
// Temporary bridge for pre-existing throwing entry points. Remove these callers
// as they migrate to results; new throwing APIs must honor the opt-in macro.
// This legacy by-value exception still slices a custom diagnostic subtype.
template <class T> T legacy_result_value(CResult<T> result) {
    if (result.encounteredError())
        throw std::move(*result.m_pError);
    return std::move(result.m_value);
}
} // namespace serialization::detail
#endif
#if LO6RS_ENABLE_EXCEPTIONS
/// Optional exception carrier. The legacy diagnostic base keeps existing
/// catches working; error() exposes the original, unsliced polymorphic object.
/// Exception copies share that object, independently of the move-only result.
class CErrorException final : public CError {
    std::shared_ptr<const CError> m_pError;
    static const CError& checkedError(const std::unique_ptr<CError>& error_ptr) {
        if (!error_ptr)
            std::terminate();
        return *error_ptr;
    }

public:
    explicit CErrorException(std::unique_ptr<CError> error_ptr)
        : CError(checkedError(error_ptr)), m_pError(std::move(error_ptr)) {}
    [[nodiscard]] const CError& error() const noexcept {
        return *m_pError;
    }
};
/// Optional convenience for translating a terminal error into an exception.
/// The original diagnostic is retained rather than thrown by value.
template <class T> T valueOrThrow(CResult<T> result) {
    if (result.encounteredError())
        throw CErrorException(std::move(result.m_pError));
    return std::move(result.m_value);
}
#endif
} // namespace lo6rs
