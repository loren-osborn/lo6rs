#pragma once
#include <lo6rs/editor.hpp>
namespace lo6rs::editor {
// Requires a host-owned ImGui context and active frame. Call present() once per
// frame. The host owns platform events, rendering, and frame synchronization.
class ImGuiBackend final : public Backend {
    memory::UnorderedMap<std::string, std::array<char, 4096>> fields_;
    std::array<char, 4096> command_{};
    std::string active_, status_;
    const CObject* selection_{};
    bool open_ = true;

public:
    void present(Session&) override;
    bool open() const noexcept {
        return open_;
    }
};
} // namespace lo6rs::editor
