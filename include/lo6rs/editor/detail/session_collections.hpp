/** @file
 * @brief Nested collections, maps and bitfield editing.
 */
#pragma once
#include <lo6rs/editor/detail/session_declaration.hpp>
#include <lo6rs/editor/detail/collection_path.hpp>

namespace lo6rs::editor {
template <class Edit>
inline void CSession::modifyPath(std::string_view name, std::span<const std::size_t> path,
                                 const Edit& edit) {
    (void)selected();
    auto p = reflected(name);
    editValue(p, internal::transform_path(p.interactionType(), p.boxed(), path, edit));
}

inline std::pair<const CType*, const void*>
CSession::locatePath(std::string_view name, std::span<const std::size_t> path) const {
    auto p = reflected(name);
    if (p.projected())
        throw std::invalid_argument("projected property has no editable native path");
    return internal::locate_value(p.interactionType(), p.address(), path);
}

inline memory::any CSession::bitfieldValue(std::string_view n, std::string_view member) const {
    auto p = reflected(n);
    return p.interactionType().bitfieldGet(p.boxed(), member);
}

inline void CSession::editBitfield(std::string_view n, std::string_view member,
                                   const memory::any& next) {
    (void)selected();
    auto p = reflected(n);
    editValue(p, p.interactionType().bitfieldSet(p.boxed(), member, next));
}

inline void CSession::editBitfieldText(std::string_view n, std::string_view member,
                                       std::string_view text) {
    auto p = reflected(n);
    auto& field = p.interactionType().bitfieldMember(member);
    std::istringstream in{std::string(text)};
    auto next = field.m_pType->readDefault(in, readableFormat(), context());
    requireEnd(in);
    editBitfield(n, member, next);
}

inline void CSession::setMapEntry(std::string_view n, const memory::any& key,
                                  const memory::any& value) {
    (void)selected();
    auto p = reflected(n);
    editValue(p, p.interactionType().mapSet(p.boxed(), key, value));
}

inline void CSession::eraseMapEntry(std::string_view n, const memory::any& key) {
    (void)selected();
    auto p = reflected(n);
    editValue(p, p.interactionType().mapErase(p.boxed(), key));
}

inline void CSession::renameMapKey(std::string_view n, const memory::any& old_key,
                                   const memory::any& new_key) {
    (void)selected();
    auto p = reflected(n);
    editValue(p, p.interactionType().mapRename(p.boxed(), old_key, new_key));
}

inline void CSession::editPath(std::string_view n, std::span<const std::size_t> path,
                               const memory::any& next) {
    modifyPath(n, path,
               [&](const CType& type, const memory::any&) { return type.copyBoxed(next); });
}

inline void CSession::editPath(std::string_view n, std::initializer_list<std::size_t> path,
                               const memory::any& next) {
    editPath(n, std::span<const std::size_t>(path.begin(), path.size()), next);
}

inline void CSession::editElement(std::string_view n, std::size_t index, const memory::any& next) {
    editPath(n, {index}, next);
}

inline void CSession::insertPath(std::string_view n, std::span<const std::size_t> path,
                                 std::size_t index, const memory::any& next) {
    modifyPath(n, path, [&](const CType& type, const memory::any& value) {
        auto items = type.elements(value);
        if (index > items.size())
            throw std::out_of_range("collection index");
        items.insert(items.begin() + index, type.elementType()->copyBoxed(next));
        return type.compose(items);
    });
}

inline void CSession::insertPath(std::string_view n, std::initializer_list<std::size_t> path,
                                 std::size_t index, const memory::any& next) {
    insertPath(n, std::span<const std::size_t>(path.begin(), path.size()), index, next);
}

inline void CSession::erasePath(std::string_view n, std::span<const std::size_t> path,
                                std::size_t index) {
    modifyPath(n, path, [&](const CType& type, const memory::any& value) {
        auto items = type.elements(value);
        if (index >= items.size())
            throw std::out_of_range("collection index");
        items.erase(items.begin() + index);
        return type.compose(items);
    });
}

inline void CSession::erasePath(std::string_view n, std::initializer_list<std::size_t> path,
                                std::size_t index) {
    erasePath(n, std::span<const std::size_t>(path.begin(), path.size()), index);
}

inline void CSession::insertElement(std::string_view n, std::size_t index,
                                    const memory::any& next) {
    insertPath(n, {}, index, next);
}

inline void CSession::eraseElement(std::string_view n, std::size_t index) {
    erasePath(n, {}, index);
}

inline void CSession::insertDefault(std::string_view n, std::size_t index) {
    auto p = reflected(n);
    if (p.inferred())
        throw std::invalid_argument("inferred property has no authoritative element default");
    auto element_ptr = p.interactionType().elementType();
    if (!element_ptr)
        throw std::invalid_argument("not a collection");
    insertElement(n, index, element_ptr->defaultValue());
}

inline void CSession::editPathText(std::string_view n, std::span<const std::size_t> path,
                                   std::string_view text) {
    (void)selected();
    auto [type, value] = locatePath(n, path);
    std::istringstream in{std::string(text)};
    auto next = type->readValue(in, value, readableFormat(), context());
    requireEnd(in);
    editPath(n, path, next);
}

inline void CSession::insertPathText(std::string_view n, std::span<const std::size_t> path,
                                     std::size_t index, std::string_view text) {
    (void)selected();
    auto [type, value] = locatePath(n, path);
    (void)value;
    auto element_ptr = type->elementType();
    if (!element_ptr)
        throw std::invalid_argument("not a collection");
    std::istringstream in{std::string(text)};
    auto next = element_ptr->readDefault(in, readableFormat(), context());
    requireEnd(in);
    insertPath(n, path, index, next);
}
} // namespace lo6rs::editor
