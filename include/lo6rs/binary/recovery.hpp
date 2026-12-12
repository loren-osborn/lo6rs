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
    const CRecoveryProvenance* binaryRecovery() const noexcept override {
        return this;
    }
    RecoveryDocumentKind m_kind = RecoveryDocumentKind::TREE;
    memory::Vector<std::string> m_strings;
    memory::Vector<CBinaryClassLayout> m_classes;
    bool m_bLegacyResourceNames{};
};
// Direct bodies do not own the external object identity map. An opaque
// object or reference-shaped value might hide an ID that is not resolvable
// from the bytes alone. Only reference-independent standard shapes can be
// retained in this mode until a typed reference/provenance codec exists.
inline bool direct_opaque_shape(const CBinaryTypeLayout& type, std::size_t depth) {
    if (!depth)
        return false;
    if (type.m_tag == "array" || type.m_tag == "sequence" || type.m_tag == "optional" ||
        type.m_tag == "map" || type.m_tag == "variant" || type.m_tag == "bitfield" ||
        type.m_tag == "member")
        return std::all_of(type.m_children.begin(), type.m_children.end(), [&](const auto& child) {
            return direct_opaque_shape(child, depth - 1);
        });
    return type.m_children.empty() &&
           (type.m_tag == "integer" || type.m_tag == "float" || type.m_tag == "bool" ||
            type.m_tag == "string" || type.m_tag == "localized-string" || type.m_tag == "cstring" ||
            type.m_tag == "named-enum" || type.m_tag == "resource-name" || type.m_tag == "bytes" ||
            type.m_tag == "image-v1");
}
inline bool supports_recovery(const CBinaryConfiguration& f, const CContext& c) {
    const auto d = CBinaryConfiguration::dictionary();
    return !detail::context_execution(c).m_pBinaryInlineBodies && f.m_magic == d.m_magic &&
           f.m_revision == d.m_revision && f.m_sections == d.m_sections &&
           f.m_strings == d.m_strings && !f.m_classNames && !f.m_schemaStrings && !f.m_enumNames &&
           !f.m_resourceNames && f.m_stringOffsets == d.m_stringOffsets &&
           f.m_indices == d.m_indices && f.m_collectionCounts == d.m_collectionCounts &&
           f.m_integers == d.m_integers && f.m_references == d.m_references &&
           f.m_schemas == d.m_schemas && f.m_framing == d.m_framing &&
           f.m_evolution == d.m_evolution && !f.m_describeType && !f.customComponents() &&
           f.m_extraSections.empty() && f.m_sectionOrder.empty() && !c.formatState().has_value() &&
           !dynamic_property_schema();
}
} // namespace lo6rs::serialization::binary_detail
