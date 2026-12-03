/** @file
 * @brief Standard-compatible type-erased value storage.
 */
#pragma once
#include <any>

namespace lo6rs::memory {
/// Type-erased value storage; currently identical to the standard-library type.
using any = std::any;
using std::any_cast;
using std::bad_any_cast;
using std::make_any;
} // namespace lo6rs::memory
