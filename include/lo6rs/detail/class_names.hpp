/** @file
 * @brief Profile-aware serialized class names and registry lookup.
 */
#pragma once
#include <lo6rs/reflection.hpp>

namespace lo6rs::serialization::detail {
inline const CName& graph_class_name(const CClassInfo& cls, const CContext& c) {
    if (auto i = c.profiles.find(&cls); i != c.profiles.end()) {
        auto& p = cls.profile(i->second);
        if (p.serialized_class_name)
            return *p.serialized_class_name;
    }
    return cls.name();
}
inline const CClassInfo* graph_class(std::string_view name, const CFormat& f, const CContext& c) {
    const CClassInfo* pResult = nullptr;
    for (auto pP : class_registry()) {
        auto& n = graph_class_name(*pP, c);
        if ((f.human_readable ? n.human : n.programmatic) == name) {
            if (pResult)
                throw CError("ambiguous serialized class name");
            pResult = pP;
        }
    }
    return pResult;
}
} // namespace lo6rs::serialization::detail
