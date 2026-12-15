/** @file
 * @brief Structured operation failure diagnostics.
 */
#pragma once
#include <lo6rs/config.hpp>
#include <cstddef>
#include <exception>
#include <memory>
#include <optional>
#if LO6RS_HAS_EXCEPTIONS
#include <stdexcept>
#endif
#include <string>
#include <utility>

namespace lo6rs {
/// Stable categories for migrated operations; legacy diagnostics may be unspecified.
enum class ErrorCode {
    UNSPECIFIED,
    UNEXPECTED_END_OF_INPUT,
    INPUT_FAILURE,
    INVALID_STREAM_CONFIGURATION,
    INVALID_BOOLEAN,
    VARINT_OVERFLOW,
    NONCANONICAL_VARINT,
    BINARY_VERSION_OUT_OF_RANGE,
    BINARY_VERSION_MISMATCH,
    STRING_LIMIT_EXCEEDED,
    INVALID_TEXT_DELIMITER,
    INVALID_TEXT_ESCAPE,
    UNESCAPED_CONTROL_CHARACTER,
    TEXT_TOKEN_LIMIT_EXCEEDED,
    MISSING_TEXT_TOKEN,
    INVALID_TEXT_NUMBER,
    OUTPUT_FAILURE,
    OUTPUT_SIZE_EXCEEDED,
    OPAQUE_CONTEXT_RESTRICTED,
    NATIVE_OVERRIDE_REQUIRES_TYPED_EDIT,
    UNKNOWN_PROPERTY,
    TEXT_NUMBER_OUTPUT_FAILED,
    INVALID_TEXT_NAME,
    MISSING_TEXT_NAME,
    INVALID_OBJECT_IDENTITY,
    INVALID_INTEGER_SHAPE,
    INVALID_INTEGER_REPRESENTATION,
    INTEGER_WIDTH_EXCEEDED,
    INVALID_REFLECTION_NAME,
    INVALID_METADATA_DEFINITION,
    DUPLICATE_METADATA_DEFINITION,
    MISSING_METADATA_VALUE,
    INVALID_METADATA_KEY,
    INVALID_EXACT_NUMERIC_EVIDENCE,
    INVALID_BYTE_REGION,
    DIGEST_REGION_LIMIT,
    INVALID_DIGEST_ALGORITHM,
    INVALID_UNKNOWN_CLASS_DEFINITION,
    METADATA_CAPTURE_LIMIT,
    UNSUPPORTED_PROPERTY_OPERATION,
    INVALID_PROPERTY_STORAGE,
    INVALID_BOXED_PROPERTY_TYPE,
    PROPERTY_RANGE_VIOLATION
};
/// A diagnostic frame describes one operation surrounding the original failure.
/// Byte counts are relative to this operation, not absolute stream positions.
struct CErrorFrame {
    std::string m_operation{};
    std::optional<std::size_t> m_bytesConsumed{};
    std::string m_fieldName{};
    std::string m_className{};
};
/// Immutable, shared diagnostic context, outermost operation first.
struct CErrorContext {
    CErrorFrame m_frame;
    std::shared_ptr<const CErrorContext> m_pInner;
};
namespace serialization {
/// Diagnostic value, independent of the C++ exception hierarchy.
/// Constructing and returning this value does not require compiler exception support.
struct CError {
private:
    std::string m_message;
    ErrorCode m_code = ErrorCode::UNSPECIFIED;
    std::shared_ptr<const CErrorContext> m_pContext;
    const std::shared_ptr<const CError> m_pCause;

public:
    explicit CError(const char* message_ptr) : CError(ErrorCode::UNSPECIFIED, message_ptr) {}
    explicit CError(const std::string& message) : CError(ErrorCode::UNSPECIFIED, message) {}
    CError(const CError&) = default;
    CError(CError&&) noexcept = default;
    virtual ~CError() = default;
    [[nodiscard]] virtual const char* what() const noexcept {
        return m_message.c_str();
    }
    CError(ErrorCode code, const char* message_ptr, std::shared_ptr<const CError> cause_ptr = {})
        : m_message(message_ptr), m_code(code), m_pCause(std::move(cause_ptr)) {}
    CError(ErrorCode code, const std::string& message, std::shared_ptr<const CError> cause_ptr = {})
        : m_message(message), m_code(code), m_pCause(std::move(cause_ptr)) {}
    /// An independently meaningful failure which caused this one. Mere
    /// propagation shares the original diagnostic rather than adding causes.
    [[nodiscard]] const CError* cause() const noexcept {
        return m_pCause.get();
    }
    [[nodiscard]] std::shared_ptr<const CError> shareCause() const noexcept {
        return m_pCause;
    }
    ErrorCode code() const noexcept {
        return m_code;
    }
    /// Borrow the outermost frame for this diagnostic, or null if none is known.
    const CErrorContext* context() const noexcept {
        return m_pContext.get();
    }
    /// Retain the immutable context independently of this diagnostic.
    [[nodiscard]] std::shared_ptr<const CErrorContext> sharedContext() const noexcept {
        return m_pContext;
    }
    /// Enrich an unpublished, exclusively owned diagnostic in place.
    /// Previously shared inner frames remain immutable.
    void addContext(CErrorFrame frame) {
        m_pContext =
            std::make_shared<const CErrorContext>(CErrorContext{std::move(frame), m_pContext});
    }
    /// Install captured evidence before publishing an exclusively owned diagnostic.
    void setContext(std::shared_ptr<const CErrorContext> context_ptr) noexcept {
        m_pContext = std::move(context_ptr);
    }
    /// Preserve the original category and message while adding an outer frame.
    /// Copies of the original diagnostic remain unchanged. Allocate only on failure.
    [[nodiscard]] CError withContext(CErrorFrame frame) const {
        CError result(*this);
        result.addContext(std::move(frame));
        return result;
    }
    /// Base diagnostic copy for old catch-to-result adapters; may slice a subtype.
    [[nodiscard]] CError withContextChain(std::shared_ptr<const CErrorContext> context_ptr) const {
        CError result(*this);
        result.m_pContext = std::move(context_ptr);
        return result;
    }
    /// Render the full context for a human; what() retains the original message.
    [[nodiscard]] std::string describe() const {
        return describe(context());
    }
    /// Render a caller's immutable context chain around this original error.
    [[nodiscard]] std::string describe(const CErrorContext* context_ptr) const {
        std::string result;
        for (const CError* error_ptr = this; error_ptr; error_ptr = error_ptr->cause()) {
            if (error_ptr != this) {
                result += "\nCaused by: ";
                context_ptr = error_ptr->context();
            }
            for (auto* ptr = context_ptr; ptr; ptr = ptr->m_pInner.get()) {
                const auto& frame = ptr->m_frame;
                result += frame.m_operation;
                if (!frame.m_className.empty())
                    result += " [class: " + frame.m_className + "]";
                if (!frame.m_fieldName.empty())
                    result += " [field: " + frame.m_fieldName + "]";
                if (frame.m_bytesConsumed)
                    result += " [bytes consumed: " + std::to_string(*frame.m_bytesConsumed) + "]";
                result += ": ";
            }
            result += error_ptr->what();
        }
        return result;
    }
};
} // namespace serialization
using CError = serialization::CError;
#if LO6RS_HAS_EXCEPTIONS
namespace serialization {
/// Temporary carrier for unmigrated, compiler-exception-dependent operations.
/// Not the optional public CException API. Preserve legacy std::runtime_error
/// catches and retain published diagnostics without slicing. Not final because
/// std::throw_with_nested is still used by the legacy graph rollback path.
class CLegacyException : public std::runtime_error {
    std::shared_ptr<const CError> m_pError;
    std::shared_ptr<const CErrorContext> m_pContext;

