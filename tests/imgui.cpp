#include <lo6rs/backends/imgui.hpp>
#include <imgui.h>
#include "editor_backend_fixture.hpp"

int main() {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(800, 600);
    io.DeltaTime = 1.0f / 60;
    io.IniFilename = nullptr;
    unsigned char* pixels_ptr;
    int w, h;
    io.Fonts->GetTexDataAsRGBA32(&pixels_ptr, &w, &h);
    CSample s;
    lo6rs::editor::CSession session;
    session.select(s);
    lo6rs::editor::CImGuiBackend backend;
    for (int i = 0; i < 2; ++i) {
        ImGui::NewFrame();
        session.present(backend);
        ImGui::Render();
        if (!ImGui::GetDrawData()) {
            ImGui::DestroyContext();
            return 1;
        }
    }
    ImGui::DestroyContext();
    return s.m_value == 10 && backend.open() ? 0 : 1;
}
