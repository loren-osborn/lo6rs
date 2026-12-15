/** @file
 * @brief Document-local identity allocation and lookup, independent of object construction.
 */
#pragma once
#include <lo6rs/formats/identity.hpp>
#include <lo6rs/memory.hpp>

namespace lo6rs::serialization::detail {
// Session-local opaque tokens: fold address bits, then linearly probe on
// collision. Zero is reserved for null, including after unsigned wraparound.
class CAddressIdentity32 {
    memory::UnorderedSet<std::uint32_t> m_used;

public:
    void reserve(std::uint32_t id) {
        if (!id || !m_used.insert(id).second)
            throw CLegacyException("duplicate or zero graph identity");
    }
    std::uint32_t assign(std::uint64_t address) {
        if (m_used.size() >= UINT32_MAX)
            throw CLegacyException("32-bit object identity space exhausted");
        auto id = static_cast<std::uint32_t>(address) ^ static_cast<std::uint32_t>(address >> 32);
        if (!id)
            id = 1;
        while (!m_used.insert(id).second)
            if (++id == 0)
                id = 1;
        return id;
    }
};
using GraphIndices = memory::UnorderedMap<std::string, std::size_t>;
inline std::size_t graph_index(std::string_view id, const GraphIndices& indices) {
    auto i = indices.find(std::string(id));
    if (i == indices.end())
        throw CLegacyException("invalid graph identity");
    return i->second;
}
} // namespace lo6rs::serialization::detail
