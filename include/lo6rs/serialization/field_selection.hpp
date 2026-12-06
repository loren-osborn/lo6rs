/** @file
 * @brief Selected class profiles and resolved reflected field descriptors.
 */
#pragma once
#include <lo6rs/reflection.hpp>
#include <lo6rs/detail/checked_continuation.hpp>

namespace lo6rs::serialization {
inline void CContext::select(const CClassInfo& cls, std::string name) {
    (void)cls.profile(name);
    m_profiles[&cls] = std::move(name);
}
namespace detail {
// Object-body hooks use the same exactly-once contract as framed values.
template <class Hook, class Reflected> void reflected_body(Hook&& hook, Reflected&& reflected) {
    checked_continuation(std::forward<Hook>(hook), std::forward<Reflected>(reflected));
}

/// A selected native property or custom migration field; descriptors outlive the operation.
struct CBoundField {
    const CProperty* m_pProperty;
    const CSerializedField* m_pAdapter;
    std::string_view m_name;

    const CType& type() const {
        return m_pAdapter ? *m_pAdapter->m_pType : m_pProperty->type();
    }
};
inline memory::Vector<CBoundField> fields(const CClassInfo& cls, const CContext& c) {
    auto result = cls.parent() ? fields(*cls.parent(), c) : memory::Vector<CBoundField>{};
    if (auto i = c.m_profiles.find(&cls); i != c.m_profiles.end()) {
        for (auto& f : cls.profile(i->second).m_fields) {
            if (f.m_customWrite)
                result.push_back({nullptr, &f, f.m_human});
            else
                result.push_back({&cls.property(f.m_property), nullptr, f.m_human});
        }
    } else
        for (auto& p : cls.ownProperties())
            result.push_back({&p, nullptr, p.name().m_human});
    for (std::size_t i = 0; i < result.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (result[i].m_name == result[j].m_name)
                throw CError("conflicting serialized field names");
    return result;
}
/// Field names in profile order, including inherited fields.
inline memory::Vector<memory::String> field_schema(const memory::Vector<CBoundField>& fields) {
    memory::Vector<memory::String> result;
    for (const auto& field : fields)
        result.emplace_back(field.m_name);
    return result;
}
/// Native names are reserved even when a migration profile omits a property.
inline bool declared_property_name(const CClassInfo& cls, std::string_view name) {
    for (auto property_ptr : cls.properties())
        if (property_ptr->name().m_programmatic == name || property_ptr->name().m_human == name)
            return true;
    return false;
}
// Avoid copying potentially large graph identity maps for ordinary formats.
inline std::optional<CContext> field_context(const CFormat& f, const CContext& c,
                                             const CClassInfo& owner, const CBoundField& field) {
    if (!f.m_pSequenceItemPrefixWrite && !f.m_pSequenceItemPrefixRead &&
        !f.m_pSequenceBeginContextWrite && !f.m_pSequenceBeginContextRead &&
        !f.m_pTreeClassContextWrite && !f.m_pTreeClassContextRead && !f.m_pTreeParametersWrite &&
        !f.m_pTreeConstructRead && !f.m_pTreeEmbeddedParametersRead && !f.m_pTreeBodyWrite &&
        !f.m_pTreeBodyRead && !f.m_pFieldPayloadWrite && !f.m_pFieldPayloadRead)
        return std::nullopt;
    return c.atField({&owner, field.m_pProperty, &field.type(), field.m_name, 0});
}
} // namespace detail
} // namespace lo6rs::serialization
