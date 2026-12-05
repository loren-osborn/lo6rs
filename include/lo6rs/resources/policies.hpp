/** @file
 * @brief Resource dependency declarations, sentinels and ordering policies.
 */
#pragma once
#include <lo6rs/metadata_contract.hpp>
#include <algorithm>
#include <concepts>
#include <cstdint>
#include <functional>
#include <limits>

namespace lo6rs::resources {
// Catalog policy is defined by a tag, independently of its payload type.
template <class... Tags> struct CDependencies {};
enum class SameList { PROHIBITED, CYCLIC };
template <class Tag>
constexpr SameList same_list_policy = [] {
    if constexpr (requires { Tag::SAME_LIST; })
        return Tag::SAME_LIST;
    else
        return SameList::PROHIBITED;
}();
template <class T, class... U> constexpr bool contains_dependency(CDependencies<U...>) {
    return (std::same_as<T, U> || ...);
}
template <class From, class To>
constexpr bool dependency_allowed = [] {
    if constexpr (std::same_as<From, void>)
        return true;
    else if constexpr (std::same_as<From, To>)
        return same_list_policy<From> != SameList::PROHIBITED;
    else
        return contains_dependency<To>(typename From::dependencies{});
}();
inline constexpr auto DELETED_REFCOUNT = std::numeric_limits<std::uint32_t>::max();
inline constexpr std::int32_t NULL_RESOURCE_INDEX = -1;
struct CAsciibetical {
    bool operator()(const CName& a, const CName& b) const noexcept {
        return std::lexicographical_compare(a.m_human.begin(), a.m_human.end(), b.m_human.begin(),
                                            b.m_human.end(),
                                            [](unsigned char x, unsigned char y) { return x < y; });
    }
};
struct CStringHash {
    using is_transparent = void;
    std::size_t operator()(std::string_view s) const noexcept {
        return std::hash<std::string_view>{}(s);
    }
};
} // namespace lo6rs::resources
