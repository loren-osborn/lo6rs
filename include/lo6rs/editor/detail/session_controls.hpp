/** @file
 * @brief Backend dispatch, visible fields and composite editing.
 */
#pragma once
#include <lo6rs/editor/detail/session_declaration.hpp>

namespace lo6rs::editor {
inline bool CSession::try_specialized_editor(std::string_view name, CBackend& backend) {
    auto p = reflected(name);
    (void)selected();
    if (auto native = p.native_property()) {
        require_editable(*native);
        return m_pEditors && m_pEditors->resolve(*this, backend, *native);
    }
    return false; // a provisional field has no native CProperty
}

inline bool CSession::edit_interactively(std::string_view name, CBackend& backend) {
    if (try_specialized_editor(name, backend))
        return true;
    auto p = reflected(name);
    auto current = text(name);
    auto input = p.native_property() ? backend.prompt(*p.native_property(), current)
                                     : backend.prompt_inferred(p, current);
    if (!input)
        return false;
    edit_text(name, *input);
    return true;
}

inline bool CSession::edit_interactively(std::string_view name) {
    if (!m_pBackend)
        throw std::logic_error("no editor backend");
    return edit_interactively(name, *m_pBackend);
}

inline void CSession::present() {
    if (!m_pBackend)
        throw std::logic_error("no editor backend");
    m_pBackend->present(*this);
}

inline void CSession::present(CBackend& backend) {
    backend.present(*this);
}

inline std::vector<CField> CSession::fields() const {
    std::vector<CField> v;
    for (auto& p : reflected_properties(m_selected))
        if (p.presentation() != PropertyPresentation::HIDDEN)
            v.push_back({p.name(), &p.type(), p.boxed(), p.presentation(), p.inferred(),
                         p.typeDescriptor(), p.dynamic()});
    return v;
}

inline bool CSession::editable(std::string_view name) const {
    return !readOnly() && reflected(name).presentation() == PropertyPresentation::NORMAL;
}

inline std::vector<CEditorRegistry::CComposite> CSession::composites() const {
    return m_pEditors ? m_pEditors->composites(inspect().classInfo())
                    : std::vector<CEditorRegistry::CComposite>{};
}

inline std::vector<std::string> CSession::composite_text(std::string_view name) const {
    std::vector<std::string> result;
    for (auto pP : composite_named(name).components) {
        std::ostringstream out;
        pP->type().write(out, pP->address(inspect()), readable_format(), context());
        result.push_back(out.str());
    }
    return result;
}

inline void CSession::edit_composite(std::string_view name, const std::vector<memory::any>& values,
                                    const std::function<void()>& validate) {
    auto c = composite_named(name);
    (void)selected();
    if (values.size() != c.components.size())
        throw std::invalid_argument("wrong composite component count");
    for (std::size_t i = 0; i < values.size(); ++i)
        c.components[i]->type().validateBoxed(values[i]);
    transaction([&](CSession&) {
        for (std::size_t i = 0; i < values.size(); ++i)
            commit(*c.components[i], values[i], true);
        if (validate)
            validate();
    });
}

inline void CSession::edit_composite_text(std::string_view name, std::istream& input,
                                         const std::function<void()>& validate) {
    auto c = composite_named(name);
    (void)selected();
    std::vector<memory::any> values;
    for (auto pP : c.components)
        values.push_back(
            pP->type().readValue(input, pP->address(inspect()), readable_format(), context()));
    require_end(input);
    edit_composite(name, values, validate);
}

inline bool CSession::edit_composite_interactively(std::string_view name, CBackend& backend) {
    auto c = composite_named(name);
    (void)selected();
    if (c.control) {
        auto values = c.control(*this, backend);
        if (!values)
            return false;
        edit_composite(name, *values);
        return true;
    }
    auto current = composite_text(name);
    std::vector<memory::any> values;
    for (std::size_t i = 0; i < c.components.size(); ++i) {
        auto pP = c.components[i];
        auto input = backend.prompt(*pP, current[i]);
        if (!input)
            return false;
        std::istringstream in(*input);
        values.push_back(
            pP->type().readValue(in, pP->address(inspect()), readable_format(), context()));
        require_end(in);
    }
    edit_composite(name, values);
    return true;
}
} // namespace lo6rs::editor
