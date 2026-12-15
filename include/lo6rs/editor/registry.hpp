/** @file
 * @brief Specialized and composite editor registration and precedence.
 */
#pragma once
#include <lo6rs/editor/backend.hpp>
#include <lo6rs/reflection/class_info.hpp>
#include <array>

namespace lo6rs::editor {
/// Resolves overrides by property before type, backend-specific before common.
class CEditorRegistry {
public:
    using Editor = std::function<bool(CSession&, CBackend&, const CProperty&)>;
    using CompositeControl =
        std::function<std::optional<std::vector<memory::any>>(const CSession&, CBackend&)>;
    struct CComposite {
        CClassReference m_owner;
        CName m_name;
        std::vector<const CProperty*> m_components;
        CompositeControl m_control;
    };

private:
    struct CEntry {
        const CProperty* m_pProperty;
        TypePtr m_pType;
        std::optional<ilcpl::CTypeId> m_backend;
        Editor m_editor;
    };
    memory::Vector<CEntry> m_entries;
    memory::Vector<CComposite> m_composites;
    void add(const CProperty* ptr, TypePtr type_ptr, std::optional<ilcpl::CTypeId> ui,
             Editor editor) {
        if ((!ptr && !type_ptr) || !editor)
            throw std::invalid_argument("invalid editor registration");
        for (auto& e : m_entries)
            if (e.m_pProperty == ptr && e.m_backend == ui &&
                (ptr || (e.m_pType && e.m_pType->equals(*type_ptr))))
                throw std::invalid_argument("duplicate editor override");
        m_entries.push_back({ptr, std::move(type_ptr), ui, std::move(editor)});
    }

public:
    // Register a logical control over explicitly named native properties.
    // Hidden components are permitted; non-editable components never are.
    void composite(const CClassInfo& cls, CName name, std::vector<std::string> components,
                   CompositeControl control = {}) {
        name.validate();
        if (components.empty())
            throw std::invalid_argument("empty composite editor");
        for (auto property_ptr : cls.properties())
            if (property_ptr->name().m_programmatic == name.m_programmatic)
                throw std::invalid_argument("composite name collides with property");
        for (auto& c : m_composites)
            if ((cls.isA(*c.m_owner.get()) || c.m_owner.get()->isA(cls)) &&
                c.m_name.m_programmatic == name.m_programmatic)
                throw std::invalid_argument("duplicate composite editor");
        CComposite c{CClassReference(&cls), std::move(name), {}, std::move(control)};
        for (auto& key : components) {
            auto& p = cls.property(key);
            if (p.presentation() == PropertyPresentation::NON_EDITABLE ||
                std::find(c.m_components.begin(), c.m_components.end(), &p) != c.m_components.end())
                throw std::invalid_argument("invalid composite component");
            c.m_components.push_back(&p);
        }
        m_composites.push_back(std::move(c));
    }
    std::vector<CComposite> composites(const CClassInfo& cls) const {
        std::vector<CComposite> result;
        for (auto& c : m_composites)
            if (cls.isA(*c.m_owner.get()))
                result.push_back(c);
        return result;
    }
    void property(const CProperty& p, Editor e) {
        add(&p, {}, std::nullopt, std::move(e));
    }
    template <class UI>
        requires TypedBackend<UI>
    void propertyFor(const CProperty& p, Editor e) {
        add(&p, {}, ilcpl::type_id<UI>(), std::move(e));
    }
    void type(TypePtr t_ptr, Editor e) {
        add(nullptr, std::move(t_ptr), std::nullopt, std::move(e));
    }
    template <class UI>
        requires TypedBackend<UI>
    void typeFor(TypePtr t_ptr, Editor e) {
        add(nullptr, std::move(t_ptr), ilcpl::type_id<UI>(), std::move(e));
    }
    bool resolve(CSession& s, CBackend& b, const CProperty& p) const {
        // Snapshot matching callbacks before dispatch. Decline must not mutate
        // the object; handled includes a deliberate cancellation.
        std::array<Editor, 4> candidates;
        const auto backend_type = b.editorType();
        for (auto& e : m_entries) {
            if (e.m_backend && e.m_backend != backend_type)
                continue;
            if (e.m_pProperty) {
                if (e.m_pProperty != &p)
                    continue;
                candidates[e.m_backend ? 0 : 1] = e.m_editor;
            } else if (e.m_pType->equals(p.interactionType()))
                candidates[e.m_backend ? 2 : 3] = e.m_editor;
        }
        for (auto& editor : candidates)
            if (editor && editor(s, b, p))
                return true;
        return false;
    }
};
} // namespace lo6rs::editor
