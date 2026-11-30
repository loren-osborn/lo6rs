/** @file
 * @brief Profile-aware serialized class names and registry lookup.
 */
#pragma once
#include <lo6rs/reflection.hpp>

namespace lo6rs::serialization::detail {
inline const Name& graph_class_name(const CClassInfo& cls, const Context& c) {
    if (auto i = c.profiles.find(&cls); i != c.profiles.end()) {
        auto& p = cls.profile(i->second);
        if (p.serialized_class_name)
            return *p.serialized_class_name;
    }
    return cls.name();
}
inline const CClassInfo* graph_class(std::string_view name, const Format& f, const Context& c) {
    const CClassInfo* result = nullptr;
    for (auto p : class_registry()) {
        auto& n = graph_class_name(*p, c);
        if ((f.human_readable ? n.human : n.programmatic) == name) {
            if (result)
                throw Error("ambiguous serialized class name");
            result = p;
        }
    }
    return result;
}
} // namespace lo6rs::serialization::detail
