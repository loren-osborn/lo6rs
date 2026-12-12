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
    // Optional semantic projection for contextual inspection. No codec round trip.
    std::function<memory::any(const CObject&)> m_inspect{};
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
        field.m_inspect = [getter](const CObject& o) -> memory::any {
            return T(std::invoke(getter, lo6rs::detail::require_object_cast<const C>(o)));
        };
        field.m_customWrite = [type, getter](std::ostream& s, const CObject& o,
                                             const serialization::CFormat& f,
                                             const serialization::CContext& c) {
            T v = std::invoke(getter, lo6rs::detail::require_object_cast<const C>(o));
            type->write(s, &v, f, c);
        };
        field.m_customStage = [type,
                               setter](std::istream& s, CObject& o, const serialization::CFormat& f,
                                       const serialization::CContext& c) -> std::function<void()> {
            T v{};
            type->read(s, &v, f, c);
            auto* target_ptr = &lo6rs::detail::require_object_cast<C>(o);
            return [setter, target_ptr, v = std::move(v)] { std::invoke(setter, *target_ptr, v); };
        };
        return field;
    }
};
/// Bidirectional translation of a complete class's selected fields. A source
/// object is private scratch storage, never a replacement graph identity.
struct CClassTranslation {
    std::function<std::unique_ptr<CObject>()> m_createSource;
    std::function<std::unique_ptr<CObject>(const CObject&)> m_projectSource;
    std::function<void(CObject&, const CObject&)> m_applySource;

    template <class Native, class Source, class Project, class Apply>
        requires std::derived_from<Native, CObject> && std::derived_from<Source, CObject> &&
                 std::default_initializable<Source>
    static std::shared_ptr<const CClassTranslation> between(Project project, Apply apply) {
        static_assert(std::is_invocable_v<Project, const Native&, Source&> &&
                          std::is_invocable_v<Apply, Native&, const Source&>,
                      "invalid whole-class translation callbacks");
        return memory::make_shared<CClassTranslation>(CClassTranslation{
            [] { return std::make_unique<Source>(); },
            [project](const CObject& native) {
                auto source_ptr = std::make_unique<Source>();
                std::invoke(project, lo6rs::detail::require_object_cast<const Native>(native),
                            *source_ptr);
                return source_ptr;
            },
            [apply](CObject& native, const CObject& source) {
                std::invoke(apply, lo6rs::detail::require_object_cast<Native>(native),
                            lo6rs::detail::require_object_cast<const Source>(source));
            }});
    }
};
struct CCompatibilityProfile {
    CName m_name;
    std::vector<CSerializedField> m_fields;
    std::optional<CName> m_serializedClassName;
    std::shared_ptr<const CClassTranslation> m_pTranslation{};
};
using RuntimeClassFactory = std::function<std::unique_ptr<CObject>(const CClassInfo&)>;
} // namespace lo6rs
