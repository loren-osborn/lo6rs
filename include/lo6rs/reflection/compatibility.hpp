/** @file
 * @brief Compatibility fields and named class serialization profiles.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>
#include <lo6rs/reflection/object.hpp>

namespace lo6rs {
/// A native field or paired migration callbacks; reads stage an assignment.
struct CSerializedField {
    std::string m_property, m_human;
    TypePtr m_pType;
    std::function<void(std::ostream&, const CObject&, const serialization::CFormat&,
                       const serialization::CContext&)>
        m_customWrite;
    std::function<std::function<void()>(std::istream&, CObject&, const serialization::CFormat&,
                                        const serialization::CContext&)>
        m_customStage;
    CSerializedField(std::string p, std::string h)
        : m_property(std::move(p)), m_human(std::move(h)) {}
    template <class C, class T, class Get, class Set>
        requires std::derived_from<C, CObject> && std::default_initializable<T> &&
                 std::copy_constructible<T>
    static CSerializedField adapt(std::string human, TypedType<T> type, Get getter, Set setter) {
        static_assert(serialization::FullySerializable<T>,
                      "compatibility field must support all configured formats");
        static_assert(std::is_invocable_r_v<T, Get, const C&> && std::is_invocable_v<Set, C&, T>,
                      "invalid compatibility accessor");
        if (!type)
            throw std::invalid_argument("null compatibility field type");
        CSerializedField field{"", std::move(human)};
        field.m_pType = type;
        field.m_customWrite = [type, getter](std::ostream& s, const CObject& o,
                                             const serialization::CFormat& f,
                                             const serialization::CContext& c) {
            T v = std::invoke(getter, dynamic_cast<const C&>(o));
            type->write(s, &v, f, c);
        };
        field.m_customStage = [type,
                               setter](std::istream& s, CObject& o, const serialization::CFormat& f,
                                       const serialization::CContext& c) -> std::function<void()> {
            T v{};
            type->read(s, &v, f, c);
            auto* target_ptr = &dynamic_cast<C&>(o);
            return [setter, target_ptr, v = std::move(v)] { std::invoke(setter, *target_ptr, v); };
        };
        return field;
    }
};
struct CCompatibilityProfile {
    CName m_name;
    std::vector<CSerializedField> m_fields;
    std::optional<CName> m_serializedClassName;
};
using RuntimeClassFactory = std::function<std::unique_ptr<CObject>(const CClassInfo&)>;
} // namespace lo6rs
