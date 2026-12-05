/** @file
 * @brief Readable format selection, live identity context and field access checks.
 */
#pragma once
#include <lo6rs/editor/detail/session_declaration.hpp>

namespace lo6rs::editor {
inline const serialization::Format*
Session::select_readable(const serialization::Format* requested) {
    const serialization::Format* first = nullptr;
    for (auto f : serialization::formats())
        if (f->human_readable) {
            if (requested == f)
                return f;
            if (!first || f == &serialization::format<serialization::Text>())
                first = f;
        }
    if (requested)
        throw std::invalid_argument("editor format must be configured and human-readable");
    return first;
}

inline const serialization::Format& Session::readable_format() const {
    if (!m_pReadable)
        throw serialization::Error("no configured human-readable editor format");
    return *m_pReadable;
}

inline serialization::Context Session::context() const {
    serialization::Context c;
    c.format_state = m_formatState;
    for (auto& [id, v] : objects_)
        if (v.alive()) {
            if (v.read_only())
                c.bind(id, v.read());
            else
                c.bind(id, v.get());
        }
    return c;
}

inline const CProperty& Session::property(std::string_view n) const {
    auto& p = inspect().class_info().property(n);
    if (p.presentation() == PropertyPresentation::HIDDEN)
        throw std::invalid_argument("hidden property");
    return p;
}

inline CReflectedPropertyView Session::reflected(std::string_view name) const {
    auto p = reflected_property(m_selected, name);
    if (p.presentation() == PropertyPresentation::HIDDEN)
        throw std::invalid_argument("hidden property");
    return p;
}

inline void Session::require_editable(const CProperty& p, bool composite) const {
    (void)selected();
    if (p.presentation() == PropertyPresentation::NON_EDITABLE ||
        (!composite && p.presentation() == PropertyPresentation::HIDDEN))
        throw std::invalid_argument("non-editable property");
}

inline CEditorRegistry::Composite Session::composite_named(std::string_view name) const {
    for (auto& c : composites())
        if (c.name.programmatic == name)
            return c;
    throw std::out_of_range("unknown composite editor");
}

inline void Session::require_end(std::istream& in) {
    in >> std::ws;
    if (in.peek() != EOF)
        throw serialization::Error("trailing edit input");
}
} // namespace lo6rs::editor
