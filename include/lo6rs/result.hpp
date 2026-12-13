/** @file
 * @brief Owned operation errors and optional result-to-exception convenience.
 */
#pragma once
#include <lo6rs/config.hpp>
#include <lo6rs/error.hpp>
#include <lo6rs/result_fwd.hpp>
#include <concepts>
#include <exception>
#include <memory>
#include <utility>
#include <variant> // std::monostate for a successful operation without a payload

namespace lo6rs {
/// Move-only typed result. Failure does not construct a T. A successful
/// pointer may be null or own an error object as ordinary data. A moved-from
/// or valueless result is not an operation outcome; check hasValue() before
/// accessing the success alternative. Do not mutate m_value to create invalid states.
template <class T, class Err>
    requires std::derived_from<Err, CError>
struct [[nodiscard]] CValueOrError {
    struct CFailure {
        std::unique_ptr<Err> m_pError;
    };
    std::variant<T, CFailure> m_value;

    // Intentionally implicit: returning T reports success.
    CValueOrError(T value) : m_value(std::in_place_index<0>, std::move(value)) {}

    [[nodiscard]] bool encounteredError() const noexcept {
        return getError() != nullptr;
    }
    [[nodiscard]] bool hasValue() const noexcept {
        return std::holds_alternative<T>(m_value);
    }
    [[nodiscard]] T* getValue() noexcept {
        return std::get_if<0>(&m_value);
    }
    [[nodiscard]] const T* getValue() const noexcept {
        return std::get_if<0>(&m_value);
    }
    [[nodiscard]] Err* getError() noexcept {
        if (auto* failure_ptr = std::get_if<CFailure>(&m_value))
            return failure_ptr->m_pError.get();
        return nullptr;
    }
    [[nodiscard]] const Err* getError() const noexcept {
        if (const auto* failure_ptr = std::get_if<CFailure>(&m_value))
            return failure_ptr->m_pError.get();
        return nullptr;
    }
    /// Checked success access; misuse is a programming error in every build.
    [[nodiscard]] T& value() & noexcept {
        if (auto* ptr = getValue())
            return *ptr;
        std::terminate();
    }
    [[nodiscard]] const T& value() const & noexcept {
        if (const auto* ptr = getValue())
            return *ptr;
        std::terminate();
    }
    [[nodiscard]] T&& value() && noexcept {
        return std::move(value());
    }
    /// Consume a live failure, preserving its static error type and identity.
    /// The result no longer represents an outcome after this operation.
    [[nodiscard]] std::unique_ptr<Err> takeError() && noexcept {
        auto* failure_ptr = std::get_if<CFailure>(&m_value);
        if (!failure_ptr || !failure_ptr->m_pError)
            std::terminate();
        return std::move(failure_ptr->m_pError);
    }
    /// A null failure owner is an invariant violation, not a successful value.
    [[nodiscard]] static CValueOrError failure(std::unique_ptr<Err> error_ptr) {
        if (!error_ptr)
            std::terminate();
        return CValueOrError(CFailure{std::move(error_ptr)});
    }
    [[nodiscard]] static CValueOrError failure(std::unique_ptr<Err> error_ptr,
                                               CErrorFrame frame) {
        if (!error_ptr)
            std::terminate();
        error_ptr->addContext(std::move(frame));
        return failure(std::move(error_ptr));
    }

private:
    explicit CValueOrError(CFailure failure)
        : m_value(std::in_place_index<1>, std::move(failure)) {}
};

#if LO6RS_HAS_EXCEPTIONS
namespace serialization::detail {
// Temporary bridge for pre-existing throwing entry points. Remove these callers
// as they migrate to results; new throwing APIs must honor the opt-in macro.
// This legacy by-value exception still slices a custom diagnostic subtype.
template <class T, class Err> T legacy_result_value(CResult<T, Err> result) {
    if (result.encounteredError())
        throw std::move(static_cast<CError&>(*result.getError()));
    return std::move(result).value();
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
template <class T, class Err> T valueOrThrow(CResult<T, Err> result) {
    if (result.encounteredError())
        throw CErrorException(std::move(result).takeError());
    return std::move(result).value();
}
#endif
} // namespace lo6rs
