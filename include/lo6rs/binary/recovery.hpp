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
    bool legacy_resource_names{};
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
    return f.magic == d.magic && f.revision == d.revision && f.sections == d.sections &&
           f.strings == d.strings && !f.class_names && !f.schema_strings && !f.enum_names &&
           !f.resource_names && f.string_offsets == d.string_offsets && f.indices == d.indices &&
           f.collection_counts == d.collection_counts && f.integers == d.integers &&
           f.references == d.references && f.schemas == d.schemas && f.framing == d.framing &&
           f.evolution == d.evolution && !f.describe_type && !f.custom_components() &&
           f.extra_sections.empty() && f.section_order.empty() && !c.format_state.has_value() &&
           !dynamic_property_schema();
}
} // namespace lo6rs::serialization::binary_detail
