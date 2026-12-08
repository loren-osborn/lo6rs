/** @file
 * @brief Bind canonical negotiated name sets to ordinary dictionary consumers.
 */
#pragma once
#include <lo6rs/stream/wire_reconciliation_session.hpp>
#include <lo6rs/binary/resource_mapping_validation.hpp>

namespace lo6rs::serialization {
/// String dictionaries and live resource identity lists are sets of keys,
/// with no separate value payload. Native slot assignments are not transferred.
inline CReconciliationSnapshot::Entries reconciliation_string_entries(
    const memory::Vector<std::string>& names) {
    CReconciliationSnapshot::Entries result;
    result.reserve(names.size());
    for (const auto& name : names) result.push_back({name, {}});
    return result;
}
namespace reconciliation_detail {
template<class Endpoint> auto nameProvider(std::shared_ptr<Endpoint> endpoint_ptr) {
    if (!endpoint_ptr) throw CError("missing reconciliation endpoint");
    return [endpoint_ptr = std::move(endpoint_ptr)](const CContext& c)
        -> std::optional<memory::Vector<std::string>> {
        if (!endpoint_ptr->ready()) return std::nullopt;
        const auto& entries = endpoint_ptr->mapping();
        if (entries.size() > c.m_maxCollection) throw CError("reconciled dictionary count exceeded");
        memory::Vector<std::string> names;
        names.reserve(entries.size());
        for (const auto& entry : entries) {
            if (!entry.m_value.empty() || entry.m_key.size() > c.m_maxString)
                throw CError("invalid reconciled name entry");
            names.push_back(entry.m_key);
        }
        return names;
    };
}
} // namespace reconciliation_detail
/** Provides the agreed canonical string order only after endpoint agreement.
 * Does not change existing positional/historical dictionary configurations.
 */
template<class Endpoint>
CExternalStringDictionaryProvider reconciled_string_dictionary_provider(std::shared_ptr<Endpoint> endpoint_ptr) {
    return reconciliation_detail::nameProvider(std::move(endpoint_ptr));
}
/** Provides the agreed live-name resource mapping. Empty names are reserved
 * for null references. No native slots are changed and no resources installed.
 */
template<class Endpoint>
ResourceMappingProvider reconciled_resource_mapping_provider(std::shared_ptr<Endpoint> endpoint_ptr) {
    auto names = reconciliation_detail::nameProvider(std::move(endpoint_ptr));
    return [names = std::move(names)](const CContext& c) -> std::optional<ResourceMapping> {
        auto candidate = names(c);
        if (!candidate) return std::nullopt;
        ResourceMapping result;
        result.reserve(candidate->size());
        for (auto& name : *candidate) {
            if (name.empty()) throw CError("empty reconciled resource identity");
            result.emplace_back(std::move(name));
        }
        return result;
    };
}
} // namespace lo6rs::serialization
