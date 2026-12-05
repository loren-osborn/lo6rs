#pragma once
#include <lo6rs/editor.hpp>
namespace lo6rs::editor {
class CNcursesBackend final : public CBackend {
    void* m_pActiveWindow{};

public:
    // Owns the terminal session for the duration of present().
    void present(CSession&) override;
    std::optional<std::string> prompt(const CProperty&, std::string_view) override;
    std::optional<std::string> prompt_inferred(const CReflectedPropertyView&,
                                               std::string_view) override;

private:
    std::optional<std::string> prompt_text(std::string_view, std::string_view);
};
} // namespace lo6rs::editor
