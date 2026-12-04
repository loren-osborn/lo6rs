/** @file
 * @brief Address lookup and boxed transformation of nested reflected collections.
 */
#pragma once
#include <lo6rs/reflection/type.hpp>

namespace lo6rs::editor::internal {
/// Follow a reflected collection path without retaining a borrowed address.
inline std::pair<const CType*, const void*> locate_value(const CType& root_type, const void* value,
                                                         std::span<const std::size_t> path) {
    auto type = &root_type;
    for (auto i : path) {
        auto element = type->element_type();
        if (!element)
            throw std::invalid_argument("not a collection");
        value = type->element_address(value, i);
        type = element;
    }
    return {type, value};
}
template <class Edit>
memory::any transform_path(const CType& type, const memory::any& value,
                           std::span<const std::size_t> path, const Edit& edit) {
    if (path.empty())
        return edit(type, value);
    auto element = type.element_type();
    if (!element)
        throw std::invalid_argument("not a collection");
    auto items = type.elements(value);
    auto& item = items.at(path.front());
    item = transform_path(*element, item, path.subspan(1), edit);
    return type.compose(items);
}
} // namespace lo6rs::editor::internal
