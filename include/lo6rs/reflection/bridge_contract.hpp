/** @file
 * @brief Native bridge policies and exceptional unknown-object factories.
 */
#pragma once
#include <lo6rs/reflection/object.hpp>

namespace lo6rs {
namespace detail {
using UnknownMaker = std::unique_ptr<CObject> (*)();
// Ordinary native definitions promise automatically generated bridges. An
// exceptional native class must explicitly supply a compatible factory, or
// declare that it is not a polymorphic deserialization target.
enum class NativeBridgeContract { automatic, custom, disabled };
inline auto& unknown_factories() {
    static memory::Vector<std::pair<ClassAccessor, UnknownMaker>> v;
    return v;
}
} // namespace detail
} // namespace lo6rs
