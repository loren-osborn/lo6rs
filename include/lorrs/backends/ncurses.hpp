#pragma once
#include <lorrs/editor.hpp>
namespace lorrs::editor {
class NcursesBackend final : public Backend {
public:
    // Owns the terminal session for the duration of present().
    void present(Session&) override;
};
}
