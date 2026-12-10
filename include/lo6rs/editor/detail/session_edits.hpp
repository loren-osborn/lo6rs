/** @file
 * @brief Native, dynamic and opaque property edits and their history snapshots.
 */
#pragma once
#include <lo6rs/editor/detail/session_declaration.hpp>

namespace lo6rs::editor {
inline void CSession::commit(const CProperty& p, memory::any next, bool composite_bool) {
    requireEditable(p, composite_bool);
    auto& o = selected();
    auto before = ::lo6rs::detail::copy_property_value(p, o);
    m_history.record({m_selected, &p, std::move(before), std::move(next)});
}

inline void CSession::editValue(const CReflectedPropertyView& p, memory::any next) {
    if (p.readOnly())
        throw std::invalid_argument("non-editable property");
    if (p.overridden() && p.presentation() != PropertyPresentation::NORMAL)
        throw std::invalid_argument("non-editable property override");
    if (auto native_ptr = p.nativeProperty())
        commit(*native_ptr, std::move(next));
    else if (p.dynamic()) {
        auto before = selected().dynamicSnapshot();
        auto after = before;
        after.set(p.name().m_programmatic, next);
        commitDynamicStructure(std::move(before), std::move(after));
    } else
        editPromoted(p.wireName(), next);
}

inline void CSession::commitGenericStructure(GenericSnapshot before, GenericSnapshot after) {
    (void)selected();
    m_history.record(
        {m_selected, internal::CGenericStructure{}, std::move(before), std::move(after)});
}

inline void CSession::commitDynamicStructure(CDynamicPropertyBag before,
                                             CDynamicPropertyBag after) {
    (void)selected();
    m_history.record(
        {m_selected, internal::CDynamicStructure{}, std::move(before), std::move(after)});
}

inline const auto& CSession::genericFields() const {
    static const std::remove_cvref_t<decltype(inspect().genericProperties())> empty;
    return hasSelectedProfile() ? empty : inspect().genericProperties();
}

inline void CSession::editGenericText(std::string_view key, std::string_view value) {
    requireNativeExtensionEditing();
    auto& object = selected();
    auto data_ptr = object.genericData();
    if (!data_ptr)
        throw std::out_of_range("unknown generic property");
    auto& f = serialization::generic_format(data_ptr->m_format);
    auto options = context();
    serialization::require_opaque_context(*data_ptr, f, options);
    auto item = std::find_if(data_ptr->m_properties.begin(), data_ptr->m_properties.end(),
                             [&](auto& p) { return p.m_key == std::string_view(key); });
    if (item == data_ptr->m_properties.end())
        throw std::out_of_range("unknown generic property");
    if (item->m_pOverrideNative)
        throw std::invalid_argument("use typed editing for a native property override");
    auto next = *item;
    next.m_value = serialization::parse_generic_value(value, f, options);
    next.m_pPromoted.reset();
    m_history.record({m_selected, std::string(key), *item, std::move(next)});
}

inline void CSession::editPromoted(std::string_view key, const memory::any& value) {
    requireNativeExtensionEditing();
    auto& object = selected();
    auto data_ptr = object.genericData();
    if (!data_ptr)
        throw std::out_of_range("unknown generic property");
    auto item = std::find_if(data_ptr->m_properties.begin(), data_ptr->m_properties.end(),
                             [&](auto& p) { return p.m_key == key; });
    if (item == data_ptr->m_properties.end())
        throw std::out_of_range("unknown generic property");
    auto next = serialization::edited_promoted_property(*item, *data_ptr, value, context());
    m_history.record({m_selected, std::string(key), *item, std::move(next)});
}

inline void CSession::addGenericText(std::string key, std::string_view value) {
    requireNativeExtensionEditing();
    auto& object = selected();
    auto before = serialization::generic_snapshot(object);
    auto after = serialization::with_generic_added(object, key, value, m_pReadable, context());
    commitGenericStructure(std::move(before), std::move(after));
}

inline void CSession::eraseGeneric(std::string_view key) {
    requireNativeExtensionEditing();
    auto before = serialization::generic_snapshot(selected());
    auto after = serialization::with_generic_erased(selected(), key);
    commitGenericStructure(std::move(before), std::move(after));
}

inline void CSession::addDynamic(std::string_view key, std::string_view tag,
                                 const memory::any& value) {
    requireNativeExtensionEditing();
    auto before = selected().dynamicSnapshot();
    auto after = before;
    after.add(key, tag, value);
    commitDynamicStructure(std::move(before), std::move(after));
}

inline void CSession::renameDynamic(std::string_view key, std::string_view replacement) {
    requireNativeExtensionEditing();
    auto before = selected().dynamicSnapshot();
    auto after = before;
    after.rename(key, replacement);
    commitDynamicStructure(std::move(before), std::move(after));
}

inline void CSession::eraseDynamic(std::string_view key) {
    requireNativeExtensionEditing();
    auto before = selected().dynamicSnapshot();
    auto after = before;
    after.erase(key);
    commitDynamicStructure(std::move(before), std::move(after));
}

inline std::string CSession::text(std::string_view n) const {
    auto p = reflected(n);
    std::ostringstream s;
    p.interactionType().write(s, p.address(), readableFormat(), context());
    return s.str();
}

inline void CSession::edit(std::string_view n, memory::any next) {
    editValue(reflected(n), std::move(next));
}

inline void CSession::editText(std::string_view n, std::string_view value) {
    (void)selected();
    auto p = reflected(n);
    if (p.readOnly())
        throw std::invalid_argument("non-editable property");
    std::istringstream s{std::string(value)};
    auto next = p.interactionType().readValue(s, p.address(), readableFormat(), context());
    requireEnd(s);
    editValue(p, std::move(next));
}

inline void CSession::reset(std::string_view n) {
    auto p = reflected(n);
    if (p.inferred() || p.projected())
        throw std::invalid_argument("property has no authoritative editable default");
    editValue(p, p.type().defaultValue());
}
} // namespace lo6rs::editor
