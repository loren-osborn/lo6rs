#pragma once
#include <lorrs/editor.hpp>
namespace lorrs::editor {
class NcursesBackend final : public Backend {
    void* active_window_{};
public:
    // Owns the terminal session for the duration of present().
    void present(Session&) override;
    std::optional<std::string> prompt(const CProperty&,std::string_view)override;
};
}
