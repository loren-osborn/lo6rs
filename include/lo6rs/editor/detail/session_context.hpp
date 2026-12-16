/** @file
 * @brief Readable format selection, live identity context and field access checks.
 */
#pragma once
#include <lo6rs/editor/detail/session_declaration.hpp>
#include <lo6rs/detail/class_names.hpp>

namespace lo6rs::editor {
inline const serialization::CFormat*
CSession::selectReadable(const serialization::CFormat* requested_ptr) {
    const serialization::CFormat* first_ptr = nullptr;
    for (auto f_ptr : serialization::formats())
        if (f_ptr->m_bHumanReadable) {
            if (requested_ptr == f_ptr)
                return f_ptr;
            if (!first_ptr || f_ptr == &serialization::format<serialization::CText>())
                first_ptr = f_ptr;
        }
    if (requested_ptr)
        throw std::invalid_argument("editor format must be configured and human-readable");
    return first_ptr;
}

inline const serialization::CFormat& CSession::readableFormat() const {
    if (!m_pReadable)
        throw serialization::CLegacyException("no configured human-readable editor format");
    return *m_pReadable;
}

inline serialization::CContext CSession::context() const {
    auto c = m_compatibilityContext;
    c.formatState() = m_formatState;
    for (auto& [id, v] : m_objects)
        if (v.alive()) {
            if (v.readOnly())
                c.bind(id, v.read());
            else
                c.bind(id, v.get());
        }
    return c;
}

inline bool CSession::hasSelectedProfile() const {
    return serialization::detail::has_selected_profile(inspect().GetClassInfo(),
                                                       m_compatibilityContext);
}
inline void CSession::requireNativeExtensionEditing() const {
    if (hasSelectedProfile())
        throw std::invalid_argument("native extension editing is not part of the selected profile");
}
inline CName CSession::className() const {
    return serialization::detail::graph_class_name(inspect().GetClassInfo(),
                                                   m_compatibilityContext);
}
inline const CProperty& CSession::property(std::string_view n) const {
    if (hasSelectedProfile()) {
        auto view = reflected(n);
        if (!view.nativeProperty())
            throw std::invalid_argument("contextual property has no native member address");
        return *view.nativeProperty();
    }
    auto& p = inspect().GetClassInfo().property(n);
    if (p.presentation() == PropertyPresentation::HIDDEN)
        throw std::invalid_argument("hidden property");
    return p;
}

inline CReflectedPropertyView CSession::reflected(std::string_view name) const {
    auto p = reflected_property(m_selected, name, m_compatibilityContext);
    if (p.presentation() == PropertyPresentation::HIDDEN)
        throw std::invalid_argument("hidden property");
    return p;
}

inline void CSession::requireEditable(const CProperty& p, bool composite_bool) const {
    (void)selected();
    if (::lo6rs::detail::contextual_replacement_restricted(p, m_compatibilityContext) ||
        p.presentation() == PropertyPresentation::NON_EDITABLE ||
        (!composite_bool && p.presentation() == PropertyPresentation::HIDDEN))
        throw std::invalid_argument("non-editable property");
}

inline CEditorRegistry::CComposite CSession::compositeNamed(std::string_view name) const {
    for (auto& c : composites())
        if (c.m_name.m_programmatic == name)
            return c;
    throw std::out_of_range("unknown composite editor");
}

inline void CSession::requireEnd(std::istream& in) {
    in >> std::ws;
    if (in.peek() != EOF)
        throw serialization::CLegacyException("trailing edit input");
}
} // namespace lo6rs::editor
