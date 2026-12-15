/** @file
 * @brief Bind canonical negotiated name sets to ordinary dictionary consumers.
 */
#pragma once
#include <lo6rs/stream/wire_reconciliation_session.hpp>
#include <lo6rs/binary/resource_mapping_validation.hpp>
#include <lo6rs/stream/wire_class_dictionary.hpp>

namespace lo6rs::serialization {
/// String dictionaries and live resource identity lists are sets of keys,
/// with no separate value payload. Native slot assignments are not transferred.
inline CReconciliationSnapshot::Entries
reconciliation_string_entries(const memory::Vector<std::string>& names) {
    CReconciliationSnapshot::Entries result;
    result.reserve(names.size());
    for (const auto& name : names)
        result.push_back({name, {}});
    return result;
}
namespace reconciliation_detail {
template <class Endpoint> auto nameProvider(std::shared_ptr<Endpoint> endpoint_ptr) {
    if (!endpoint_ptr)
        throw CLegacyException("missing reconciliation endpoint");
    return [endpoint_ptr = std::move(endpoint_ptr)](
               const CContext& c) -> std::optional<memory::Vector<std::string>> {
        if (!endpoint_ptr->ready())
            return std::nullopt;
        const auto& entries = endpoint_ptr->mapping();
        if (entries.size() > c.limits().m_maxCollection)
            throw CLegacyException("reconciled dictionary count exceeded");
        memory::Vector<std::string> names;
        names.reserve(entries.size());
        for (const auto& entry : entries) {
            if (!entry.m_value.empty() || entry.m_key.size() > c.limits().m_maxString)
                throw CLegacyException("invalid reconciled name entry");
            names.push_back(entry.m_key);
        }
        return names;
    };
}
} // namespace reconciliation_detail
/** Provides the agreed canonical string order only after endpoint agreement.
 * Does not change existing positional/historical dictionary configurations.
 */
template <class Endpoint>
CExternalStringDictionaryProvider
reconciled_string_dictionary_provider(std::shared_ptr<Endpoint> endpoint_ptr) {
    return reconciliation_detail::nameProvider(std::move(endpoint_ptr));
}
/** Provides the agreed live-name resource mapping. Empty names are reserved
 * for null references. No native slots are changed and no resources installed.
 */
template <class Endpoint>
ResourceMappingProvider
reconciled_resource_mapping_provider(std::shared_ptr<Endpoint> endpoint_ptr) {
    auto names = reconciliation_detail::nameProvider(std::move(endpoint_ptr));
    return [names = std::move(names)](const CContext& c) -> std::optional<ResourceMapping> {
        auto candidate = names(c);
        if (!candidate)
            return std::nullopt;
        ResourceMapping result;
        result.reserve(candidate->size());
        for (auto& name : *candidate) {
            if (name.empty())
                throw CLegacyException("empty reconciled resource identity");
            result.emplace_back(std::move(name));
        }
        return result;
    };
}
namespace reconciliation_detail {
// Versioned entry representation: counted parent identity (empty for root),
// then one ordinary stored class record with its local properties only.
inline CStoredClassDictionaryCodec classEntryCodec() {
    return {network_index32(), length_prefixed_string(network_index32())};
}
inline std::string classEntryBytes(CBinaryClassLayout entry, std::string_view parent,
                                   const CContext& limits) {
    entry.m_parent.reset();
    auto bytes = classEntryCodec().encode({std::move(entry)}, limits);
    std::stringbuf buffer;
    auto remaining = limits.limits().m_maxGraphBytes;
    detail::CLimitedOutput limited(&buffer, remaining);
    std::ostream out(&limited);
    detail::literal(out, "LCE1");
    length_prefixed_string(network_index32())->write(out, parent, limits, {});
    detail::literal(out, bytes);
    if (!out)
        throw CLegacyException("reconciled class entry byte limit exceeded");
    return std::move(buffer).str();
}
} // namespace reconciliation_detail
/** Convert parent-first layouts to canonical named entries. Parent identity,
 * not its old numerical index, is part of the value. Changing a base's local
 * properties does not change the serialized local description of descendants.
 * The original layouts must be valid; historical index order is not retained.
 */
inline CReconciliationSnapshot::Entries
reconciliation_class_entries(const memory::Vector<CBinaryClassLayout>& layouts,
                             const CContext& limits = {}) {
    (void)wire_detail::CClassCanonical{}(layouts, limits);
    CReconciliationSnapshot::Entries result;
    auto remaining = limits.limits().m_maxGraphBytes;
    for (const auto& layout : layouts) {
        const auto parent = layout.m_parent ? std::string_view(layouts[*layout.m_parent].m_name)
                                            : std::string_view{};
        auto bytes = reconciliation_detail::classEntryBytes(layout, parent, limits);
        if (layout.m_name.size() > remaining || bytes.size() > remaining - layout.m_name.size())
            throw CLegacyException("reconciled class entry inventory byte limit exceeded");
        remaining -= layout.m_name.size() + bytes.size();
        result.push_back({layout.m_name, std::move(bytes)});
    }
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
        return reconciliation_detail::less(a.m_key, b.m_key);
    });
    return result;
}
/** Reconstruct deterministic parent-first layouts from named entries. Visit
 * names in unsigned-byte lexical order, emitting each ancestor first. Detect
 * missing parents, cycles and depth violations before returning any mapping.
 * This deliberately does not install native classes or preserve historical slots.
 */
