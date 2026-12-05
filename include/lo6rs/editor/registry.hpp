/** @file
 * @brief Specialized and composite editor registration and precedence.
 */
#pragma once
#include <lo6rs/editor/backend.hpp>
#include <lo6rs/reflection/class_info.hpp>
#include <array>
#include <typeindex>

namespace lo6rs::editor {
/// Resolves overrides by property before type, backend-specific before common.
class CEditorRegistry {
public:
    using Editor = std::function<bool(Session&, Backend&, const CProperty&)>;
    using CompositeControl =
        std::function<std::optional<std::vector<memory::any>>(const Session&, Backend&)>;
    struct Composite {
        const CClassInfo* owner;
        Name name;
        std::vector<const CProperty*> components;
        CompositeControl control;
    };

private:
    struct Entry {
        const CProperty* property;
        TypePtr type;
        std::optional<std::type_index> backend;
        Editor editor;
    };
    memory::Vector<Entry> m_entries;
    memory::Vector<Composite> m_composites;
    void add(const CProperty* p, TypePtr type, std::optional<std::type_index> ui, Editor editor) {
        if ((!p && !type) || !editor)
            throw std::invalid_argument("invalid editor registration");
        for (auto& e : m_entries)
            if (e.property == p && e.backend == ui && (p || (e.type && e.type->equals(*type))))
                throw std::invalid_argument("duplicate editor override");
        m_entries.push_back({p, std::move(type), ui, std::move(editor)});
    }

public:
    // Register a logical control over explicitly named native properties.
    // Hidden components are permitted; non-editable components never are.
    void composite(const CClassInfo& cls, Name name, std::vector<std::string> components,
                   CompositeControl control = {}) {
        name.validate();
        if (components.empty())
            throw std::invalid_argument("empty composite editor");
        for (auto p : cls.properties())
            if (p->name().programmatic == name.programmatic)
                throw std::invalid_argument("composite name collides with property");
        for (auto& c : m_composites)
            if ((cls.is_a(*c.owner) || c.owner->is_a(cls)) &&
                c.name.programmatic == name.programmatic)
                throw std::invalid_argument("duplicate composite editor");
        Composite c{&cls, std::move(name), {}, std::move(control)};
        for (auto& key : components) {
            auto& p = cls.property(key);
            if (p.presentation() == PropertyPresentation::NON_EDITABLE ||
                std::find(c.components.begin(), c.components.end(), &p) != c.components.end())
                throw std::invalid_argument("invalid composite component");
            c.components.push_back(&p);
        }
        m_composites.push_back(std::move(c));
    }
    std::vector<Composite> composites(const CClassInfo& cls) const {
        std::vector<Composite> result;
        for (auto& c : m_composites)
            if (cls.is_a(*c.owner))
                result.push_back(c);
        return result;
    }
    void property(const CProperty& p, Editor e) {
        add(&p, {}, std::nullopt, std::move(e));
    }
    template <class UI>
        requires std::derived_from<UI, Backend>
    void property_for(const CProperty& p, Editor e) {
        add(&p, {}, typeid(UI), std::move(e));
    }
    void type(TypePtr t, Editor e) {
        add(nullptr, std::move(t), std::nullopt, std::move(e));
    }
    template <class UI>
        requires std::derived_from<UI, Backend>
    void type_for(TypePtr t, Editor e) {
        add(nullptr, std::move(t), typeid(UI), std::move(e));
    }
    bool resolve(Session& s, Backend& b, const CProperty& p) const {
        // Snapshot matching callbacks before dispatch. Decline must not mutate
        // the object; handled includes a deliberate cancellation.
        std::array<Editor, 4> candidates;
        for (auto& e : m_entries) {
            if (e.backend && *e.backend != typeid(b))
                continue;
            if (e.property) {
                if (e.property != &p)
                    continue;
                candidates[e.backend ? 0 : 1] = e.editor;
            } else if (e.type->equals(p.type()))
                candidates[e.backend ? 2 : 3] = e.editor;
        }
        for (auto& editor : candidates)
            if (editor && editor(s, b, p))
                return true;
        return false;
    }
};
} // namespace lo6rs::editor
