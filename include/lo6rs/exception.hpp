/** @file
 * @brief Optional C++ exception carriers for published diagnostics.
 */
#pragma once
#include <lo6rs/config.hpp>
#if LO6RS_ENABLE_EXCEPTIONS
#include <lo6rs/error.hpp>
#include <concepts>
#include <exception>
#include <memory>
#include <utility>

namespace lo6rs {
/// Own one immutable diagnostic; independent of the reflected error hierarchy.
class CException : public std::exception {
    const std::shared_ptr<const CError> m_pError;
    const std::shared_ptr<const CErrorContext> m_pContext;

public:
    explicit CException(std::shared_ptr<const CError> error_ptr)
        : CException(error_ptr, error_ptr ? error_ptr->sharedContext() : nullptr) {}
    // The additional context owner is temporary migration support for older
    // results which appended frames on ascent. The original error is not sliced.
    CException(std::shared_ptr<const CError> error_ptr,
               std::shared_ptr<const CErrorContext> context_ptr)
        : m_pError(std::move(error_ptr)), m_pContext(std::move(context_ptr)) {
        if (!m_pError)
            std::terminate();
    }
    [[nodiscard]] const CError& error() const noexcept {
        return *m_pError;
    }
    [[nodiscard]] std::shared_ptr<const CError> shareError() const noexcept {
        return m_pError;
    }
    [[nodiscard]] const CErrorContext* context() const noexcept {
        return m_pContext.get();
    }
    [[nodiscard]] std::string describe() const {
        return m_pError->describe(context());
    }
    [[nodiscard]] const char* what() const noexcept override {
        return m_pError->what();
    }
};

/// Exact typed catching plus the common CException base; no mirrored hierarchy.
template <class Err>
    requires std::derived_from<Err, CError>
class CSpecificException final : public CException {
    const Err* const m_pTypedError;

public:
    explicit CSpecificException(std::shared_ptr<const Err> error_ptr)
        : CException(error_ptr), m_pTypedError(error_ptr.get()) {}
    CSpecificException(std::shared_ptr<const Err> error_ptr,
                       std::shared_ptr<const CErrorContext> context_ptr)
        : CException(error_ptr, std::move(context_ptr)), m_pTypedError(error_ptr.get()) {}
    [[nodiscard]] const Err& error() const noexcept {
        return *m_pTypedError;
    }
};
} // namespace lo6rs
#endif