    static const CError& requireError(const std::shared_ptr<const CError>& error_ptr) noexcept {
        if (!error_ptr)
            std::terminate();
        return *error_ptr;
    }

public:
    explicit CLegacyException(const char* message_ptr)
        : CLegacyException(std::make_shared<CError>(message_ptr)) {}
    explicit CLegacyException(const std::string& message)
        : CLegacyException(std::make_shared<CError>(message)) {}
    CLegacyException(ErrorCode code, const char* message_ptr,
                     std::shared_ptr<const CError> cause_ptr = {})
        : CLegacyException(std::make_shared<CError>(code, message_ptr, std::move(cause_ptr))) {}
    CLegacyException(ErrorCode code, const std::string& message,
                     std::shared_ptr<const CError> cause_ptr = {})
        : CLegacyException(std::make_shared<CError>(code, message, std::move(cause_ptr))) {}
    explicit CLegacyException(std::shared_ptr<const CError> error_ptr)
        : CLegacyException(error_ptr, requireError(error_ptr).sharedContext()) {}
    CLegacyException(std::shared_ptr<const CError> error_ptr,
                     std::shared_ptr<const CErrorContext> context_ptr)
        : std::runtime_error(requireError(error_ptr).what()), m_pError(std::move(error_ptr)),
          m_pContext(std::move(context_ptr)) {}
    [[nodiscard]] const CError& error() const noexcept { return *m_pError; }
    [[nodiscard]] std::shared_ptr<const CError> shareError() const noexcept { return m_pError; }
    [[nodiscard]] ErrorCode code() const noexcept { return m_pError->code(); }
    [[nodiscard]] const CErrorContext* context() const noexcept { return m_pContext.get(); }
    [[nodiscard]] std::string describe() const { return m_pError->describe(context()); }
    [[nodiscard]] const char* what() const noexcept override { return m_pError->what(); }
    // Existing legacy-only custom integer/index codecs can still throw.
    // Copy their base diagnostic and complete context when translating back
    // to a result. These adapters will disappear with the legacy contract.
    [[nodiscard]] CError diagnostic() const { return m_pError->withContextChain(m_pContext); }
};
} // namespace serialization
using CLegacyException = serialization::CLegacyException;
#endif
} // namespace lo6rs
