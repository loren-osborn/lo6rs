/** @file
 * @brief Interactive input/output-stream implementation of the editor backend.
 */
#pragma once
#include <lo6rs/editor/command_model.hpp>

namespace lo6rs::editor {
/// Reusable stream behavior for generic or custom typed backends.
class CStreamBackendBase : public CBackend {
    std::istream& m_in;
    std::ostream& m_out;

public:
    CStreamBackendBase(std::istream& in, std::ostream& out) : m_in(in), m_out(out) {}
    std::optional<std::string> prompt(const CProperty& p, std::string_view current) override {
        return promptText(p.name().m_human, current);
    }
    std::optional<std::string> promptInferred(const CReflectedPropertyView& p,
                                              std::string_view current) override {
        return promptText(p.name().m_human, current);
    }
    void present(CSession& s) override {
        CCommandModel model(s, this);
        for (std::string line;;) {
            for (auto& row : model.rows())
                m_out << row << '\n';
            m_out << CCommandModel::HELP << '\n';
            if (!std::getline(m_in, line))
                return;
            auto result = model.execute(line);
            if (!result.m_bKeepOpen)
                return;
            if (!result.m_message.empty())
                m_out << result.m_message << '\n';
        }
    }

private:
    std::optional<std::string> promptText(std::string_view name, std::string_view current) {
        m_out << name << " [" << current << "]: ";
        std::string v;
        if (!std::getline(m_in, v))
            return std::nullopt;
        return v;
    }
};
/// Standard stream backend, with an exact identity for specialized editors.
class CStreamBackend final : public CTypedBackend<CStreamBackend, CStreamBackendBase> {
public:
    CStreamBackend(std::istream& in, std::ostream& out) : CTypedBackend(in, out) {}
};
} // namespace lo6rs::editor
