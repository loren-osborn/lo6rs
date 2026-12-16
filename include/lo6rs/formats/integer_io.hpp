/** @file
 * @brief Legacy throwing adapters for the result-based native integer codecs.
 */
#pragma once
#include <lo6rs/formats/primitive_read.hpp>
#include <lo6rs/formats/primitive_write.hpp>

#if LO6RS_HAS_EXCEPTIONS
namespace lo6rs::serialization::detail {
/// @exceptionsonly
template <std::unsigned_integral U> void fixed_write(std::ostream& s, U u) {
    legacy_result_value(tryWriteFixed(s, u));
}
/// @exceptionsonly
template <std::unsigned_integral U> U fixed_read(std::istream& s) {
    return legacy_result_value(tryReadFixed<U>(s));
}
/// @exceptionsonly
template <std::unsigned_integral U> void var_write(std::ostream& s, U v) {
    legacy_result_value(tryWriteVarint(s, v));
}
/// @exceptionsonly
template <std::unsigned_integral U> U var_read(std::istream& s) {
    return legacy_result_value(tryReadVarint<U>(s));
}
} // namespace lo6rs::serialization::detail
#endif
