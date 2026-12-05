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
    if (auto data = object.generic_data())
        return *data;
    return std::nullopt;
}
inline GenericSnapshot with_generic_added(const CObject& object, std::string_view key,
                                          std::string_view value, const Format* initial_format,
                                          const Context& c = {}) {
    if (key.empty() || key.size() > c.max_string)
        throw std::invalid_argument("invalid generic property name");
    if (detail::declared_property_name(object.class_info(), key))
        throw std::invalid_argument("generic property collides with declared property");
    if (dynamic_property_schema() && key == dynamic_section_name)
        throw std::invalid_argument("reserved dynamic property section");
    for (auto& p : object.dynamic_properties())
        if (p.key == key)
            throw std::invalid_argument("generic property collides with dynamic property");
    auto after = generic_snapshot(object);
    if (!after) {
        if (!initial_format || !initial_format->human_readable)
            throw Error("no configured human-readable generic format");
        detail::check_format(*initial_format);
        after.emplace();
        after->format = initial_format->id;
        after->opaque_context = opaque_context_key(*initial_format, c);
        after->schema = detail::field_schema(detail::fields(object.class_info(), c));
        after->order = after->schema;
    }
    if (std::find(after->schema.begin(), after->schema.end(), key) != after->schema.end() ||
        std::find(after->order.begin(), after->order.end(), key) != after->order.end() ||
        std::any_of(after->properties.begin(), after->properties.end(),
                    [&](auto& p) { return p.key == key; }))
        throw std::invalid_argument("duplicate generic property name");
    auto& format = generic_format(after->format);
    require_opaque_context(*after, format, c);
    auto next = parse_generic_value(value, format, c);
    after->order.emplace_back(key);
    after->properties.emplace_back(key, std::move(next));
    return after;
}
inline GenericSnapshot with_generic_erased(const CObject& object, std::string_view key) {
    auto after = generic_snapshot(object);
    if (!after)
        throw std::out_of_range("unknown generic property");
    auto item = std::find_if(after->properties.begin(), after->properties.end(),
                             [&](auto& p) { return p.key == key; });
    if (item == after->properties.end())
        throw std::out_of_range("unknown generic property");
    after->properties.erase(item);
    std::erase_if(after->order, [&](auto& name) { return name == key; });
    if (after->layout)
        after->layout->fields.erase(memory::String(key));
    if (after->properties.empty() && !after->unknown_class_name)
        after.reset();
    return after;
}
inline void replace_generic_snapshot(CObject& object, const GenericSnapshot& data) {
    object.replace_generic_data(data ? std::make_unique<CGenericData>(*data) : nullptr);
}
} // namespace lo6rs::serialization
