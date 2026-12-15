/** @file
 * @brief Structural edits to retained opaque fields; snapshots support editor undo.
 */
#pragma once
#include <lo6rs/serialization/generic_values.hpp>
#include <lo6rs/serialization/field_selection.hpp>

namespace lo6rs::serialization {
/// A detached snapshot, suitable for staging edits and undo without modifying the object.
using GenericSnapshot = std::optional<CGenericData>;
inline GenericSnapshot generic_snapshot(const CObject& object) {
    if (auto data_ptr = object.genericData())
        return *data_ptr;
    return std::nullopt;
}
inline GenericSnapshot with_generic_added(const CObject& object, std::string_view key,
                                          std::string_view value, const CFormat* initial_format_ptr,
                                          const CContext& c = {}) {
    if (key.empty() || key.size() > c.limits().m_maxString)
        throw std::invalid_argument("invalid generic property name");
    if (detail::declared_property_name(object.GetClassInfo(), key))
        throw std::invalid_argument("generic property collides with declared property");
    if (dynamic_property_schema() && key == DYNAMIC_SECTION_NAME)
        throw std::invalid_argument("reserved dynamic property section");
    for (auto& p : object.dynamicProperties())
        if (p.m_key == key)
            throw std::invalid_argument("generic property collides with dynamic property");
    auto after = generic_snapshot(object);
    if (!after) {
        if (!initial_format_ptr || !initial_format_ptr->m_bHumanReadable)
            throw CLegacyException("no configured human-readable generic format");
        detail::check_format(*initial_format_ptr);
        after.emplace();
        after->m_format = initial_format_ptr->m_id;
        after->m_opaqueContext = opaque_context_key(*initial_format_ptr, c);
        after->m_schema = detail::field_schema(detail::fields(object.GetClassInfo(), c));
        after->m_order = after->m_schema;
    }
    if (std::find(after->m_schema.begin(), after->m_schema.end(), key) != after->m_schema.end() ||
        std::find(after->m_order.begin(), after->m_order.end(), key) != after->m_order.end() ||
        std::any_of(after->m_properties.begin(), after->m_properties.end(),
                    [&](auto& p) { return p.m_key == key; }))
        throw std::invalid_argument("duplicate generic property name");
    auto& format = generic_format(after->m_format);
    require_opaque_context(*after, format, c);
    auto next = parse_generic_value(value, format, c);
    after->m_order.emplace_back(key);
    after->m_properties.emplace_back(key, std::move(next));
    return after;
}
inline GenericSnapshot with_generic_erased(const CObject& object, std::string_view key) {
    auto after = generic_snapshot(object);
    if (!after)
        throw std::out_of_range("unknown generic property");
    auto item = std::find_if(after->m_properties.begin(), after->m_properties.end(),
                             [&](auto& p) { return p.m_key == key; });
    if (item == after->m_properties.end())
        throw std::out_of_range("unknown generic property");
    if (item->m_pOverrideNative)
        throw std::invalid_argument(
            "native property override cannot be erased as an unknown field");
    after->m_properties.erase(item);
    std::erase_if(after->m_order, [&](auto& name) { return name == key; });
    if (after->m_layout)
        after->m_layout->m_fields.erase(memory::String(key));
    if (after->m_properties.empty() && !after->m_unknownClassName)
        after.reset();
    return after;
}
inline void replace_generic_snapshot(CObject& object, const GenericSnapshot& data) {
    object.replaceGenericData(data ? std::make_unique<CGenericData>(*data) : nullptr);
}
} // namespace lo6rs::serialization
