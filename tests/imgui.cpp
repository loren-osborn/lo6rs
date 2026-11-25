#include <lorrs/backends/imgui.hpp>
#include <imgui.h>
struct Sample:lorrs::CObject {int value=10;LORRS_DECLARE_CLASS(Sample,lorrs::CObject);};
LORRS_BEGIN_CLASS(Sample,"Sample") LORRS_PROPERTY(value,"Value",lorrs::integer_type<int>(0,100)); LORRS_END_CLASS()
int main(){IMGUI_CHECKVERSION();ImGui::CreateContext();auto& io=ImGui::GetIO();io.DisplaySize=ImVec2(800,600);io.DeltaTime=1.0f/60;io.IniFilename=nullptr;unsigned char* pixels;int w,h;io.Fonts->GetTexDataAsRGBA32(&pixels,&w,&h);Sample s;lorrs::editor::Session session;session.select(s);lorrs::editor::ImGuiBackend backend;
    for(int i=0;i<2;++i){ImGui::NewFrame();session.present(backend);ImGui::Render();if(!ImGui::GetDrawData()){ImGui::DestroyContext();return 1;}}
    ImGui::DestroyContext();return s.value==10&&backend.open()?0:1;
}
