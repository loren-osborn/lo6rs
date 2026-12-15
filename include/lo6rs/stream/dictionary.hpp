/** @file
 * @brief Encounter-ordered stream dictionary identity allocation.
 */
#pragma once
#include <lo6rs/formats/contracts.hpp>
#include <lo6rs/failure_reporting.hpp>
#include <lo6rs/memory.hpp>
#include <optional>

namespace lo6rs::serialization {
/// Assign encounter-ordered IDs independently of entry encoding or document layout.
/// append rejects duplicate keys and an exhausted caller-supplied limit.
template <class Key, class Hash = std::hash<Key>, class Equal = std::equal_to<Key>>
class CStreamDictionary {
    memory::UnorderedMap<Key, std::size_t, Hash, Equal> m_ids;

public:
    bool empty() const noexcept {
        return m_ids.empty();
    }
    template <class Lookup> std::optional<std::size_t> find(const Lookup& key) const {
        auto i = m_ids.find(key);
        return i == m_ids.end() ? std::nullopt : std::optional<std::size_t>(i->second);
    }
    CResult<std::size_t> appendImpl(Key key, std::size_t limit,
                                    CCallStackDebugContext& context) {
        auto id = m_ids.size();
        if (id >= limit || id >= m_ids.max_size() ||
            !m_ids.emplace(std::move(key), id).second)
            LO6RS_FAIL(context, CError("duplicate or excessive stream dictionary entry"));
        return id;
    }
    [[nodiscard]] CResult<std::size_t> tryAppend(Key key, std::size_t limit) {
        CCallStackDebugContext context;
        return appendImpl(std::move(key), limit, context);
    }
#if LO6RS_HAS_EXCEPTIONS
    // Transitional caller adapter.
    std::size_t append(Key key, std::size_t limit) {
        return detail::legacy_result_value(tryAppend(std::move(key), limit));
    }
#endif
};
} // namespace lo6rs::serialization
