/** @file
 * @brief Selected class profiles and resolved reflected field descriptors.
 */
#pragma once
#include <lo6rs/reflection.hpp>
#include <lo6rs/detail/checked_continuation.hpp>

namespace lo6rs::serialization {
inline void Context::select(const CClassInfo& cls, std::string name) {
    (void)cls.profile(name);
    profiles[&cls] = std::move(name);
}
namespace detail {
// Object-body hooks use the same exactly-once contract as framed values.
template <class Hook, class Reflected> void reflected_body(Hook&& hook, Reflected&& reflected) {
    checked_continuation(std::forward<Hook>(hook), std::forward<Reflected>(reflected));
}

/// A selected native property or custom migration field; descriptors outlive the operation.
struct BoundField {
    const CProperty* property;
    const CSerializedField* adapter;
    std::string_view name;

    const CType& type() const {
        return adapter ? *adapter->type : property->type();
    }
};
inline memory::Vector<BoundField> fields(const CClassInfo& cls, const Context& c) {
    auto result = cls.parent() ? fields(*cls.parent(), c) : memory::Vector<BoundField>{};
    if (auto i = c.profiles.find(&cls); i != c.profiles.end()) {
        for (auto& f : cls.profile(i->second).fields) {
            if (f.custom_write)
                result.push_back({nullptr, &f, f.human});
            else
                result.push_back({&cls.property(f.property), nullptr, f.human});
        }
    } else
        for (auto& p : cls.own_properties())
            result.push_back({&p, nullptr, p.name().human});
    for (std::size_t i = 0; i < result.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (result[i].name == result[j].name)
                throw Error("conflicting serialized field names");
    return result;
}
/// Field names in profile order, including inherited fields.
inline memory::Vector<memory::String> field_schema(const memory::Vector<BoundField>& fields) {
    memory::Vector<memory::String> result;
    for (const auto& field : fields)
        result.emplace_back(field.name);
    return result;
}
/// Native names are reserved even when a migration profile omits a property.
inline bool declared_property_name(const CClassInfo& cls, std::string_view name) {
    for (auto property : cls.properties())
        if (property->name().programmatic == name || property->name().human == name)
            return true;
    return false;
}
// Avoid copying potentially large graph identity maps for ordinary formats.
inline std::optional<Context> field_context(const Format& f, const Context& c,
                                            const CClassInfo& owner, const BoundField& field) {
    if (!f.sequence_item_prefix_write && !f.sequence_item_prefix_read &&
        !f.sequence_begin_context_write && !f.sequence_begin_context_read &&
        !f.tree_class_context_write && !f.tree_class_context_read && !f.tree_parameters_write &&
        !f.tree_construct_read && !f.tree_embedded_parameters_read && !f.tree_body_write &&
        !f.tree_body_read && !f.field_payload_write && !f.field_payload_read)
        return std::nullopt;
    auto scoped = c;
    scoped.field = {&owner, field.property,
                    &field.type(), field.name,
                    0};
    return scoped;
}
} // namespace detail
} // namespace lo6rs::serialization
