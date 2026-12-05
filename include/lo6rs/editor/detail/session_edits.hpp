/** @file
 * @brief Native, dynamic and opaque property edits and their history snapshots.
 */
#pragma once
#include <lo6rs/editor/detail/session_declaration.hpp>

namespace lo6rs::editor {
inline void CSession::commit(const CProperty& p, memory::any next, bool composite) {
    require_editable(p, composite);
    auto& o = selected();
    auto before = ::lo6rs::detail::copy_property_value(p, o);
    m_history.record({m_selected, &p, std::move(before), std::move(next)});
}

inline void CSession::edit_value(const CReflectedPropertyView& p, memory::any next) {
    if (auto pNative = p.native_property())
        commit(*pNative, std::move(next));
    else if (p.dynamic()) {
        auto before = selected().dynamicSnapshot();
        auto after = before;
        after.set(p.name().programmatic, next);
        commit_dynamic_structure(std::move(before), std::move(after));
    } else
        edit_promoted(p.name().programmatic, next);
}

inline void CSession::commit_generic_structure(GenericSnapshot before, GenericSnapshot after) {
    (void)selected();
    m_history.record({m_selected, internal::CGenericStructure{}, std::move(before), std::move(after)});
}

inline void CSession::commit_dynamic_structure(CDynamicPropertyBag before, CDynamicPropertyBag after) {
    (void)selected();
    m_history.record({m_selected, internal::CDynamicStructure{}, std::move(before), std::move(after)});
}

inline const auto& CSession::generic_fields() const {
    return inspect().genericProperties();
}

inline void CSession::edit_generic_text(std::string_view key, std::string_view value) {
    auto& object = selected();
    auto pData = object.genericData();
    if (!pData)
        throw std::out_of_range("unknown generic property");
    auto& f = serialization::generic_format(pData->format);
    auto options = context();
    serialization::require_opaque_context(*pData, f, options);
    auto item = std::find_if(pData->properties.begin(), pData->properties.end(),
                             [&](auto& p) { return p.key == std::string_view(key); });
    if (item == pData->properties.end())
        throw std::out_of_range("unknown generic property");
    auto next = *item;
    next.value = serialization::parse_generic_value(value, f, options);
    next.promoted.reset();
    m_history.record({m_selected, std::string(key), *item, std::move(next)});
}

inline void CSession::edit_promoted(std::string_view key, const memory::any& value) {
    auto& object = selected();
    auto pData = object.genericData();
    if (!pData)
        throw std::out_of_range("unknown generic property");
    auto item = std::find_if(pData->properties.begin(), pData->properties.end(),
                             [&](auto& p) { return p.key == key; });
    if (item == pData->properties.end())
        throw std::out_of_range("unknown generic property");
    auto& f = serialization::generic_format(pData->format);
    auto options = context();
    serialization::require_opaque_context(*pData, f, options);
    auto next = serialization::edited_promoted_property(*item, f, value, options);
    m_history.record({m_selected, std::string(key), *item, std::move(next)});
}

inline void CSession::add_generic_text(std::string key, std::string_view value) {
    auto& object = selected();
    auto before = serialization::generic_snapshot(object);
    auto after = serialization::with_generic_added(object, key, value, m_pReadable, context());
    commit_generic_structure(std::move(before), std::move(after));
}

inline void CSession::erase_generic(std::string_view key) {
    auto before = serialization::generic_snapshot(selected());
    auto after = serialization::with_generic_erased(selected(), key);
    commit_generic_structure(std::move(before), std::move(after));
}

inline void CSession::add_dynamic(std::string_view key, std::string_view tag,
                                 const memory::any& value) {
    auto before = selected().dynamicSnapshot();
    auto after = before;
    after.add(key, tag, value);
    commit_dynamic_structure(std::move(before), std::move(after));
}

inline void CSession::rename_dynamic(std::string_view key, std::string_view replacement) {
    auto before = selected().dynamicSnapshot();
    auto after = before;
    after.rename(key, replacement);
    commit_dynamic_structure(std::move(before), std::move(after));
}

inline void CSession::erase_dynamic(std::string_view key) {
    auto before = selected().dynamicSnapshot();
    auto after = before;
    after.erase(key);
    commit_dynamic_structure(std::move(before), std::move(after));
}

inline std::string CSession::text(std::string_view n) const {
    auto p = reflected(n);
    std::ostringstream s;
    p.type().write(s, p.address(), readable_format(), context());
    return s.str();
}

inline void CSession::edit(std::string_view n, memory::any next) {
    edit_value(reflected(n), std::move(next));
}

inline void CSession::edit_text(std::string_view n, std::string_view value) {
    (void)selected();
    auto p = reflected(n);
    std::istringstream s{std::string(value)};
    auto next = p.type().readValue(s, p.address(), readable_format(), context());
    require_end(s);
    edit_value(p, std::move(next));
}

inline void CSession::reset(std::string_view n) {
    auto p = reflected(n);
    if (p.inferred())
        throw std::invalid_argument("inferred property has no authoritative default");
    edit_value(p, p.type().defaultValue());
}
} // namespace lo6rs::editor
