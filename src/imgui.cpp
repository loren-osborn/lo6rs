#include <lo6rs/backends/imgui.hpp>
#include <imgui.h>
namespace lo6rs::editor {
void CImGuiBackend::present(CSession& s) {
    if (!ImGui::GetCurrentContext())
        throw std::logic_error("ImGui backend needs a host context");
    if (!m_open)
        return;
    if (m_pSelection != &s.inspect()) {
        m_pSelection = &s.inspect();
        m_fields.clear();
        m_active.clear();
    }
    CCommandModel model(s, this);
    auto run = [&](std::string_view cmd) {
        auto result = model.execute(cmd);
        m_status = std::move(result.message);
        m_open = result.keep_open;
    };
    if (ImGui::Begin("LO6RS Object Graph", &m_open)) {
        ImGui::TextUnformatted(s.inspect().classInfo().name().human.c_str());
        std::string next_active;
        for (auto& f : s.fields()) {
            ImGui::PushID(f.name.programmatic.c_str());
            ImGui::TextUnformatted(f.name.human.c_str());
            ImGui::SameLine();
            if (s.editable(f.name.programmatic) &&
                s.try_specialized_editor(f.name.programmatic, *this)) {
                ImGui::PopID();
                continue;
            }
            auto& buffer = m_fields[std::string(f.name.programmatic)];
            bool available = true;
            try {
                if (std::string_view(m_active) != f.name.programmatic) {
                    auto text = s.text(f.name.programmatic);
                    if (text.size() >= buffer.size())
                        available = false;
                    else {
                        buffer.fill(0);
                        std::copy(text.begin(), text.end(), buffer.begin());
                    }
                }
            } catch (const std::exception&) {
                available = false;
            }
            if (available) {
                if (ImGui::InputText(
                        "##value", buffer.data(), buffer.size(),
                        ImGuiInputTextFlags_EnterReturnsTrue |
                            (s.editable(f.name.programmatic) ? 0 : ImGuiInputTextFlags_ReadOnly))) {
                    try {
                        s.edit_text(f.name.programmatic, buffer.data());
                        m_status.clear();
                    } catch (const std::exception& e) {
                        m_status = e.what();
                    }
                }
                if (ImGui::IsItemActive())
                    next_active = f.name.programmatic;
            } else
                ImGui::TextUnformatted("<unavailable>");
            ImGui::PopID();
        }
        m_active = std::move(next_active);
        ImGui::Separator();
        for (auto& line : model.rows())
            ImGui::TextUnformatted(line.c_str());
        if (ImGui::Button("Back"))
            run("back");
        ImGui::SameLine();
        if (ImGui::Button("Undo"))
            run("undo");
        ImGui::SameLine();
        if (ImGui::Button("Redo"))
            run("redo");
        if (ImGui::InputText("Command", m_command.data(), m_command.size(),
                             ImGuiInputTextFlags_EnterReturnsTrue)) {
            run(m_command.data());
            m_command.fill(0);
        }
        ImGui::TextUnformatted(m_status.c_str());
    }
    ImGui::End();
}
} // namespace lo6rs::editor
