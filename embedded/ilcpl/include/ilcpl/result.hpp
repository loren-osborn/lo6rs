#pragma once

#include <ilcpl/conversions.hpp>
#include <exception>
#include <optional>
#include <string>
#include <utility>
#include <variant>

namespace ilcpl {
enum class InvocationError {
    NONE,
    WRONG_ARITY,
    ARGUMENT_CONVERSION,
    NATIVE_EXCEPTION,
    NO_VIABLE_OVERLOAD,
    AMBIGUOUS_OVERLOAD,
    INVALID_RECEIVER,
    HANDLE_EXHAUSTED,
    UNKNOWN_MEMBER,
    READ_ONLY_MEMBER,
    INVALID_CALLABLE,
    SCRIPT_EXCEPTION,
    RETURN_CONVERSION,
    MISSING_RESULT,
    UNEXPECTED_RESULT,
    MISSING_OBJECT_REGISTRY,
    INVALID_RETURN_LIFETIME
};

/// An invocation diagnostic independent of reflection and of the engine's lifetime.
/// The optional message uses ordinary owned storage, independent of the call arena.
class CError {
    InvocationError m_code;
    std::optional<std::size_t> m_argumentIndex;
    ConversionError m_conversionError;
    std::optional<std::string> m_message;

public:
    explicit CError(InvocationError code, std::optional<std::size_t> index = {},
                    ConversionError conversion = ConversionError::NONE,
                    std::optional<std::string> message = {})
        : m_code(code), m_argumentIndex(index), m_conversionError(conversion),
          m_message(std::move(message)) {}
    [[nodiscard]] InvocationError code() const noexcept {
        return m_code;
    }
    [[nodiscard]] std::optional<std::size_t> argumentIndex() const noexcept {
        return m_argumentIndex;
    }
    [[nodiscard]] ConversionError conversionError() const noexcept {
        return m_conversionError;
    }
    [[nodiscard]] const std::optional<std::string>& message() const noexcept {
        return m_message;
    }
};

/// Read-only outcome. Inspect getValue()/getError() or check before calling value().
template <class T> class [[nodiscard]] CValueOrError {
    std::variant<T, CError> m_state;
    explicit CValueOrError(std::in_place_index_t<1>, CError error)
        : m_state(std::in_place_index<1>, std::move(error)) {}

public:
    explicit CValueOrError(T value) : m_state(std::in_place_index<0>, std::move(value)) {}
    static CValueOrError failure(CError error) {
        return CValueOrError(std::in_place_index<1>, std::move(error));
    }
    CValueOrError(const CValueOrError&) = default;
    CValueOrError(CValueOrError&&) = default;
    CValueOrError& operator=(const CValueOrError&) = delete;
    CValueOrError& operator=(CValueOrError&&) = delete;
    [[nodiscard]] bool hasValue() const noexcept {
        return m_state.index() == 0;
    }
    [[nodiscard]] bool encounteredError() const noexcept {
        return !hasValue();
    }
    [[nodiscard]] const T* getValue() const noexcept {
        return std::get_if<0>(&m_state);
    }
    [[nodiscard]] const CError* getError() const noexcept {
        return std::get_if<1>(&m_state);
    }
    [[nodiscard]] const T& value() const& noexcept {
        if (const auto* ptr = getValue())
            return *ptr;
        std::terminate();
    }
    const T& value() const&& = delete;
};

namespace detail {
/// Only foreign/native callback boundaries use this translation. The recovery
/// operation runs outside the protected expression and is never retried.
template <class Action, class Failure>
auto invoke_guarded(Action action, [[maybe_unused]] Failure failure) -> decltype(action()) {
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    try {
        return action();
    } catch (...) {
        return failure();
    }
#else
    return action();
#endif
}
} // namespace detail
} // namespace ilcpl
