/** @file
 * @brief Nested collections, maps and bitfield editing.
 */
#pragma once
#include <lo6rs/editor/detail/session_declaration.hpp>
#include <lo6rs/editor/detail/collection_path.hpp>

namespace lo6rs::editor {
template <class Edit>
inline void CSession::modify_path(std::string_view name, std::span<const std::size_t> path,
                                 const Edit& edit) {
    (void)selected();
    auto p = reflected(name);
    edit_value(p, internal::transform_path(p.type(), p.boxed(), path, edit));
}

inline std::pair<const CType*, const void*>
CSession::locate_path(std::string_view name, std::span<const std::size_t> path) const {
    auto p = reflected(name);
    return internal::locate_value(p.type(), p.address(), path);
}

inline memory::any CSession::bitfield_value(std::string_view n, std::string_view member) const {
    auto p = reflected(n);
    return p.type().bitfieldGet(p.boxed(), member);
}

inline void CSession::edit_bitfield(std::string_view n, std::string_view member,
                                   const memory::any& next) {
    (void)selected();
    auto p = reflected(n);
    edit_value(p, p.type().bitfieldSet(p.boxed(), member, next));
}

inline void CSession::edit_bitfield_text(std::string_view n, std::string_view member,
                                        std::string_view text) {
    auto p = reflected(n);
    auto& field = p.type().bitfieldMember(member);
    std::istringstream in{std::string(text)};
    auto next = field.type->readDefault(in, readable_format(), context());
    require_end(in);
    edit_bitfield(n, member, next);
}

inline void CSession::set_map_entry(std::string_view n, const memory::any& key,
                                   const memory::any& value) {
    (void)selected();
    auto p = reflected(n);
    edit_value(p, p.type().mapSet(p.boxed(), key, value));
}

inline void CSession::erase_map_entry(std::string_view n, const memory::any& key) {
    (void)selected();
    auto p = reflected(n);
    edit_value(p, p.type().mapErase(p.boxed(), key));
}

inline void CSession::rename_map_key(std::string_view n, const memory::any& old_key,
                                    const memory::any& new_key) {
    (void)selected();
    auto p = reflected(n);
    edit_value(p, p.type().mapRename(p.boxed(), old_key, new_key));
}

inline void CSession::edit_path(std::string_view n, std::span<const std::size_t> path,
                               const memory::any& next) {
    modify_path(n, path,
                [&](const CType& type, const memory::any&) { return type.copyBoxed(next); });
}

inline void CSession::edit_path(std::string_view n, std::initializer_list<std::size_t> path,
                               const memory::any& next) {
    edit_path(n, std::span<const std::size_t>(path.begin(), path.size()), next);
}

inline void CSession::edit_element(std::string_view n, std::size_t index, const memory::any& next) {
    edit_path(n, {index}, next);
}

inline void CSession::insert_path(std::string_view n, std::span<const std::size_t> path,
                                 std::size_t index, const memory::any& next) {
    modify_path(n, path, [&](const CType& type, const memory::any& value) {
        auto items = type.elements(value);
        if (index > items.size())
            throw std::out_of_range("collection index");
        items.insert(items.begin() + index, type.elementType()->copyBoxed(next));
        return type.compose(items);
    });
}

inline void CSession::insert_path(std::string_view n, std::initializer_list<std::size_t> path,
                                 std::size_t index, const memory::any& next) {
    insert_path(n, std::span<const std::size_t>(path.begin(), path.size()), index, next);
}

inline void CSession::erase_path(std::string_view n, std::span<const std::size_t> path,
                                std::size_t index) {
    modify_path(n, path, [&](const CType& type, const memory::any& value) {
        auto items = type.elements(value);
        if (index >= items.size())
            throw std::out_of_range("collection index");
        items.erase(items.begin() + index);
        return type.compose(items);
    });
}

inline void CSession::erase_path(std::string_view n, std::initializer_list<std::size_t> path,
                                std::size_t index) {
    erase_path(n, std::span<const std::size_t>(path.begin(), path.size()), index);
}

inline void CSession::insert_element(std::string_view n, std::size_t index,
                                    const memory::any& next) {
    insert_path(n, {}, index, next);
}

inline void CSession::erase_element(std::string_view n, std::size_t index) {
    erase_path(n, {}, index);
}

inline void CSession::insert_default(std::string_view n, std::size_t index) {
    auto p = reflected(n);
    if (p.inferred())
        throw std::invalid_argument("inferred property has no authoritative element default");
    auto element = p.type().elementType();
    if (!element)
        throw std::invalid_argument("not a collection");
    insert_element(n, index, element->defaultValue());
}

inline void CSession::edit_path_text(std::string_view n, std::span<const std::size_t> path,
                                    std::string_view text) {
    (void)selected();
    auto [type, value] = locate_path(n, path);
    std::istringstream in{std::string(text)};
    auto next = type->readValue(in, value, readable_format(), context());
    require_end(in);
    edit_path(n, path, next);
}

inline void CSession::insert_path_text(std::string_view n, std::span<const std::size_t> path,
                                      std::size_t index, std::string_view text) {
    (void)selected();
    auto [type, value] = locate_path(n, path);
    (void)value;
    auto pElement = type->elementType();
    if (!pElement)
        throw std::invalid_argument("not a collection");
    std::istringstream in{std::string(text)};
    auto next = pElement->readDefault(in, readable_format(), context());
    require_end(in);
    insert_path(n, path, index, next);
}
} // namespace lo6rs::editor
