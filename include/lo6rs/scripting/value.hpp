/** @file
 * @brief Engine-neutral values and session-local borrowed identity tokens.
 */
#pragma once
#include <lo6rs/metadata_contract.hpp>
#include <cstddef>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace lo6rs {
class CListBase;
} // namespace lo6rs

namespace lo6rs::scripting {
/// A session-local identity; this token does not keep an object alive.
struct CObjectToken {
    std::size_t m_id{};
    bool operator==(const CObjectToken&) const = default;
};
/// A borrowed list identity and its typed positional index.
struct CListToken {
    const CListBase* m_pList{};
    std::int32_t m_index = -1;
    bool operator==(const CListToken&) const = default;
};
struct CValue;
using Array = std::vector<CValue>;
/// Common value algebra; adapters do not retain engine handles in these values.
struct CValue
    : std::variant<std::monostate, bool, double, std::string, CObjectToken, CListToken, Array> {
    using variant::variant;
    using variant::operator=;
};
struct CDescription {
    std::vector<CName> m_properties, m_methods;
};
} // namespace lo6rs::scripting
