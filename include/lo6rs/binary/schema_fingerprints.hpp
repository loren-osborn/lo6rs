/** @file
 * @brief Canonical fingerprint inputs for class layouts and indexed resource mappings.
 */
#pragma once
#include <lo6rs/binary/layouts.hpp>
#include <lo6rs/stream/checksums.hpp>
#include <set>
#include <span>
#include <vector>

namespace lo6rs::serialization {
/// Bounds for canonical representation construction, independent of document transport.
struct CSchemaFingerprintLimits {
    std::size_t m_maxBytes = 64u * 1024u * 1024u;
    std::size_t m_maxDepth = 64;
};
namespace fingerprint_detail {
class CCanonicalBytes {
    std::string m_bytes;
    CSchemaFingerprintLimits m_limits;

public:
    explicit CCanonicalBytes(CSchemaFingerprintLimits limits) : m_limits(limits) {}
    void append(std::string_view bytes) {
        if (bytes.size() > m_limits.m_maxBytes - m_bytes.size())
            throw CLegacyException("canonical schema byte limit exceeded");
        m_bytes.append(bytes);
    }
    void count(std::size_t value) {
        const auto n = static_cast<std::uint64_t>(value);
        std::array<char, 8> bytes{};
        for (std::size_t i = 0; i < bytes.size(); ++i)
            bytes[i] = static_cast<char>((n >> (8 * (7 - i))) & 0xffu);
        append({bytes.data(), bytes.size()});
    }
    void text(std::string_view value) {
        count(value.size());
        append(value);
    }
    void type(const CBinaryTypeLayout& layout, std::size_t depth) {
        if (!depth || layout.m_tag.empty())
            throw CLegacyException("invalid canonical schema type or depth limit exceeded");
        text(layout.m_tag);
        count(layout.m_settings.size());
        for (const auto& setting : layout.m_settings)
            text(setting);
        count(layout.m_children.size());
        for (const auto& child : layout.m_children)
            type(child, depth - 1);
    }
    void record(std::span<const CBinaryClassLayout> classes, std::size_t index) {
        const auto& cls = classes[index];
        text(cls.m_name);
        text(cls.m_parent ? std::string_view(classes[*cls.m_parent].m_name) : std::string_view{});
        count(cls.m_properties.size());
        for (const auto& property : cls.m_properties) {
            text(property.m_name);
            type(property.m_type, m_limits.m_maxDepth);
        }
    }
    std::string finish() && {
        return std::move(m_bytes);
    }
};
inline std::vector<std::size_t> ancestry(std::span<const CBinaryClassLayout> classes,
                                         std::size_t index, CSchemaFingerprintLimits limits) {
    std::vector<std::size_t> chain;
    std::set<std::string_view> names, properties;
    for (auto current = std::optional<std::size_t>(index); current;) {
        if (chain.size() >= limits.m_maxDepth || *current >= classes.size())
            throw CLegacyException("canonical class index or inheritance depth exceeded");
        const auto& cls = classes[*current];
        if (cls.m_name.empty() || !names.insert(cls.m_name).second ||
            (cls.m_parent && *cls.m_parent >= *current))
            throw CLegacyException("invalid canonical class identity or parent");
        for (const auto& property : cls.m_properties)
            if (property.m_name.empty() || !properties.insert(property.m_name).second)
                throw CLegacyException("empty or duplicate canonical class property");
        chain.push_back(*current);
        current = cls.m_parent;
    }
    return chain;
}
inline void validate_classes(std::span<const CBinaryClassLayout> classes,
                             CSchemaFingerprintLimits limits) {
    // Every class requires at least three count prefixes, even before names.
    if (classes.size() > limits.m_maxBytes / 24)
        throw CLegacyException("canonical schema byte limit exceeded");
    std::set<std::string_view> names;
    for (std::size_t i = 0; i < classes.size(); ++i) {
        if (!names.insert(classes[i].m_name).second)
            throw CLegacyException("duplicate canonical class dictionary identity");
        (void)ancestry(classes, i, limits);
    }
}
} // namespace fingerprint_detail
/** Canonical ordered class dictionary, including parent names, ordered local
 * fields and recursive type layouts. Not a serialization format: bytes exist
 * solely as a stable v1 fingerprint input. Does not include native bindings,
 * separate dynamic-property type dictionaries, resource catalogs or values.
 */
inline std::string canonical_class_dictionary(std::span<const CBinaryClassLayout> classes,
                                              CSchemaFingerprintLimits limits = {}) {
    fingerprint_detail::validate_classes(classes, limits);
    fingerprint_detail::CCanonicalBytes out(limits);
    out.text("lo6rs.class-dictionary.v1");
    out.count(classes.size());
    for (std::size_t i = 0; i < classes.size(); ++i)
        out.record(classes, i);
    return std::move(out).finish();
}
/** Canonical description of one class including inherited fields, independent
 * of unrelated classes and their dictionary indices. The ancestry is ordered
 * root first; class identities and local property order are significant.
 */
inline std::string canonical_class_description(std::span<const CBinaryClassLayout> classes,
                                               std::size_t index,
                                               CSchemaFingerprintLimits limits = {}) {
    const auto chain = fingerprint_detail::ancestry(classes, index, limits);
    fingerprint_detail::CCanonicalBytes out(limits);
    out.text("lo6rs.class-description.v1");
    out.count(chain.size());
    for (auto i = chain.rbegin(); i != chain.rend(); ++i)
        out.record(classes, *i);
    return std::move(out).finish();
}
/** Canonical ordered dynamic-property type vocabulary. Its tag/type pairs
 * are independent of class descriptions and of actual dynamic property values.
 * The v1 fingerprint preserves declaration order, names and recursive types.
 */
inline std::string canonical_dynamic_vocabulary(std::span<const CBinaryPropertyLayout> types,
                                                CSchemaFingerprintLimits limits = {}) {
    if (types.size() > limits.m_maxBytes / 8)
        throw CLegacyException("canonical dynamic vocabulary byte limit exceeded");
    fingerprint_detail::CCanonicalBytes out(limits);
    out.text("lo6rs.dynamic-vocabulary.v1");
    out.count(types.size());
    std::set<std::string_view> tags;
    for (const auto& type : types) {
        if (type.m_name.empty() || !tags.insert(type.m_name).second)
            throw CLegacyException("empty or duplicate canonical dynamic type tag");
        out.text(type.m_name);
        out.type(type.m_type, limits.m_maxDepth);
    }
    return std::move(out).finish();
}
/** Canonical ordered string dictionary, including raw bytes and empty entries.
 * The physical dictionary encoding is deliberately excluded.
 */
inline std::string canonical_string_dictionary(std::span<const std::string> entries,
                                               CSchemaFingerprintLimits limits = {}) {
    if (entries.size() > limits.m_maxBytes / 8)
        throw CLegacyException("canonical string dictionary byte limit exceeded");
    fingerprint_detail::CCanonicalBytes out(limits);
    out.text("lo6rs.string-dictionary.v1");
    out.count(entries.size());
    std::set<std::string_view> unique;
    for (const auto& entry : entries) {
        if (!unique.insert(entry).second)
            throw CLegacyException("duplicate canonical string dictionary entry");
        out.text(entry);
    }
    return std::move(out).finish();
}
/** Canonical ordered resource-index mapping. The catalog identity and every
 * slot are significant; absent slots are distinct from present empty names.
 * Entries are agreed stable resource identities, not resource contents.
 */
inline std::string canonical_resource_mapping(std::string_view catalog,
                                              std::span<const std::optional<std::string>> entries,
                                              CSchemaFingerprintLimits limits = {}) {
    if (catalog.empty())
        throw CLegacyException("empty canonical resource catalog identity");
    fingerprint_detail::CCanonicalBytes out(limits);
    out.text("lo6rs.resource-mapping.v1");
    out.text(catalog);
    out.count(entries.size());
    for (const auto& entry : entries) {
        out.append(entry ? std::string_view("\1", 1) : std::string_view("\0", 1));
        if (entry)
            out.text(*entry);
    }
    return std::move(out).finish();
}
} // namespace lo6rs::serialization
