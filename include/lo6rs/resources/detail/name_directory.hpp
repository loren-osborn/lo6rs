/** @file
 * @brief Transactional live names, canonical tombstones and ordered catalog IDs.
 */
#pragma once
#include <lo6rs/resources/policies.hpp>
#include <optional>
#include <vector>

namespace lo6rs::resources::catalog_detail {
/// The human name owns the persistent slot; the programmatic name is a live alias.
class CNameDirectory {
    using Hash = memory::UnorderedMap<memory::String, std::int32_t, CStringHash, std::equal_to<>>;
    Hash m_programmatic, m_human;
    std::vector<std::int32_t> m_order;

public:
    enum class Publication { NEW_IDENTITY, REINSTATE };

    std::optional<std::int32_t> canonicalSlot(std::string_view name) const {
        auto i = m_human.find(name);
        if (i == m_human.end())
            return std::nullopt;
        return i->second;
    }
    bool containsAlias(std::string_view name) const {
        return m_programmatic.contains(name);
    }
    CResult<std::int32_t> findImpl(std::string_view name, bool human_bool,
                                   CCallStackDebugContext& ctx) const {
        const auto& domain = human_bool ? m_human : m_programmatic;
        auto i = domain.find(name);
        if (i == domain.end())
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "unknown resource name"));
        return i->second;
    }
    std::int32_t find(std::string_view name, bool human_bool) const {
        CCallStackDebugContext ctx;
        auto result = findImpl(name, human_bool, ctx);
        if (result.encounteredError())
            throw std::out_of_range(result.describeError());
        return result.value();
    }
    const std::vector<std::int32_t>& order() const noexcept {
        return m_order;
    }
    /// Publish a staged entry, preserving the old directory if allocation or sorting fails.
    template <class Before>
    void publish(const CName& name, std::int32_t id, Publication publication, Before before) {
        bool alias_inserted_bool = false, canonical_inserted_bool = false;
        try {
            alias_inserted_bool = m_programmatic.emplace(name.m_programmatic, id).second;
            if (!alias_inserted_bool)
                throw std::invalid_argument("duplicate resource name");
            if (publication == Publication::NEW_IDENTITY) {
                canonical_inserted_bool = m_human.emplace(name.m_human, id).second;
                if (!canonical_inserted_bool)
                    throw std::invalid_argument("duplicate resource name");
            }
            auto position = std::lower_bound(m_order.begin(), m_order.end(), id, before);
            m_order.insert(position, id);
        } catch (...) {
            if (alias_inserted_bool)
                m_programmatic.erase(name.m_programmatic);
            if (canonical_inserted_bool)
                m_human.erase(name.m_human);
            throw;
        }
    }
    /// Retire live metadata without losing the canonical name's reserved slot.
    void retire(const CName& name, std::int32_t id) {
        m_programmatic.erase(name.m_programmatic);
        m_order.erase(std::find(m_order.begin(), m_order.end(), id));
    }
};
} // namespace lo6rs::resources::catalog_detail
