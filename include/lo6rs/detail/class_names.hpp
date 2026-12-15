/** @file
 * @brief Profile-aware serialized class names and registry lookup.
 */
#pragma once
#include <lo6rs/reflection.hpp>

namespace lo6rs::serialization::detail {
inline const CName& graph_class_name(const CClassInfo& cls, const CContext& c) {
    if (auto profile_ptr = c.selectedProfile(cls)) {
        if (profile_ptr->m_serializedClassName)
            return *profile_ptr->m_serializedClassName;
    }
    return cls.name();
}
inline const CClassInfo* graph_class(std::string_view name, const CFormat& f, const CContext& c) {
    const CClassInfo* result_ptr = nullptr;
    for (const auto& class_ptr : c.contextualClasses()) {
        auto& n = graph_class_name(*class_ptr, c);
        if ((f.m_bHumanReadable ? n.m_human : n.m_programmatic) == name) {
            if (result_ptr)
                throw CLegacyException("ambiguous contextual serialized class name");
            result_ptr = class_ptr.get();
        }
    }
    // Explicit local classes shadow the native name in this bubble only.
    if (result_ptr)
        return result_ptr;
    for (auto class_ptr : class_registry()) {
        if (!c.classVisible(*class_ptr))
            continue;
        auto& n = graph_class_name(*class_ptr, c);
        if ((f.m_bHumanReadable ? n.m_human : n.m_programmatic) == name) {
            if (result_ptr)
                throw CLegacyException("ambiguous serialized class name");
            result_ptr = class_ptr;
        }
    }
    // A native spelling excluded by the selected profile is not an unknown
    // class candidate. Otherwise permissive readers can recreate it as a
    // placeholder even though the application selected a different identity.
    if (!result_ptr) {
        const auto excluded = [&](const CClassInfo& cls) {
            return c.classVisible(cls) && c.selectedProfile(cls) &&
                   (f.m_bHumanReadable ? cls.name().m_human : cls.name().m_programmatic) == name;
        };
        for (const auto& class_ptr : c.contextualClasses())
            if (excluded(*class_ptr))
                throw CLegacyException("native class name excluded by selected profile");
        for (auto class_ptr : class_registry())
            if (excluded(*class_ptr))
                throw CLegacyException("native class name excluded by selected profile");
    }
    return result_ptr;
}
} // namespace lo6rs::serialization::detail
