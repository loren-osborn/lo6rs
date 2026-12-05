/** @file
 * @brief Profile-aware serialized class names and registry lookup.
 */
#pragma once
#include <lo6rs/reflection.hpp>

namespace lo6rs::serialization::detail {
inline const CName& graph_class_name(const CClassInfo& cls, const CContext& c) {
    if (auto i = c.m_profiles.find(&cls); i != c.m_profiles.end()) {
        auto& p = cls.profile(i->second);
        if (p.m_serializedClassName)
            return *p.m_serializedClassName;
    }
    return cls.name();
}
inline const CClassInfo* graph_class(std::string_view name, const CFormat& f, const CContext& c) {
    const CClassInfo* result_ptr = nullptr;
    for (auto p_ptr : class_registry()) {
        auto& n = graph_class_name(*p_ptr, c);
        if ((f.m_bHumanReadable ? n.m_human : n.m_programmatic) == name) {
            if (result_ptr)
                throw CError("ambiguous serialized class name");
            result_ptr = p_ptr;
        }
    }
    return result_ptr;
}
} // namespace lo6rs::serialization::detail
