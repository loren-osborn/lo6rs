/** @file
 * @brief Compile Binary representation choices and physical/dependency section order.
 */
#pragma once
#include <lo6rs/binary/configuration.hpp>

namespace lo6rs::serialization::binary_detail {
inline CResult<std::shared_ptr<const CStreamIndexCodec>>
index_component_impl(BinaryIndexEncoding mode, CCallStackDebugContext& ctx) {
    switch (mode) {
    case BinaryIndexEncoding::FIXED32:
        return little_endian_index32();
    case BinaryIndexEncoding::VARUINT:
        return varuint_index();
    }
    LO6RS_FAIL(ctx, CError("invalid binary index encoding"));
}
inline CResult<std::shared_ptr<const CStreamStringCodec>>
string_component_impl(StringRepresentation mode, CCallStackDebugContext& ctx) {
    switch (mode) {
    case StringRepresentation::LENGTH32:
        return stream_detail::CLengthString::createImpl(little_endian_index32(), ctx);
    case StringRepresentation::LENGTH_VARUINT:
        return stream_detail::CLengthString::createImpl(varuint_index(), ctx);
    case StringRepresentation::TERMINATED:
        return terminated_string();
    case StringRepresentation::DICTIONARY:
        return dictionary_string();
    }
    LO6RS_FAIL(ctx, CError("invalid binary string representation"));
}
inline CResult<CStreamValueConfiguration> value_configuration_impl(const CBinaryConfiguration& f,
                                                                   CCallStackDebugContext& ctx) {
    if (f.m_valueComponents)
        return *f.m_valueComponents;
    CStreamValueConfiguration c;
    const auto strings = string_component_impl(f.m_strings, ctx);
    if (strings.encounteredError())
        return CResult<CStreamValueConfiguration>::propagateFailure(strings);
    c.m_pStrings = strings.value();
    for (std::size_t i = 1; i < c.m_roles.size(); ++i) {
        const auto role =
            string_component_impl(f.representation(static_cast<StreamStringRole>(i)), ctx);
        if (role.encounteredError())
            return CResult<CStreamValueConfiguration>::propagateFailure(role);
        c.m_roles[i] = role.value();
    }
    if (f.m_integers != BinaryIntegerEncoding::FIXED_LITTLE_ENDIAN &&
        f.m_integers != BinaryIntegerEncoding::ZIGZAG_VARUINT)
        LO6RS_FAIL(ctx, CError("invalid integer encoding"));
    c.m_pIntegers = f.m_integers == BinaryIntegerEncoding::ZIGZAG_VARUINT ? zigzag_integer()
                                                                          : little_endian_integer();
    return c;
}
struct CSectionLayout {
    CStreamSectionPlan m_plan;
    memory::Vector<std::size_t> m_slots;
    memory::Vector<std::string> m_extraNames;
};
inline CResult<CSectionLayout> section_layout_impl(const CBinaryConfiguration& f,
                                                   const CCompiledStreamValues& values,
                                                   CCallStackDebugContext& ctx) {
    using Result = CResult<CSectionLayout>;
    using Status = CResult<std::monostate>;
    CCallStackDebugContext::CFrame frame(ctx, {"compile Binary section layout"});
    memory::Vector<CStreamSectionSpec> specs;
    memory::Vector<std::size_t> slots;
    memory::Vector<std::string> extra_names;
    auto add_dependencies = [&](CStreamSectionSpec& spec, StreamStringRole role) -> Status {
        const auto dependencies = values.dependenciesImpl(role, ctx);
        if (dependencies.encounteredError())
            return Status::propagateFailure(dependencies);
        for (auto& name : *dependencies.value())
            if (std::find(spec.m_readDependencies.begin(), spec.m_readDependencies.end(), name) ==
                spec.m_readDependencies.end())
                spec.m_readDependencies.push_back(name);
        return std::monostate{};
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
                if (const auto status = add_dependencies(entry, StreamStringRole::CLASS_NAME);
                    status.encounteredError())
                    return Result::propagateFailure(status);
                if (const auto status = add_dependencies(entry, StreamStringRole::SCHEMA);
                    status.encounteredError())
                    return Result::propagateFailure(status);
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
                if (const auto status = add_dependencies(entry, static_cast<StreamStringRole>(i));
                    status.encounteredError())
                    return Result::propagateFailure(status);
            specs.push_back(std::move(entry));
            slots.push_back(2);
            break;
        }
        default:
            LO6RS_FAIL(ctx, CError("invalid binary section"));
        }
    }
    if (f.m_extraSections.size() > UINT32_MAX)
        LO6RS_FAIL(ctx, CError("too many configured stream sections"));
    for (const auto& section : f.m_extraSections) {
        if (!section)
            LO6RS_FAIL(ctx, CError("missing stream section component"));
        if (const auto status = stream_detail::require_representation_impl(
                section->representation(), StreamDocumentKind::BINARY, ctx);
            status.encounteredError())
            return Result::propagateFailure(status);
        auto spec = section->specification();
        if (spec.m_name == "strings" || spec.m_name == "classes" || spec.m_name == "objects")
            LO6RS_FAIL(ctx, CError("reserved binary section name"));
        // Object reconstruction is not a section-state service. Do not accept
        // dependencies on reconstructed objects that would run too early.
        if (std::find(spec.m_readDependencies.begin(), spec.m_readDependencies.end(), "objects") !=
            spec.m_readDependencies.end())
            LO6RS_FAIL(ctx, CError("custom section cannot depend on reconstructed objects"));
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
            LO6RS_FAIL(ctx, CError("duplicate indexed resource catalog"));
        if (f.m_revision <= 3)
            LO6RS_FAIL(
                ctx,
                CError("indexed resource references require a distinct revision greater than 3"));
        auto object = std::find_if(specs.begin(), specs.end(),
                                   [](const auto& spec) { return spec.m_name == "objects"; });
        if (object == specs.end())
            LO6RS_FAIL(ctx, CError("indexed resource catalog requires object section"));
        if (std::find(object->m_readDependencies.begin(), object->m_readDependencies.end(),
                      extra_names[i]) == object->m_readDependencies.end())
            object->m_readDependencies.push_back(extra_names[i]);
    }
    // Validate name uniqueness and dependency graph before applying ordering.
    auto plan = CStreamSectionPlan::createImpl(specs, ctx);
    if (plan.encounteredError())
        return Result::propagateFailure(plan);
    if (!f.m_sectionOrder.empty()) {
        if (f.m_sectionOrder.size() != specs.size())
            LO6RS_FAIL(ctx, CError("incomplete stream section order"));
        memory::Vector<CStreamSectionSpec> ordered;
        memory::Vector<std::size_t> ordered_slots;
        for (const auto& name : f.m_sectionOrder) {
            auto found = std::find_if(specs.begin(), specs.end(),
                                      [&](const auto& spec) { return spec.m_name == name; });
            if (found == specs.end())
                LO6RS_FAIL(ctx, CError("unknown stream section in physical order"));
            ordered.push_back(*found);
            ordered_slots.push_back(slots[static_cast<std::size_t>(found - specs.begin())]);
        }
        auto reordered = CStreamSectionPlan::createImpl(std::move(ordered), ctx);
        if (reordered.encounteredError())
            return Result::propagateFailure(reordered);
        return CSectionLayout{::lo6rs::detail::take_fresh_success(std::move(reordered)),
                              std::move(ordered_slots), std::move(extra_names)};
    }
    return CSectionLayout{::lo6rs::detail::take_fresh_success(std::move(plan)), std::move(slots),
                          std::move(extra_names)};
}
inline CResult<std::size_t> slot_impl(BinarySection s, CCallStackDebugContext& ctx) {
    switch (s) {
    case BinarySection::STRINGS:
        return std::size_t{0};
    case BinarySection::CLASSES:
        return std::size_t{1};
    case BinarySection::OBJECTS:
        return std::size_t{2};
    }
    LO6RS_FAIL(ctx, CError("invalid binary section"));
}
inline CResult<std::monostate> validate_impl(const CBinaryConfiguration& f,
                                             CCallStackDebugContext& ctx) {
    using Status = CResult<std::monostate>;
    CCallStackDebugContext::CFrame frame(ctx, {"validate Binary configuration"});
    std::array<bool, 3> have{};
    for (auto s : f.m_sections) {
        const auto i = slot_impl(s, ctx);
        if (i.encounteredError())
            return Status::propagateFailure(i);
        if (have[i.value()])
            LO6RS_FAIL(ctx, CError("duplicate binary section"));
        have[i.value()] = true;
    }
    if (!have[2] || have[0] != f.usesStringDictionary() ||
        have[1] !=
            (f.m_schemas == BinarySchemaSource::EMBEDDED || bool(f.m_pClassDescriptionDigest)))
        LO6RS_FAIL(ctx, CError("binary configuration has missing or unused sections"));
    if ((!f.m_magic.empty() && f.m_magic.size() != 4) ||
        (f.m_magic.empty() && f.m_sections.size() != 1))
        LO6RS_FAIL(ctx, CError("binary dictionaries require a four-byte magic and section header"));
    if (f.m_magic.empty() &&
        (!f.m_extraSections.empty() || !f.m_sectionOrder.empty() || f.m_pHeaderComponent))
        LO6RS_FAIL(ctx, CError("bare binary cannot contain additional sections"));
    if (!f.m_magic.empty() &&
        (f.customComponents() || !f.m_extraSections.empty() || !f.m_sectionOrder.empty()) &&
        f.m_revision <= 1)
        LO6RS_FAIL(ctx,
                   CError("custom binary components require a distinct sectioned format revision"));
    if (bool(f.m_externalStrings) != bool(f.m_pStringDictionaryDigest) ||
        (f.m_externalStrings && (f.m_magic.empty() || f.m_revision <= 1 || !have[0] ||
                                 f.m_pStringDictionaryDigest->identity().empty())))
        LO6RS_FAIL(
            ctx,
            CError("external string dictionary requires a versioned string section and digest"));
    if (bool(f.m_pStringEntryComponent) != bool(f.m_pStringCountComponent))
        LO6RS_FAIL(ctx, CError("counted string dictionary requires both entry and count codecs"));
    if (f.m_pStringEntryComponent) {
        if (!have[0] || f.m_externalStrings || f.m_magic.empty() || f.m_revision <= 1)
            LO6RS_FAIL(
                ctx,
                CError("counted string dictionary requires a versioned embedded string section"));
        const auto& entry = *f.m_pStringEntryComponent;
        const auto& count = *f.m_pStringCountComponent;
        if (const auto status = stream_detail::require_representation_impl(
                entry.representation(), StreamDocumentKind::BINARY, ctx);
            status.encounteredError())
            return status;
        if (const auto status = stream_detail::require_representation_impl(
                count.representation(), StreamDocumentKind::BINARY, ctx);
            status.encounteredError())
            return status;
        if (const auto status = stream_detail::require_boundary_impl(
                entry.boundaryContract(), StreamBoundaryContext::CONSECUTIVE_VALUES, ctx);
            status.encounteredError())
            return status;
        if (const auto status =
                stream_detail::require_index_boundary_impl(count.boundaryContract(), ctx);
            status.encounteredError())
            return status;
        if (entry.boundaryContract().m_kind == StreamBoundaryKind::SCHEMA_EXTENT ||
            entry.poolRequirement() != StreamPoolRequirement::NONE ||
            !entry.sectionDependencies().empty())
            LO6RS_FAIL(
                ctx,
                CError("string dictionary entry codec requires unavailable bootstrap knowledge"));
    }
    if (bool(f.m_pClassStringComponent) != bool(f.m_pClassIndexComponent))
        LO6RS_FAIL(ctx,
                   CError("independent class dictionary requires both string and index codecs"));
    if (f.m_pClassStringComponent) {
        if (!have[1] || f.m_externalClasses || f.m_schemas != BinarySchemaSource::EMBEDDED ||
            f.m_magic.empty() || f.m_revision <= 1)
            LO6RS_FAIL(
                ctx,
                CError("independent class dictionary requires a versioned embedded class section"));
        const auto& entry = *f.m_pClassStringComponent;
        const auto& index = *f.m_pClassIndexComponent;
        if (const auto status = stream_detail::require_representation_impl(
                entry.representation(), StreamDocumentKind::BINARY, ctx);
            status.encounteredError())
            return status;
        if (const auto status = stream_detail::require_representation_impl(
                index.representation(), StreamDocumentKind::BINARY, ctx);
            status.encounteredError())
            return status;
        if (const auto status = stream_detail::require_boundary_impl(
                entry.boundaryContract(), StreamBoundaryContext::CONSECUTIVE_VALUES, ctx);
            status.encounteredError())
            return status;
        if (const auto status =
                stream_detail::require_index_boundary_impl(index.boundaryContract(), ctx);
            status.encounteredError())
            return status;
        if (entry.boundaryContract().m_kind == StreamBoundaryKind::SCHEMA_EXTENT ||
            entry.poolRequirement() != StreamPoolRequirement::NONE ||
            !entry.sectionDependencies().empty())
            LO6RS_FAIL(
                ctx,
                CError("class dictionary string codec requires unavailable bootstrap knowledge"));
    }
    if (f.m_externalClasses &&
        (!f.m_pClassDictionaryDigest || f.m_schemas != BinarySchemaSource::EMBEDDED))
        LO6RS_FAIL(
            ctx,
            CError("external indexed class dictionary requires global digest and indexed classes"));
    if (f.m_pClassDictionaryDigest &&
        (f.m_magic.empty() || f.m_revision <= 1 || f.m_schemas != BinarySchemaSource::EMBEDDED ||
         f.m_pClassDictionaryDigest->identity().empty()))
        LO6RS_FAIL(ctx, CError("class dictionary digest requires versioned indexed classes"));
    if (f.m_pClassDescriptionDigest &&
        (f.m_magic.empty() || f.m_revision <= 1 || f.m_pClassDescriptionDigest->identity().empty()))
        LO6RS_FAIL(ctx, CError("class description digest requires a versioned sectioned format"));
    if (f.m_pDynamicVocabularyDigest &&
        (f.m_magic.empty() || f.m_revision <= 2 || f.m_schemas != BinarySchemaSource::EMBEDDED ||
         f.m_pDynamicVocabularyDigest->identity().empty()))
        LO6RS_FAIL(
            ctx,
            CError(
                "dynamic vocabulary digest requires revision greater than 2 and indexed classes"));
    if (f.m_schemas == BinarySchemaSource::VERSIONED_EXTERNAL &&
        (f.m_classVersions.empty() == !f.m_classVersion))
        LO6RS_FAIL(ctx,
                   CError("versioned binary schema requires exactly one version map or provider"));
    if (f.m_schemas != BinarySchemaSource::VERSIONED_EXTERNAL &&
        (!f.m_classVersions.empty() || f.m_classVersion))
        LO6RS_FAIL(ctx, CError("unused external class-version configuration"));
    if (f.m_schemas != BinarySchemaSource::EMBEDDED &&
        f.m_evolution != BinarySchemaEvolution::EXACT)
        LO6RS_FAIL(ctx, CError("external schema requires exact positional layout"));
    for (auto mode :
         {f.m_strings, f.representation(StreamStringRole::CLASS_NAME),
          f.representation(StreamStringRole::SCHEMA), f.representation(StreamStringRole::ENUM_NAME),
          f.representation(StreamStringRole::RESOURCE_NAME)}) {
        switch (mode) {
        case StringRepresentation::LENGTH32:
        case StringRepresentation::LENGTH_VARUINT:
        case StringRepresentation::TERMINATED:
        case StringRepresentation::DICTIONARY:
            break;
        default:
            LO6RS_FAIL(ctx, CError("invalid string representation"));
        }
    }
    if (f.m_stringOffsets != BinaryOffsetEncoding::FIXED32 &&
        f.m_stringOffsets != BinaryOffsetEncoding::FIXED64)
        LO6RS_FAIL(ctx, CError("invalid string offset encoding"));
    switch (f.m_schemas) {
    case BinarySchemaSource::EXTERNAL:
    case BinarySchemaSource::VERSIONED_EXTERNAL:
    case BinarySchemaSource::EMBEDDED:
        break;
    default:
        LO6RS_FAIL(ctx, CError("invalid schema source"));
    }
    auto valid_index = [](BinaryIndexEncoding e) {
        return e == BinaryIndexEncoding::FIXED32 || e == BinaryIndexEncoding::VARUINT;
    };
    if (!valid_index(f.m_indices) || !valid_index(f.m_collectionCounts))
        LO6RS_FAIL(ctx, CError("invalid index or collection count encoding"));
    if (f.m_integers != BinaryIntegerEncoding::FIXED_LITTLE_ENDIAN &&
        f.m_integers != BinaryIntegerEncoding::ZIGZAG_VARUINT)
        LO6RS_FAIL(ctx, CError("invalid integer encoding"));
    if (f.m_references != BinaryReferenceEncoding::LEGACY_STRING &&
        f.m_references != BinaryReferenceEncoding::NUMERIC)
        LO6RS_FAIL(ctx, CError("invalid reference encoding"));
    if (f.m_framing != BinaryFieldFraming::POSITIONAL &&
        f.m_framing != BinaryFieldFraming::LENGTH_PREFIXED)
        LO6RS_FAIL(ctx, CError("invalid field framing"));
    if (f.m_evolution != BinarySchemaEvolution::EXACT &&
        f.m_evolution != BinarySchemaEvolution::COMPATIBLE)
        LO6RS_FAIL(ctx, CError("invalid schema evolution policy"));
    return std::monostate{};
}
#if LO6RS_HAS_EXCEPTIONS
// Existing compiled document construction consumes the same checked plan.
/// @exceptionsonly
inline std::shared_ptr<const CStreamIndexCodec> index_component(BinaryIndexEncoding mode) {
    CCallStackDebugContext ctx;
    return detail::legacy_result_value(index_component_impl(mode, ctx));
}
/// @exceptionsonly
inline std::shared_ptr<const CStreamStringCodec> string_component(StringRepresentation mode) {
    CCallStackDebugContext ctx;
    return detail::legacy_result_value(string_component_impl(mode, ctx));
}
/// @exceptionsonly
inline CStreamValueConfiguration value_configuration(const CBinaryConfiguration& f) {
    CCallStackDebugContext ctx;
    return detail::legacy_result_value(value_configuration_impl(f, ctx));
}
/// @exceptionsonly
inline CSectionLayout section_layout(const CBinaryConfiguration& f,
                                     const CCompiledStreamValues& values) {
    CCallStackDebugContext ctx;
    return detail::legacy_result_value(section_layout_impl(f, values, ctx));
}
/// @exceptionsonly
inline std::size_t slot(BinarySection section) {
    CCallStackDebugContext ctx;
    return detail::legacy_result_value(slot_impl(section, ctx));
}
/// @exceptionsonly
inline void validate(const CBinaryConfiguration& f) {
    CCallStackDebugContext ctx;
    (void)detail::legacy_result_value(validate_impl(f, ctx));
}
#endif
} // namespace lo6rs::serialization::binary_detail
