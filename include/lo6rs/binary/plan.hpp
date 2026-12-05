/** @file
 * @brief Compile Binary representation choices and physical/dependency section order.
 */
#pragma once
#include <lo6rs/binary/configuration.hpp>

namespace lo6rs::serialization::binary_detail {
inline std::shared_ptr<const CStreamIndexCodec> index_component(BinaryIndexEncoding mode) {
    switch (mode) {
    case BinaryIndexEncoding::fixed32:
        return little_endian_index32();
    case BinaryIndexEncoding::varuint:
        return varuint_index();
    }
    throw Error("invalid binary index encoding");
}
inline std::shared_ptr<const CStreamStringCodec> string_component(StringRepresentation mode) {
    switch (mode) {
    case StringRepresentation::length32:
        return length_prefixed_string(little_endian_index32());
    case StringRepresentation::length_varuint:
        return length_prefixed_string(varuint_index());
    case StringRepresentation::terminated:
        return terminated_string();
    case StringRepresentation::dictionary:
        return dictionary_string();
    }
    throw Error("invalid binary string representation");
}
inline CStreamValueConfiguration value_configuration(const CBinaryConfiguration& f) {
    if (f.value_components)
        return *f.value_components;
    CStreamValueConfiguration c;
    c.strings = string_component(f.strings);
    for (std::size_t i = 1; i < c.roles.size(); ++i)
        c.roles[i] = string_component(f.representation(static_cast<StreamStringRole>(i)));
    c.integers = f.integers == BinaryIntegerEncoding::zigzag_varuint ? zigzag_integer()
                                                                     : little_endian_integer();
    return c;
}
struct CSectionLayout {
    CStreamSectionPlan plan;
    memory::Vector<std::size_t> slots;
    memory::Vector<std::string> extra_names;
};
inline CSectionLayout section_layout(const CBinaryConfiguration& f,
                                    const CCompiledStreamValues& values) {
    memory::Vector<CStreamSectionSpec> specs;
    memory::Vector<std::size_t> slots;
    memory::Vector<std::string> extra_names;
    auto add_dependencies = [&](CStreamSectionSpec& spec, StreamStringRole role) {
        for (auto& name : values.dependencies(role))
            if (std::find(spec.read_dependencies.begin(), spec.read_dependencies.end(), name) ==
                spec.read_dependencies.end())
                spec.read_dependencies.push_back(name);
    };
    for (auto section : f.sections) {
        switch (section) {
        case BinarySection::strings:
            specs.push_back({"strings", {}});
            slots.push_back(0);
            break;
        case BinarySection::classes: {
            CStreamSectionSpec entry{"classes", {}};
            if (f.uses_string_dictionary())
                entry.read_dependencies.push_back("strings");
            add_dependencies(entry, StreamStringRole::class_name);
            add_dependencies(entry, StreamStringRole::schema);
            specs.push_back(std::move(entry));
            slots.push_back(1);
            break;
        }
        case BinarySection::objects: {
            CStreamSectionSpec entry{"objects", {}};
            if (f.uses_string_dictionary())
                entry.read_dependencies.push_back("strings");
            if (f.schemas == BinarySchemaSource::embedded)
                entry.read_dependencies.push_back("classes");
            for (std::size_t i = 0; i < 5; ++i)
                add_dependencies(entry, static_cast<StreamStringRole>(i));
            specs.push_back(std::move(entry));
            slots.push_back(2);
            break;
        }
        default:
            throw Error("invalid binary section");
        }
    }
    if (f.extra_sections.size() > UINT32_MAX)
        throw Error("too many configured stream sections");
    for (const auto& section : f.extra_sections) {
        if (!section)
            throw Error("missing stream section component");
        require_stream_representation(section->representation(), StreamDocumentKind::binary);
        auto spec = section->specification();
        if (spec.name == "strings" || spec.name == "classes" || spec.name == "objects")
            throw Error("reserved binary section name");
        // Object reconstruction is not a section-state service. Do not accept
        // dependencies on reconstructed objects that would run too early.
        if (std::find(spec.read_dependencies.begin(), spec.read_dependencies.end(), "objects") !=
            spec.read_dependencies.end())
            throw Error("custom section cannot depend on reconstructed objects");
        slots.push_back(3 + extra_names.size());
        extra_names.push_back(spec.name);
        specs.push_back(std::move(spec));
    }
    // Validate name uniqueness and dependency graph before applying ordering.
    (void)CStreamSectionPlan(specs);
    if (!f.section_order.empty()) {
        if (f.section_order.size() != specs.size())
            throw Error("incomplete stream section order");
        memory::Vector<CStreamSectionSpec> ordered;
        memory::Vector<std::size_t> ordered_slots;
        for (const auto& name : f.section_order) {
            auto found = std::find_if(specs.begin(), specs.end(),
                                      [&](const auto& spec) { return spec.name == name; });
            if (found == specs.end())
                throw Error("unknown stream section in physical order");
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
    case BinarySection::strings:
        return 0;
    case BinarySection::classes:
        return 1;
    case BinarySection::objects:
        return 2;
    }
    throw Error("invalid binary section");
}
inline void validate(const CBinaryConfiguration& f) {
    std::array<bool, 3> have{};
    for (auto s : f.sections) {
        auto i = slot(s);
        if (have[i])
            throw Error("duplicate binary section");
        have[i] = true;
    }
    if (!have[2] || have[0] != f.uses_string_dictionary() ||
        have[1] != (f.schemas == BinarySchemaSource::embedded))
        throw Error("binary configuration has missing or unused sections");
    if ((!f.magic.empty() && f.magic.size() != 4) || (f.magic.empty() && f.sections.size() != 1))
        throw Error("binary dictionaries require a four-byte magic and section header");
    if (f.magic.empty() &&
        (!f.extra_sections.empty() || !f.section_order.empty() || f.header_component))
        throw Error("bare binary cannot contain additional sections");
    if (!f.magic.empty() &&
        (f.custom_components() || !f.extra_sections.empty() || !f.section_order.empty()) &&
        f.revision <= 1)
        throw Error("custom binary components require a distinct sectioned format revision");
    if (f.schemas == BinarySchemaSource::versioned_external &&
        (f.class_versions.empty() == !f.class_version))
        throw Error("versioned binary schema requires exactly one version map or provider");
    if (f.schemas != BinarySchemaSource::versioned_external &&
        (!f.class_versions.empty() || f.class_version))
        throw Error("unused external class-version configuration");
    if (f.schemas != BinarySchemaSource::embedded && f.evolution != BinarySchemaEvolution::exact)
        throw Error("external schema requires exact positional layout");
    for (auto mode :
         {f.strings, f.representation(BinaryStringRole::class_name),
          f.representation(BinaryStringRole::schema), f.representation(BinaryStringRole::enum_name),
          f.representation(BinaryStringRole::resource_name)}) {
        switch (mode) {
        case StringRepresentation::length32:
        case StringRepresentation::length_varuint:
        case StringRepresentation::terminated:
        case StringRepresentation::dictionary:
            break;
        default:
            throw Error("invalid string representation");
        }
    }
    if (f.string_offsets != BinaryOffsetEncoding::fixed32 &&
        f.string_offsets != BinaryOffsetEncoding::fixed64)
        throw Error("invalid string offset encoding");
    switch (f.schemas) {
    case BinarySchemaSource::external:
    case BinarySchemaSource::versioned_external:
    case BinarySchemaSource::embedded:
        break;
    default:
        throw Error("invalid schema source");
    }
    auto valid_index = [](BinaryIndexEncoding e) {
        return e == BinaryIndexEncoding::fixed32 || e == BinaryIndexEncoding::varuint;
    };
    if (!valid_index(f.indices) || !valid_index(f.collection_counts))
        throw Error("invalid index or collection count encoding");
    if (f.integers != BinaryIntegerEncoding::fixed_little_endian &&
        f.integers != BinaryIntegerEncoding::zigzag_varuint)
        throw Error("invalid integer encoding");
    if (f.references != BinaryReferenceEncoding::legacy_string &&
        f.references != BinaryReferenceEncoding::numeric)
        throw Error("invalid reference encoding");
    if (f.framing != BinaryFieldFraming::positional &&
        f.framing != BinaryFieldFraming::length_prefixed)
        throw Error("invalid field framing");
    if (f.evolution != BinarySchemaEvolution::exact &&
        f.evolution != BinarySchemaEvolution::compatible)
        throw Error("invalid schema evolution policy");
}
} // namespace lo6rs::serialization::binary_detail
