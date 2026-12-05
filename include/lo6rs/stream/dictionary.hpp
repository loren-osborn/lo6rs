/** @file
 * @brief Encounter-ordered stream dictionary identity allocation.
 */
#pragma once
#include <lo6rs/formats/contracts.hpp>
#include <lo6rs/memory.hpp>
#include <optional>

namespace lo6rs::serialization {
/// Assign encounter-ordered IDs independently of entry encoding or document layout.
/// append rejects duplicate keys and an exhausted caller-supplied limit.
template <class Key, class Hash = std::hash<Key>, class Equal = std::equal_to<Key>>
class CStreamDictionary {
    memory::UnorderedMap<Key, std::size_t, Hash, Equal> ids_;

public:
    template <class Lookup> std::optional<std::size_t> find(const Lookup& key) const {
        auto i = ids_.find(key);
        return i == ids_.end() ? std::nullopt : std::optional<std::size_t>(i->second);
    }
    std::size_t append(Key key, std::size_t limit) {
        auto id = ids_.size();
        if (id >= limit || !ids_.emplace(std::move(key), id).second)
            throw Error("duplicate or excessive stream dictionary entry");
        return id;
    }
};
} // namespace lo6rs::serialization
