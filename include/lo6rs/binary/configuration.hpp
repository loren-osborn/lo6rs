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
/// Trusted host callback providing an ordered string mapping for one operation.
using CExternalStringDictionaryProvider =
    std::function<std::optional<memory::Vector<std::string>>(const CContext&)>;
/// Trusted host callback providing an ordered class mapping for one operation.
using CExternalClassDictionaryProvider =
    std::function<std::optional<memory::Vector<CBinaryClassLayout>>(const CContext&)>;
/// Declarative configuration; compilation validates representation and section dependencies.
struct CBinaryConfiguration {
    std::string m_magic = "LO6B";
    std::uint32_t m_revision = 1;
    memory::Vector<BinarySection> m_sections{BinarySection::STRINGS, BinarySection::CLASSES,
                                             BinarySection::OBJECTS};
    StringRepresentation m_strings = StringRepresentation::DICTIONARY;
    std::optional<StringRepresentation> m_classNames, m_schemaStrings, m_enumNames, m_resourceNames;
    BinaryOffsetEncoding m_stringOffsets = BinaryOffsetEncoding::FIXED32;
    BinaryIndexEncoding m_indices = BinaryIndexEncoding::VARUINT;
    BinaryIndexEncoding m_collectionCounts = BinaryIndexEncoding::VARUINT;
    BinaryIntegerEncoding m_integers = BinaryIntegerEncoding::FIXED_LITTLE_ENDIAN;
    BinaryReferenceEncoding m_references = BinaryReferenceEncoding::NUMERIC;
    BinarySchemaSource m_schemas = BinarySchemaSource::EMBEDDED;
    BinaryFieldFraming m_framing = BinaryFieldFraming::LENGTH_PREFIXED;
    BinarySchemaEvolution m_evolution = BinarySchemaEvolution::COMPATIBLE;
    // Empty magic selects an externally framed/bare positional document.
    memory::Map<std::string, std::uint32_t> m_classVersions;
    std::function<std::uint32_t(const CClassInfo&)> m_classVersion;
    std::function<std::optional<CBinaryTypeLayout>(const CType&)> m_describeType;
    /// Optional fixed ordered class dictionary, selected by the host for each operation.
    /// Uses the indexed class representation (EMBEDDED) but stores evidence, not layouts.
    CExternalClassDictionaryProvider m_externalClasses;
    /// Optional global checksum of the ordered class dictionary (revision > 1).
    /// Required when its layouts are supplied externally.
    std::shared_ptr<const CStreamDigest> m_pClassDictionaryDigest;
    /// Optional independent checksums of class descriptions including ancestry.
    std::shared_ptr<const CStreamDigest> m_pClassDescriptionDigest;
    /// Optional independent checksum of the embedded dynamic type vocabulary.
    /// Requires an explicitly agreed sectioned revision greater than 2.
    std::shared_ptr<const CStreamDigest> m_pDynamicVocabularyDigest;
    /// Per-operation ordered external string mapping; nullopt means unavailable.
    /// The provider is trusted host code and must supply all used entries.
    CExternalStringDictionaryProvider m_externalStrings;
    /// Mandatory digest for external string mappings (evidence replaces the string section).
    std::shared_ptr<const CStreamDigest> m_pStringDictionaryDigest;
    /// Optional independent counted-entry representation of the embedded string table.
    /// Both codecs must be supplied; neither may depend on the table being decoded.
    std::shared_ptr<const CStreamStringCodec> m_pStringEntryComponent;
    std::shared_ptr<const CStreamIndexCodec> m_pStringCountComponent;
    /// Optional independent codecs for embedded class metadata (including dynamic types).
    /// These do not affect indices referring to classes in object data.
    std::shared_ptr<const CStreamStringCodec> m_pClassStringComponent;
    std::shared_ptr<const CStreamIndexCodec> m_pClassIndexComponent;
    // Consumer-defined representations require a distinct externally agreed revision.
    std::optional<CStreamValueConfiguration> m_valueComponents;
    std::shared_ptr<const CStreamIndexCodec> m_pIndexComponent, m_pCountComponent;
    std::shared_ptr<const CStreamBinaryHeaderCodec> m_pHeaderComponent;
    std::shared_ptr<const CStreamFieldCodec> m_pFieldComponent;
    std::shared_ptr<const CStreamCollectionCodec> m_pCollectionComponent;
    std::shared_ptr<const CStreamGraphEnvelopeCodec> m_pGraphEnvelope = table_graph_envelope();
    bool customComponents() const {
        return m_valueComponents.has_value() || m_pIndexComponent || m_pCountComponent ||
               m_pHeaderComponent || m_pFieldComponent || m_pCollectionComponent ||
               m_pStringEntryComponent || m_pStringCountComponent || m_pClassStringComponent ||
               m_pClassIndexComponent || m_pDynamicVocabularyDigest ||
               (m_pGraphEnvelope && m_pGraphEnvelope != table_graph_envelope());
    }
    memory::Vector<std::shared_ptr<const CStreamSectionComponent>> m_extraSections;
    // Empty: legacy section order followed by additional registered sections.
    // Otherwise exactly one occurrence of every enabled section name.
    memory::Vector<std::string> m_sectionOrder;
    StringRepresentation representation(StreamStringRole role) const noexcept {
        switch (role) {
        case StreamStringRole::CLASS_NAME:
            return m_classNames.value_or(m_strings);
        case StreamStringRole::SCHEMA:
            return m_schemaStrings.value_or(m_strings);
        case StreamStringRole::ENUM_NAME:
            return m_enumNames.value_or(m_strings);
        case StreamStringRole::RESOURCE_NAME:
            return m_resourceNames.value_or(m_strings);
        default:
            return m_strings;
        }
    }
    bool usesStringDictionary() const noexcept {
        if (m_valueComponents || !m_extraSections.empty())
            return std::find(m_sections.begin(), m_sections.end(), BinarySection::STRINGS) !=
                   m_sections.end();
        return m_strings == StringRepresentation::DICTIONARY ||
               m_classNames == StringRepresentation::DICTIONARY ||
               m_schemaStrings == StringRepresentation::DICTIONARY ||
               m_enumNames == StringRepresentation::DICTIONARY ||
               m_resourceNames == StringRepresentation::DICTIONARY;
    }
    static CBinaryConfiguration dictionary() {
        return {};
    }
    /// Versioned self-describing Binary candidate, with embedded class and
    /// string dictionaries and independent schema/vocabulary mismatch checks.
    /// Does not change the legacy dictionary() profile or infer a reader plan.
    static CBinaryConfiguration selfDescribing() {
        auto c = dictionary();
        c.m_revision = 5;
        c.m_pClassDictionaryDigest = crc32_digest();
        c.m_pClassDescriptionDigest = crc32_digest();
        c.m_pDynamicVocabularyDigest = crc32_digest();
        return c;
    }
    static CBinaryConfiguration packed() {
        CBinaryConfiguration c;
        c.m_magic.clear();
        c.m_sections = {BinarySection::OBJECTS};
        c.m_strings = StringRepresentation::LENGTH32;
        c.m_indices = BinaryIndexEncoding::FIXED32;
        c.m_collectionCounts = BinaryIndexEncoding::FIXED32;
        c.m_references = BinaryReferenceEncoding::LEGACY_STRING;
        c.m_schemas = BinarySchemaSource::EXTERNAL;
        c.m_framing = BinaryFieldFraming::POSITIONAL;
        c.m_evolution = BinarySchemaEvolution::EXACT;
        return c;
    }
};
} // namespace lo6rs::serialization
