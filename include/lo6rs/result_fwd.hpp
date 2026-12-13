/** @file
 * @brief Result declarations independent of diagnostic definitions.
 */
#pragma once
#include <concepts>

namespace lo6rs {
namespace serialization {
struct CError;
}
using CError = serialization::CError;

template <class T, class Err = CError>
    requires std::derived_from<Err, CError>
struct CValueOrError;

template <class T, class Err = CError>
    requires std::derived_from<Err, CError>
using CResult = CValueOrError<T, Err>;
} // namespace lo6rs