inline memory::Vector<CBinaryClassLayout>
reconciled_class_layouts(const CReconciliationSnapshot::Entries& entries,
                         const CContext& limits = {}) {
    if (entries.size() > limits.limits().m_maxCollection)
        throw CLegacyException("reconciled class count exceeded");
    struct CRecord {
        CBinaryClassLayout m_layout;
        std::string m_parent;
        std::optional<std::size_t> m_index;
        bool m_visiting = false;
    };
    std::map<std::string, CRecord, reconciliation_detail::CKeyLess> records;
    auto remaining = limits.limits().m_maxGraphBytes;
    for (const auto& entry : entries) {
        if (entry.m_key.size() > limits.limits().m_maxString || entry.m_key.size() > remaining ||
            entry.m_value.size() > remaining - entry.m_key.size())
            throw CLegacyException("reconciled class entry inventory limit exceeded");
        remaining -= entry.m_key.size() + entry.m_value.size();
        std::istringstream in(entry.m_value);
        if (detail::sized_string_read(in, 4, 4, std::string{}) != "LCE1")
            throw CLegacyException("invalid reconciled class entry header");
        auto parent = length_prefixed_string(network_index32())->read(in, limits, {});
        if (entry.m_value.size() < 8 || parent.size() > entry.m_value.size() - 8)
            throw CLegacyException("invalid reconciled class parent extent");
        auto layouts = reconciliation_detail::classEntryCodec().read(
            in, entry.m_value.size() - 8 - parent.size(), limits);
        if (layouts.size() != 1 || layouts.front().m_parent ||
            layouts.front().m_name != entry.m_key ||
            !records
                 .emplace(entry.m_key,
                          CRecord{std::move(layouts.front()), std::move(parent), {}, false})
                 .second)
            throw CLegacyException("invalid or duplicate reconciled class entry");
    }
    memory::Vector<CBinaryClassLayout> result;
    for (auto& [name, record] : records) {
        (void)name;
        std::vector<CRecord*> chain;
        auto* current_ptr = &record;
        while (!current_ptr->m_index) {
            if (current_ptr->m_visiting || chain.size() >= limits.limits().m_maxDepth)
                throw CLegacyException("reconciled class ancestry cycle or depth exceeded");
            current_ptr->m_visiting = true;
            chain.push_back(current_ptr);
            if (current_ptr->m_parent.empty())
                break;
            const auto parent = records.find(current_ptr->m_parent);
            if (parent == records.end())
                throw CLegacyException("missing reconciled class parent");
            current_ptr = &parent->second;
        }
        for (auto i = chain.rbegin(); i != chain.rend(); ++i) {
            auto& item = **i;
            if (!item.m_parent.empty())
                item.m_layout.m_parent = records.at(item.m_parent).m_index;
            item.m_index = result.size();
            result.push_back(std::move(item.m_layout));
            item.m_visiting = false;
        }
    }
    (void)wire_detail::CClassCanonical{}(result, limits);
    return result;
}
/** A typed class contract rejects invalid initial or reconstructed layouts
 * before a peer can publish agreement. Retain only numerical context limits,
 * not the caller's borrowed services or active asset transaction. Validators
 * are trusted, deterministic host policy and must not have side effects.
 */
inline CWireReconciliationContract
class_reconciliation_contract(std::string scope, std::shared_ptr<const CStreamDigest> digest_ptr,
                              CReconciliationLimits reconciliation_limits = {},
                              const CContext& context = {}) {
    CContext limits;
    limits.limits().m_maxDepth = context.limits().m_maxDepth;
    limits.limits().m_maxString = context.limits().m_maxString;
    limits.limits().m_maxCollection = context.limits().m_maxCollection;
    limits.limits().m_maxGraphBytes = context.limits().m_maxGraphBytes;
    return {std::move(scope), std::move(digest_ptr), reconciliation_limits,
            [limits](const CReconciliationSnapshot::Entries& entries) {
                (void)reconciled_class_layouts(entries, limits);
            }};
}
/// Return only agreed and semantically valid parent-first layouts.
template <class Endpoint>
CExternalClassDictionaryProvider
reconciled_class_dictionary_provider(std::shared_ptr<Endpoint> endpoint_ptr) {
    if (!endpoint_ptr)
        throw CLegacyException("missing reconciliation endpoint");
    return [endpoint_ptr = std::move(endpoint_ptr)](
               const CContext& c) -> std::optional<memory::Vector<CBinaryClassLayout>> {
        if (!endpoint_ptr->ready())
            return std::nullopt;
        return reconciled_class_layouts(endpoint_ptr->mapping(), c);
    };
}
} // namespace lo6rs::serialization
