/** @file
 * @brief Backend dispatch, visible fields and composite editing.
 */
#pragma once
#include <lo6rs/editor/detail/session_declaration.hpp>

namespace lo6rs::editor {
inline bool CSession::trySpecializedEditor(std::string_view name, CBackend& backend) {
    auto p = reflected(name);
    (void)selected();
    if (p.readOnly() || p.presentation() != PropertyPresentation::NORMAL)
        throw std::invalid_argument("non-editable property");
    if (hasSelectedProfile())
        return false; // native controls may depend on excluded fields
    if (auto native_ptr = p.nativeProperty()) {
        requireEditable(*native_ptr);
        return m_pEditors && m_pEditors->resolve(*this, backend, *native_ptr);
    }
    return false; // a provisional field has no native CProperty
}

inline bool CSession::editInteractively(std::string_view name, CBackend& backend) {
    if (trySpecializedEditor(name, backend))
        return true;
    auto p = reflected(name);
    auto current = text(name);
    auto input = p.nativeProperty() && !p.contextual()
                     ? backend.prompt(*p.nativeProperty(), current)
                     : backend.promptInferred(p, current);
    if (!input)
        return false;
    editText(name, *input);
    return true;
}

inline bool CSession::editInteractively(std::string_view name) {
    if (!m_pBackend)
        throw std::logic_error("no editor backend");
    return editInteractively(name, *m_pBackend);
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
    for (auto& p : reflected_properties(m_selected, m_compatibilityContext))
        if (p.presentation() != PropertyPresentation::HIDDEN)
            v.push_back({p.name(), &p.interactionType(), p.boxed(), p.presentation(), p.inferred(),
                         p.interactionTypeDescriptor(), p.dynamic()});
    return v;
}

inline bool CSession::editable(std::string_view name) const {
    const auto p = reflected(name);
    return !p.readOnly() && p.presentation() == PropertyPresentation::NORMAL;
}

inline std::vector<CEditorRegistry::CComposite> CSession::composites() const {
    return m_pEditors && !hasSelectedProfile() ? m_pEditors->composites(inspect().GetClassInfo())
                                               : std::vector<CEditorRegistry::CComposite>{};
}

inline std::vector<std::string> CSession::compositeText(std::string_view name) const {
    std::vector<std::string> result;
    for (auto component_ptr : compositeNamed(name).m_components) {
        std::ostringstream out;
        component_ptr->interactionType().write(out, component_ptr->address(inspect()),
                                               readableFormat(), context());
        result.push_back(out.str());
    }
    return result;
}

inline CResult<std::vector<std::string>>
CSession::compositeTextImpl(std::string_view name, CCallStackDebugContext& ctx) const {
    using Result = CResult<std::vector<std::string>>;
    CCallStackDebugContext::CFrame frame(ctx, {"render editor composite", {}, std::string(name)});
#if LO6RS_HAS_EXCEPTIONS
    const auto composite = internal::legacy_edit_attempt<CEditorRegistry::CComposite, false>(
        ctx, [&] { return compositeNamed(name); });
    if (composite.m_result.encounteredError())
        return Result::propagateFailure(composite.m_result);
    const auto& components = composite.m_result.value().m_components;
#else
    const auto composite = compositeNamed(name);
    const auto& components = composite.m_components;
#endif
    const auto object = m_selected.readImpl(ctx);
    if (object.encounteredError())
        return Result::propagateFailure(object);
    std::vector<std::string> values;
    for (auto component_ptr : components) {
        CCallStackDebugContext::CFrame component_frame(
            ctx,
            {"render composite component", {}, std::string(component_ptr->name().m_programmatic)});
        const auto storage = [&]() -> CResult<const void*> {
#if LO6RS_HAS_EXCEPTIONS
            if (component_ptr->readOnly())
                return internal::legacy_edit_attempt<const void*, false>(
                           ctx, [&] { return component_ptr->address(*object.value()); })
                    .m_result;
#endif
            return component_ptr->addressImpl(*object.value(), ctx);
        }();
        if (storage.encounteredError())
            return Result::propagateFailure(storage);
        const auto value = renderTextImpl(component_ptr->interactionType(), storage.value(), ctx);
        if (value.encounteredError())
            return Result::propagateFailure(value);
        values.push_back(value.value());
    }
    return values;
}

inline void CSession::editComposite(std::string_view name, const std::vector<memory::any>& values,
                                    const std::function<void()>& validate) {
    auto c = compositeNamed(name);
    (void)selected();
    if (values.size() != c.m_components.size())
        throw std::invalid_argument("wrong composite component count");
    for (std::size_t i = 0; i < values.size(); ++i)
        c.m_components[i]->validateBoxed(values[i]);
    transaction([&](CSession&) {
        for (std::size_t i = 0; i < values.size(); ++i)
            commit(*c.m_components[i], values[i], true);
        if (validate)
            validate();
    });
}

inline void CSession::editCompositeText(std::string_view name, std::istream& input,
                                        const std::function<void()>& validate) {
    auto c = compositeNamed(name);
    (void)selected();
    std::vector<memory::any> values;
    for (auto component_ptr : c.m_components)
        values.push_back(component_ptr->interactionType().readValue(
            input, component_ptr->address(inspect()), readableFormat(), context()));
    requireEnd(input);
    editComposite(name, values, validate);
}

inline bool CSession::editCompositeInteractively(std::string_view name, CBackend& backend) {
    auto c = compositeNamed(name);
    (void)selected();
    if (c.m_control) {
        auto values = c.m_control(*this, backend);
        if (!values)
            return false;
        editComposite(name, *values);
        return true;
    }
    auto current = compositeText(name);
    std::vector<memory::any> values;
    for (std::size_t i = 0; i < c.m_components.size(); ++i) {
        auto component_ptr = c.m_components[i];
        auto input = backend.prompt(*component_ptr, current[i]);
        if (!input)
            return false;
        std::istringstream in(*input);
        values.push_back(component_ptr->interactionType().readValue(
            in, component_ptr->address(inspect()), readableFormat(), context()));
        requireEnd(in);
    }
    editComposite(name, values);
    return true;
}
} // namespace lo6rs::editor
