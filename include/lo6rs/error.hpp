/** @file
 * @brief Structured operation failure diagnostics.
 */
#pragma once
#include <stdexcept>
#include <string>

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
    BINARY_VERSION_MISMATCH
};
namespace serialization {
/// Diagnostic value. The runtime_error base is transitional, preserving existing catches.
/// Constructing and returning this value does not require compiler exception support.
struct CError : std::runtime_error {
private:
    ErrorCode m_code = ErrorCode::UNSPECIFIED;

public:
    using std::runtime_error::runtime_error;
    CError(ErrorCode code, const char* message_ptr)
        : std::runtime_error(message_ptr), m_code(code) {}
    CError(ErrorCode code, const std::string& message)
        : std::runtime_error(message), m_code(code) {}
    ErrorCode code() const noexcept {
        return m_code;
    }
};
} // namespace serialization
using CError = serialization::CError;
} // namespace lo6rs
