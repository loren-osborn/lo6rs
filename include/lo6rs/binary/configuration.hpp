/** @file
 * @brief User-selectable composed Binary document configuration.
 */
#pragma once
#include <lo6rs/binary/layouts.hpp>
#include <lo6rs/binary/policies.hpp>
#include <lo6rs/binary/header.hpp>
#include <lo6rs/stream/values.hpp>
#include <lo6rs/stream/collections.hpp>
#include <lo6rs/stream/graph_envelopes.hpp>
#include <lo6rs/stream/sections.hpp>

namespace lo6rs::serialization {
/// Declarative configuration; compilation validates representation and section dependencies.
struct CBinaryConfiguration {
    std::string magic = "LO6B";
    std::uint32_t revision = 1;
    memory::Vector<BinarySection> sections{BinarySection::strings, BinarySection::classes,
                                           BinarySection::objects};
    StringRepresentation strings = StringRepresentation::dictionary;
    std::optional<StringRepresentation> class_names, schema_strings, enum_names, resource_names;
    BinaryOffsetEncoding string_offsets = BinaryOffsetEncoding::fixed32;
    BinaryIndexEncoding indices = BinaryIndexEncoding::varuint;
    BinaryIndexEncoding collection_counts = BinaryIndexEncoding::varuint;
    BinaryIntegerEncoding integers = BinaryIntegerEncoding::fixed_little_endian;
    BinaryReferenceEncoding references = BinaryReferenceEncoding::numeric;
    BinarySchemaSource schemas = BinarySchemaSource::embedded;
    BinaryFieldFraming framing = BinaryFieldFraming::length_prefixed;
    BinarySchemaEvolution evolution = BinarySchemaEvolution::compatible;
    // Empty magic selects an externally framed/bare positional document.
    memory::Map<std::string, std::uint32_t> class_versions;
    std::function<std::uint32_t(const CClassInfo&)> class_version;
    std::function<std::optional<CBinaryTypeLayout>(const CType&)> describe_type;
    // Consumer-defined representations require a distinct externally agreed revision.
    std::optional<CStreamValueConfiguration> value_components;
    std::shared_ptr<const CStreamIndexCodec> index_component, count_component;
    std::shared_ptr<const CStreamBinaryHeaderCodec> header_component;
    std::shared_ptr<const CStreamFieldCodec> field_component;
    std::shared_ptr<const CStreamCollectionCodec> collection_component;
    std::shared_ptr<const CStreamGraphEnvelopeCodec> graph_envelope = table_graph_envelope();
    bool custom_components() const {
        return value_components.has_value() || index_component || count_component ||
               header_component || field_component || collection_component ||
               (graph_envelope && graph_envelope != table_graph_envelope());
    }
    memory::Vector<std::shared_ptr<const CStreamSectionComponent>> extra_sections;
    // Empty: legacy section order followed by additional registered sections.
    // Otherwise exactly one occurrence of every enabled section name.
    memory::Vector<std::string> section_order;
    StringRepresentation representation(BinaryStringRole role) const noexcept {
        switch (role) {
        case BinaryStringRole::class_name:
            return class_names.value_or(strings);
        case BinaryStringRole::schema:
            return schema_strings.value_or(strings);
        case BinaryStringRole::enum_name:
            return enum_names.value_or(strings);
        case BinaryStringRole::resource_name:
            return resource_names.value_or(strings);
        default:
            return strings;
        }
    }
    bool uses_string_dictionary() const noexcept {
        if (value_components || !extra_sections.empty())
            return std::find(sections.begin(), sections.end(), BinarySection::strings) !=
                   sections.end();
        return strings == StringRepresentation::dictionary ||
               class_names == StringRepresentation::dictionary ||
               schema_strings == StringRepresentation::dictionary ||
               enum_names == StringRepresentation::dictionary ||
               resource_names == StringRepresentation::dictionary;
    }
    static CBinaryConfiguration dictionary() {
        return {};
    }
    static CBinaryConfiguration packed() {
        CBinaryConfiguration c;
        c.magic.clear();
        c.sections = {BinarySection::objects};
        c.strings = StringRepresentation::length32;
        c.indices = BinaryIndexEncoding::fixed32;
        c.collection_counts = BinaryIndexEncoding::fixed32;
        c.references = BinaryReferenceEncoding::legacy_string;
        c.schemas = BinarySchemaSource::external;
        c.framing = BinaryFieldFraming::positional;
        c.evolution = BinarySchemaEvolution::exact;
        return c;
    }
};
} // namespace lo6rs::serialization
