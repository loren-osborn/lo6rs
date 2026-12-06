#include <lo6rs/backends/imgui.hpp>
#include <imgui.h>
struct CSample : lo6rs::CObject {
    int value = 10;
    LO6RS_DECLARE_CLASS(CSample, lo6rs::CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CSample, "Sample", "Sample")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", lo6rs::integer_type<int>(0, 100));
LO6RS_END_CLASS()
int main() {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(800, 600);
    io.DeltaTime = 1.0f / 60;
    io.IniFilename = nullptr;
    unsigned char* pixels;
    int w, h;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &w, &h);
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
    return s.value == 10 && backend.open() ? 0 : 1;
}
