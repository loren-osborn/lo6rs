/** @file
 * @brief Compile Binary representation choices and physical/dependency section order.
 */
#pragma once
#include <lo6rs/binary/configuration.hpp>

namespace lo6rs::serialization::binary_detail {
inline std::shared_ptr<const CStreamIndexCodec> index_component(BinaryIndexEncoding mode) {
    switch (mode) {
    case BinaryIndexEncoding::FIXED32:
        return little_endian_index32();
    case BinaryIndexEncoding::VARUINT:
        return varuint_index();
    }
    throw CError("invalid binary index encoding");
}
inline std::shared_ptr<const CStreamStringCodec> string_component(StringRepresentation mode) {
    switch (mode) {
    case StringRepresentation::LENGTH32:
        return length_prefixed_string(little_endian_index32());
    case StringRepresentation::LENGTH_VARUINT:
        return length_prefixed_string(varuint_index());
    case StringRepresentation::TERMINATED:
        return terminated_string();
    case StringRepresentation::DICTIONARY:
        return dictionary_string();
    }
    throw CError("invalid binary string representation");
}
inline CStreamValueConfiguration value_configuration(const CBinaryConfiguration& f) {
    if (f.m_valueComponents)
        return *f.m_valueComponents;
    CStreamValueConfiguration c;
    c.m_pStrings = string_component(f.m_strings);
    for (std::size_t i = 1; i < c.m_roles.size(); ++i)
        c.m_roles[i] = string_component(f.representation(static_cast<StreamStringRole>(i)));
    c.m_pIntegers = f.m_integers == BinaryIntegerEncoding::ZIGZAG_VARUINT ? zigzag_integer()
                                                                          : little_endian_integer();
    return c;
}
struct CSectionLayout {
    CStreamSectionPlan m_plan;
    memory::Vector<std::size_t> m_slots;
    memory::Vector<std::string> m_extraNames;
};
inline CSectionLayout section_layout(const CBinaryConfiguration& f,
                                     const CCompiledStreamValues& values) {
    memory::Vector<CStreamSectionSpec> specs;
    memory::Vector<std::size_t> slots;
    memory::Vector<std::string> extra_names;
    auto add_dependencies = [&](CStreamSectionSpec& spec, StreamStringRole role) {
        for (auto& name : values.dependencies(role))
            if (std::find(spec.m_readDependencies.begin(), spec.m_readDependencies.end(), name) ==
                spec.m_readDependencies.end())
                spec.m_readDependencies.push_back(name);
    };
    for (auto section : f.m_sections) {
        switch (section) {
        case BinarySection::STRINGS:
            specs.push_back({"strings", {}});
            slots.push_back(0);
            break;
        case BinarySection::CLASSES: {
            CStreamSectionSpec entry{"classes", {}};
            if (!f.m_pClassStringComponent) {
                if (f.usesStringDictionary())
                    entry.m_readDependencies.push_back("strings");
                add_dependencies(entry, StreamStringRole::CLASS_NAME);
                add_dependencies(entry, StreamStringRole::SCHEMA);
            }
            specs.push_back(std::move(entry));
            slots.push_back(1);
            break;
        }
        case BinarySection::OBJECTS: {
            CStreamSectionSpec entry{"objects", {}};
            if (f.usesStringDictionary())
                entry.m_readDependencies.push_back("strings");
            if (f.m_schemas == BinarySchemaSource::EMBEDDED || f.m_pClassDescriptionDigest)
                entry.m_readDependencies.push_back("classes");
            for (std::size_t i = 0; i < 5; ++i)
                add_dependencies(entry, static_cast<StreamStringRole>(i));
            specs.push_back(std::move(entry));
            slots.push_back(2);
            break;
        }
        default:
            throw CError("invalid binary section");
        }
    }
    if (f.m_extraSections.size() > UINT32_MAX)
        throw CError("too many configured stream sections");
    for (const auto& section : f.m_extraSections) {
        if (!section)
            throw CError("missing stream section component");
        require_stream_representation(section->representation(), StreamDocumentKind::BINARY);
        auto spec = section->specification();
        if (spec.m_name == "strings" || spec.m_name == "classes" || spec.m_name == "objects")
            throw CError("reserved binary section name");
        // Object reconstruction is not a section-state service. Do not accept
        // dependencies on reconstructed objects that would run too early.
        if (std::find(spec.m_readDependencies.begin(), spec.m_readDependencies.end(), "objects") !=
            spec.m_readDependencies.end())
            throw CError("custom section cannot depend on reconstructed objects");
        slots.push_back(3 + extra_names.size());
        extra_names.push_back(spec.m_name);
        specs.push_back(std::move(spec));
    }
    // Native object resource references depend on the corresponding indexed sections.
    memory::UnorderedSet<std::string> indexed_catalogs;
    for (std::size_t i = 0; i < f.m_extraSections.size(); ++i) {
        const auto catalog = f.m_extraSections[i]->indexedResourceCatalog();
        if (catalog.empty())
            continue;
        if (!indexed_catalogs.emplace(catalog).second)
            throw CError("duplicate indexed resource catalog");
        if (f.m_revision <= 3)
            throw CError("indexed resource references require a distinct revision greater than 3");
        auto object = std::find_if(specs.begin(), specs.end(),
                                   [](const auto& spec) { return spec.m_name == "objects"; });
        if (object == specs.end())
            throw CError("indexed resource catalog requires object section");
        if (std::find(object->m_readDependencies.begin(), object->m_readDependencies.end(),
                      extra_names[i]) == object->m_readDependencies.end())
            object->m_readDependencies.push_back(extra_names[i]);
    }
    // Validate name uniqueness and dependency graph before applying ordering.
    (void)CStreamSectionPlan(specs);
    if (!f.m_sectionOrder.empty()) {
        if (f.m_sectionOrder.size() != specs.size())
            throw CError("incomplete stream section order");
        memory::Vector<CStreamSectionSpec> ordered;
        memory::Vector<std::size_t> ordered_slots;
        for (const auto& name : f.m_sectionOrder) {
            auto found = std::find_if(specs.begin(), specs.end(),
                                      [&](const auto& spec) { return spec.m_name == name; });
            if (found == specs.end())
                throw CError("unknown stream section in physical order");
            ordered.push_back(*found);
            ordered_slots.push_back(slots[static_cast<std::size_t>(found - specs.begin())]);
        }
        specs = std::move(ordered);
        slots = std::move(ordered_slots);
    }
    return {CStreamSectionPlan(std::move(specs)), std::move(slots), std::move(extra_names)};
}
inline std::size_t slot(BinarySection s) {
    switch (s) {
    case BinarySection::STRINGS:
        return 0;
    case BinarySection::CLASSES:
        return 1;
    case BinarySection::OBJECTS:
        return 2;
    }
    throw CError("invalid binary section");
}
inline void validate(const CBinaryConfiguration& f) {
    std::array<bool, 3> have{};
    for (auto s : f.m_sections) {
        auto i = slot(s);
        if (have[i])
            throw CError("duplicate binary section");
        have[i] = true;
    }
    if (!have[2] || have[0] != f.usesStringDictionary() ||
        have[1] !=
            (f.m_schemas == BinarySchemaSource::EMBEDDED || bool(f.m_pClassDescriptionDigest)))
        throw CError("binary configuration has missing or unused sections");
    if ((!f.m_magic.empty() && f.m_magic.size() != 4) ||
        (f.m_magic.empty() && f.m_sections.size() != 1))
        throw CError("binary dictionaries require a four-byte magic and section header");
    if (f.m_magic.empty() &&
        (!f.m_extraSections.empty() || !f.m_sectionOrder.empty() || f.m_pHeaderComponent))
        throw CError("bare binary cannot contain additional sections");
    if (!f.m_magic.empty() &&
        (f.customComponents() || !f.m_extraSections.empty() || !f.m_sectionOrder.empty()) &&
        f.m_revision <= 1)
        throw CError("custom binary components require a distinct sectioned format revision");
    if (bool(f.m_externalStrings) != bool(f.m_pStringDictionaryDigest) ||
        (f.m_externalStrings && (f.m_magic.empty() || f.m_revision <= 1 || !have[0] ||
                                 f.m_pStringDictionaryDigest->identity().empty())))
        throw CError("external string dictionary requires a versioned string section and digest");
    if (bool(f.m_pStringEntryComponent) != bool(f.m_pStringCountComponent))
        throw CError("counted string dictionary requires both entry and count codecs");
    if (f.m_pStringEntryComponent) {
        if (!have[0] || f.m_externalStrings || f.m_magic.empty() || f.m_revision <= 1)
            throw CError("counted string dictionary requires a versioned embedded string section");
        const auto& entry = *f.m_pStringEntryComponent;
        const auto& count = *f.m_pStringCountComponent;
        require_stream_representation(entry.representation(), StreamDocumentKind::BINARY);
        require_stream_representation(count.representation(), StreamDocumentKind::BINARY);
        require_stream_boundary(entry.boundaryContract(),
                                StreamBoundaryContext::CONSECUTIVE_VALUES);
        require_stream_index_boundary(count.boundaryContract());
        if (entry.boundaryContract().m_kind == StreamBoundaryKind::SCHEMA_EXTENT ||
            entry.poolRequirement() != StreamPoolRequirement::NONE ||
            !entry.sectionDependencies().empty())
            throw CError("string dictionary entry codec requires unavailable bootstrap knowledge");
    }
    if (bool(f.m_pClassStringComponent) != bool(f.m_pClassIndexComponent))
        throw CError("independent class dictionary requires both string and index codecs");
    if (f.m_pClassStringComponent) {
        if (!have[1] || f.m_externalClasses || f.m_schemas != BinarySchemaSource::EMBEDDED ||
            f.m_magic.empty() || f.m_revision <= 1)
            throw CError(
                "independent class dictionary requires a versioned embedded class section");
        const auto& entry = *f.m_pClassStringComponent;
        const auto& index = *f.m_pClassIndexComponent;
        require_stream_representation(entry.representation(), StreamDocumentKind::BINARY);
        require_stream_representation(index.representation(), StreamDocumentKind::BINARY);
        require_stream_boundary(entry.boundaryContract(),
                                StreamBoundaryContext::CONSECUTIVE_VALUES);
        require_stream_index_boundary(index.boundaryContract());
        if (entry.boundaryContract().m_kind == StreamBoundaryKind::SCHEMA_EXTENT ||
            entry.poolRequirement() != StreamPoolRequirement::NONE ||
            !entry.sectionDependencies().empty())
            throw CError("class dictionary string codec requires unavailable bootstrap knowledge");
    }
    if (f.m_externalClasses &&
        (!f.m_pClassDictionaryDigest || f.m_schemas != BinarySchemaSource::EMBEDDED))
        throw CError(
            "external indexed class dictionary requires global digest and indexed classes");
    if (f.m_pClassDictionaryDigest &&
        (f.m_magic.empty() || f.m_revision <= 1 || f.m_schemas != BinarySchemaSource::EMBEDDED ||
         f.m_pClassDictionaryDigest->identity().empty()))
        throw CError("class dictionary digest requires versioned indexed classes");
    if (f.m_pClassDescriptionDigest &&
        (f.m_magic.empty() || f.m_revision <= 1 || f.m_pClassDescriptionDigest->identity().empty()))
        throw CError("class description digest requires a versioned sectioned format");
    if (f.m_pDynamicVocabularyDigest &&
        (f.m_magic.empty() || f.m_revision <= 2 || f.m_schemas != BinarySchemaSource::EMBEDDED ||
         f.m_pDynamicVocabularyDigest->identity().empty()))
        throw CError(
            "dynamic vocabulary digest requires revision greater than 2 and indexed classes");
    if (f.m_schemas == BinarySchemaSource::VERSIONED_EXTERNAL &&
        (f.m_classVersions.empty() == !f.m_classVersion))
        throw CError("versioned binary schema requires exactly one version map or provider");
    if (f.m_schemas != BinarySchemaSource::VERSIONED_EXTERNAL &&
        (!f.m_classVersions.empty() || f.m_classVersion))
        throw CError("unused external class-version configuration");
    if (f.m_schemas != BinarySchemaSource::EMBEDDED &&
        f.m_evolution != BinarySchemaEvolution::EXACT)
        throw CError("external schema requires exact positional layout");
    for (auto mode :
         {f.m_strings, f.representation(BinaryStringRole::CLASS_NAME),
          f.representation(BinaryStringRole::SCHEMA), f.representation(BinaryStringRole::ENUM_NAME),
          f.representation(BinaryStringRole::RESOURCE_NAME)}) {
        switch (mode) {
        case StringRepresentation::LENGTH32:
        case StringRepresentation::LENGTH_VARUINT:
        case StringRepresentation::TERMINATED:
        case StringRepresentation::DICTIONARY:
            break;
        default:
            throw CError("invalid string representation");
        }
    }
    if (f.m_stringOffsets != BinaryOffsetEncoding::FIXED32 &&
        f.m_stringOffsets != BinaryOffsetEncoding::FIXED64)
        throw CError("invalid string offset encoding");
    switch (f.m_schemas) {
    case BinarySchemaSource::EXTERNAL:
    case BinarySchemaSource::VERSIONED_EXTERNAL:
    case BinarySchemaSource::EMBEDDED:
        break;
    default:
        throw CError("invalid schema source");
    }
    auto valid_index = [](BinaryIndexEncoding e) {
        return e == BinaryIndexEncoding::FIXED32 || e == BinaryIndexEncoding::VARUINT;
    };
    if (!valid_index(f.m_indices) || !valid_index(f.m_collectionCounts))
        throw CError("invalid index or collection count encoding");
    if (f.m_integers != BinaryIntegerEncoding::FIXED_LITTLE_ENDIAN &&
        f.m_integers != BinaryIntegerEncoding::ZIGZAG_VARUINT)
        throw CError("invalid integer encoding");
    if (f.m_references != BinaryReferenceEncoding::LEGACY_STRING &&
        f.m_references != BinaryReferenceEncoding::NUMERIC)
        throw CError("invalid reference encoding");
    if (f.m_framing != BinaryFieldFraming::POSITIONAL &&
        f.m_framing != BinaryFieldFraming::LENGTH_PREFIXED)
        throw CError("invalid field framing");
    if (f.m_evolution != BinarySchemaEvolution::EXACT &&
        f.m_evolution != BinarySchemaEvolution::COMPATIBLE)
        throw CError("invalid schema evolution policy");
}
} // namespace lo6rs::serialization::binary_detail
