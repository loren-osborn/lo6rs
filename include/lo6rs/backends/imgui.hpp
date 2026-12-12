#pragma once
#include <lo6rs/editor.hpp>
namespace lo6rs::editor {
// Requires a host-owned ImGui context and active frame. Call present() once per
// frame. The host owns platform events, rendering, and frame synchronization.
class CImGuiBackend final : public CTypedBackend<CImGuiBackend> {
    memory::UnorderedMap<std::string, std::array<char, 4096>> m_fields;
    std::array<char, 4096> m_command{};
    std::string m_active, m_status;
    const CObject* m_pSelection{};
    bool m_bOpen = true;

public:
    void present(CSession&) override;
    bool open() const noexcept {
        return m_bOpen;
    }
};
} // namespace lo6rs::editor
