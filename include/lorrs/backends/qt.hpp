#pragma once
#include <lorrs/editor.hpp>
namespace lorrs::editor {
// Requires a QApplication owned by the host. present() opens a modal inspector.
class QtBackend final : public Backend { public: void present(Session&) override; std::optional<std::string> prompt(const CProperty&,std::string_view) override; };
}
