/** @file
 * @brief Retained dictionary evidence and conservative opaque-replay eligibility.
 */
#pragma once
#include <lo6rs/binary/configuration.hpp>
#include <lo6rs/reflection/dynamic_properties.hpp>

namespace lo6rs::serialization::binary_detail {
// The initial lossless recovery profile intentionally admits only the
// standard revision-1 framed dictionary encoding. Custom codec state requires its
// own explicit capture/replay contract before it can participate.
enum class RecoveryDocumentKind { TREE, GRAPH, DIRECT_OBJECT };
struct CRecoveryProvenance final : COpaqueStreamProvenance {
    RecoveryDocumentKind kind = RecoveryDocumentKind::TREE;
    memory::Vector<std::string> strings;
    memory::Vector<CBinaryClassLayout> classes;
    bool m_legacyResourceNames{};
};
// Direct bodies do not own the external object identity map. An opaque
// object or reference-shaped value might hide an ID that is not resolvable
// from the bytes alone. Only reference-independent standard shapes can be
// retained in this mode until a typed reference/provenance codec exists.
inline bool direct_opaque_shape(const CBinaryTypeLayout& type, std::size_t depth) {
    if (!depth)
        return false;
    if (type.tag == "array" || type.tag == "sequence" || type.tag == "optional" ||
        type.tag == "map" || type.tag == "bitfield" || type.tag == "member")
        return std::all_of(type.children.begin(), type.children.end(), [&](const auto& child) {
            return direct_opaque_shape(child, depth - 1);
        });
    return type.children.empty() &&
           (type.tag == "integer" || type.tag == "float" || type.tag == "bool" ||
            type.tag == "string" || type.tag == "cstring" || type.tag == "named-enum" ||
            type.tag == "resource-name" || type.tag == "bytes" || type.tag == "image-v1");
}
inline bool supports_recovery(const CBinaryConfiguration& f, const CContext& c) {
    const auto d = CBinaryConfiguration::dictionary();
    return f.m_magic == d.m_magic && f.m_revision == d.m_revision && f.sections == d.sections &&
           f.strings == d.strings && !f.m_classNames && !f.m_schemaStrings && !f.m_enumNames &&
           !f.m_resourceNames && f.m_stringOffsets == d.m_stringOffsets && f.indices == d.indices &&
           f.m_collectionCounts == d.m_collectionCounts && f.integers == d.integers &&
           f.references == d.references && f.m_schemas == d.m_schemas && f.m_framing == d.m_framing &&
           f.m_evolution == d.m_evolution && !f.m_describeType && !f.customComponents() &&
           f.m_extraSections.empty() && f.m_sectionOrder.empty() && !c.format_state.has_value() &&
           !dynamic_property_schema();
}
} // namespace lo6rs::serialization::binary_detail
