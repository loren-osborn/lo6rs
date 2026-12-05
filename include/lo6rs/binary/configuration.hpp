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
    std::string m_magic = "LO6B";
    std::uint32_t m_revision = 1;
    memory::Vector<BinarySection> sections{BinarySection::STRINGS, BinarySection::CLASSES,
                                           BinarySection::OBJECTS};
    StringRepresentation strings = StringRepresentation::DICTIONARY;
    std::optional<StringRepresentation> m_classNames, m_schemaStrings, m_enumNames, m_resourceNames;
    BinaryOffsetEncoding m_stringOffsets = BinaryOffsetEncoding::FIXED32;
    BinaryIndexEncoding indices = BinaryIndexEncoding::VARUINT;
    BinaryIndexEncoding m_collectionCounts = BinaryIndexEncoding::VARUINT;
    BinaryIntegerEncoding integers = BinaryIntegerEncoding::FIXED_LITTLE_ENDIAN;
    BinaryReferenceEncoding references = BinaryReferenceEncoding::NUMERIC;
    BinarySchemaSource m_schemas = BinarySchemaSource::EMBEDDED;
    BinaryFieldFraming m_framing = BinaryFieldFraming::LENGTH_PREFIXED;
    BinarySchemaEvolution m_evolution = BinarySchemaEvolution::COMPATIBLE;
    // Empty magic selects an externally framed/bare positional document.
    memory::Map<std::string, std::uint32_t> m_classVersions;
    std::function<std::uint32_t(const CClassInfo&)> m_classVersion;
    std::function<std::optional<CBinaryTypeLayout>(const CType&)> m_describeType;
    // Consumer-defined representations require a distinct externally agreed revision.
    std::optional<CStreamValueConfiguration> m_valueComponents;
    std::shared_ptr<const CStreamIndexCodec> index_component, m_pCountComponent;
    std::shared_ptr<const CStreamBinaryHeaderCodec> m_pHeaderComponent;
    std::shared_ptr<const CStreamFieldCodec> m_pFieldComponent;
    std::shared_ptr<const CStreamCollectionCodec> m_pCollectionComponent;
    std::shared_ptr<const CStreamGraphEnvelopeCodec> m_pGraphEnvelope = table_graph_envelope();
    bool customComponents() const {
        return m_valueComponents.has_value() || index_component || m_pCountComponent ||
               m_pHeaderComponent || m_pFieldComponent || m_pCollectionComponent ||
               (m_pGraphEnvelope && m_pGraphEnvelope != table_graph_envelope());
    }
    memory::Vector<std::shared_ptr<const CStreamSectionComponent>> m_extraSections;
    // Empty: legacy section order followed by additional registered sections.
    // Otherwise exactly one occurrence of every enabled section name.
    memory::Vector<std::string> m_sectionOrder;
    StringRepresentation representation(BinaryStringRole role) const noexcept {
        switch (role) {
        case BinaryStringRole::CLASS_NAME:
            return m_classNames.value_or(strings);
        case BinaryStringRole::SCHEMA:
            return m_schemaStrings.value_or(strings);
        case BinaryStringRole::ENUM_NAME:
            return m_enumNames.value_or(strings);
        case BinaryStringRole::RESOURCE_NAME:
            return m_resourceNames.value_or(strings);
        default:
            return strings;
        }
    }
    bool usesStringDictionary() const noexcept {
        if (m_valueComponents || !m_extraSections.empty())
            return std::find(sections.begin(), sections.end(), BinarySection::STRINGS) !=
                   sections.end();
        return strings == StringRepresentation::DICTIONARY ||
               m_classNames == StringRepresentation::DICTIONARY ||
               m_schemaStrings == StringRepresentation::DICTIONARY ||
               m_enumNames == StringRepresentation::DICTIONARY ||
               m_resourceNames == StringRepresentation::DICTIONARY;
    }
    static CBinaryConfiguration dictionary() {
        return {};
    }
    static CBinaryConfiguration packed() {
        CBinaryConfiguration c;
        c.m_magic.clear();
        c.sections = {BinarySection::OBJECTS};
        c.strings = StringRepresentation::LENGTH32;
        c.indices = BinaryIndexEncoding::FIXED32;
        c.m_collectionCounts = BinaryIndexEncoding::FIXED32;
        c.references = BinaryReferenceEncoding::LEGACY_STRING;
        c.m_schemas = BinarySchemaSource::EXTERNAL;
        c.m_framing = BinaryFieldFraming::POSITIONAL;
        c.m_evolution = BinarySchemaEvolution::EXACT;
        return c;
    }
};
} // namespace lo6rs::serialization
