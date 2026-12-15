/** @file
 * @brief Title-wide dynamic property entry encoding and schema checks.
 */
#pragma once
#include <lo6rs/serialization/field_selection.hpp>
#include <lo6rs/serialization/metadata_coverage.hpp>

namespace lo6rs::serialization::detail {
inline void write_dynamic_section(std::ostream& out, const CObject& object, const CFormat& f,
                                  const CContext& c) {
    auto entries = object.dynamicProperties();
    if (entries.size() > c.limits().m_maxCollection ||
        (!entries.empty() && c.limits().m_maxCollection < 3))
        throw CLegacyException("dynamic property collection limit exceeded");
    memory::Vector<const CDynamicProperty*> sorted;
    for (auto& p : entries)
        sorted.push_back(&p);
    std::sort(sorted.begin(), sorted.end(), [](auto a, auto b) { return a->m_key < b->m_key; });
    auto entry = c.sequenceElement();
    auto item = entry.sequenceElement();
    sequence_begin(out, f, sorted.size(), c);
    std::size_t i = 0;
    for (auto property_ptr : sorted) {
        sequence_item_begin(out, f, c, i++);
        sequence_begin(out, f, 3, entry);
        sequence_item_begin(out, f, entry, 0);
        write_dispatch(static_cast<ConfiguredFormats*>(nullptr), f, out,
                       std::string(property_ptr->m_key), item);
        sequence_item_end(out, f, entry);
        sequence_item_begin(out, f, entry, 1);
        write_dispatch(static_cast<ConfiguredFormats*>(nullptr), f, out,
                       std::string(property_ptr->m_tag), item);
        sequence_item_end(out, f, entry);
        sequence_item_begin(out, f, entry, 2);
        property_ptr->m_value.type().write(out, property_ptr->m_value.address(), f, item);
        sequence_item_end(out, f, entry);
        sequence_end(out, f, entry);
        sequence_item_end(out, f, c);
    }
    sequence_end(out, f, c);
}
template <class Visit>
void read_dynamic_entries(std::istream& in, const CFormat& f, const CContext& c, Visit visit) {
    auto schema_ptr = dynamic_property_schema();
    if (!schema_ptr)
        throw CLegacyException("dynamic property mode disabled");
    auto entry = c.sequenceElement();
    auto item = entry.sequenceElement();
    auto outer = sequence_reader(in, f, c.limits().m_maxCollection, c);
    memory::UnorderedSet<memory::String> keys;
    while (outer.next()) {
        outer.beginItem();
        if (c.limits().m_maxCollection < 3)
            throw CLegacyException("dynamic property entry limit exceeded");
        auto triple = sequence_reader(in, f, 3, entry);
        auto string_item = [&] {
            if (!triple.next())
                throw CLegacyException("missing dynamic property entry item");
            triple.beginItem();
            auto value =
                read_dispatch<std::string>(static_cast<ConfiguredFormats*>(nullptr), f, in, item);
            triple.item();
            return value;
        };
        auto key = string_item();
        auto tag = string_item();
        if (key.empty() || key == DYNAMIC_SECTION_NAME || !keys.insert(memory::String(key)).second)
            throw CLegacyException("invalid or duplicate dynamic property name");
        auto type = schema_ptr->find(tag);
        if (!type)
            throw CLegacyException("unregistered dynamic property type: " + tag);
        if (!triple.next())
            throw CLegacyException("missing dynamic property value");
        triple.beginItem();
        visit(key, tag, *type->m_pType, item);
        triple.item();
        triple.finish();
        outer.item();
    }
    outer.finish();
}
inline CDynamicPropertyBag read_dynamic_section(std::istream& in, const CFormat& f,
                                                const CContext& c) {
    CDynamicPropertyBag bag;
    read_dynamic_entries(in, f, c,
                         [&](auto& key, auto& tag, const CType& type, const CContext& item) {
                             bag.add(key, tag, type.readDefault(in, f, item));
                         });
    return bag;
}
inline void check_dynamic_schema(const CClassInfo& cls, const memory::Vector<CBoundField>& fields) {
    if (!dynamic_property_schema())
        return;
    for (auto& field : fields)
        if (field.m_name == DYNAMIC_SECTION_NAME)
            throw CLegacyException("declared field uses reserved dynamic section name");
    if (declared_property_name(cls, DYNAMIC_SECTION_NAME))
        throw CLegacyException("declared property uses reserved dynamic section name");
}
} // namespace lo6rs::serialization::detail
