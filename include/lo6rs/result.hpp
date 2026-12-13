/** @file
 * @brief C++20 result values and optional result-to-exception convenience.
 */
#pragma once
#include <lo6rs/config.hpp>
#include <lo6rs/error.hpp>
#include <utility>
#include <variant>

namespace lo6rs {
/// Alternative 0 is success, alternative 1 is failure. Use monostate for no value.
/// Construct an explicit alternative; default construction is not a failure sentinel.
template <class T> using CResult = std::variant<T, CError>;

#if LO6RS_HAS_EXCEPTIONS
namespace serialization::detail {
// Temporary bridge for pre-existing throwing entry points. Remove these callers
// as they migrate to results; new throwing APIs must honor the opt-in macro.
template <class T> T legacy_result_value(CResult<T> result) {
    if (auto* value_ptr = std::get_if<0>(&result))
        return std::move(*value_ptr);
    if (auto* error_ptr = std::get_if<1>(&result))
        throw std::move(*error_ptr);
    throw std::logic_error("valueless LO6RS result");
}
} // namespace serialization::detail
#endif
#if LO6RS_ENABLE_EXCEPTIONS
/// Optional convenience for translating a terminal error into an exception.
template <class T> T valueOrThrow(CResult<T> result) {
    return serialization::detail::legacy_result_value(std::move(result));
}
#endif
} // namespace lo6rs
