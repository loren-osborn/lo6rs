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
    Hash programmatic_, human_;
    std::vector<std::int32_t> order_;

public:
    enum class Publication { new_identity, reinstate };

    std::optional<std::int32_t> canonical_slot(std::string_view name) const {
        auto i = human_.find(name);
        if (i == human_.end())
            return std::nullopt;
        return i->second;
    }
    bool contains_alias(std::string_view name) const {
        return programmatic_.contains(name);
    }
    std::int32_t find(std::string_view name, bool human) const {
        const auto& domain = human ? human_ : programmatic_;
        auto i = domain.find(name);
        if (i == domain.end())
            throw std::out_of_range("unknown resource name");
        return i->second;
    }
    const std::vector<std::int32_t>& order() const noexcept {
        return order_;
    }
    /// Publish a staged entry, preserving the old directory if allocation or sorting fails.
    template <class Before>
    void publish(const Name& name, std::int32_t id, Publication publication, Before before) {
        bool alias_inserted = false, canonical_inserted = false;
        try {
            alias_inserted = programmatic_.emplace(name.programmatic, id).second;
            if (!alias_inserted)
                throw std::invalid_argument("duplicate resource name");
            if (publication == Publication::new_identity) {
                canonical_inserted = human_.emplace(name.human, id).second;
                if (!canonical_inserted)
                    throw std::invalid_argument("duplicate resource name");
            }
            auto position = std::lower_bound(order_.begin(), order_.end(), id, before);
            order_.insert(position, id);
        } catch (...) {
            if (alias_inserted)
                programmatic_.erase(name.programmatic);
            if (canonical_inserted)
                human_.erase(name.human);
            throw;
        }
    }
    /// Retire live metadata without losing the canonical name's reserved slot.
    void retire(const Name& name, std::int32_t id) {
        programmatic_.erase(name.programmatic);
        order_.erase(std::find(order_.begin(), order_.end(), id));
    }
};
} // namespace lo6rs::resources::catalog_detail
