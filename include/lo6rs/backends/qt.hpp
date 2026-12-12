#pragma once
#include <lo6rs/editor.hpp>
namespace lo6rs::editor {
// Requires a QApplication owned by the host. present() opens a modal inspector.
class CQtBackend final : public CTypedBackend<CQtBackend> {
public:
    void present(CSession&) override;
    std::optional<std::string> prompt(const CProperty&, std::string_view) override;
    std::optional<std::string> promptInferred(const CReflectedPropertyView&,
                                              std::string_view) override;

private:
    std::optional<std::string> promptText(std::string_view, std::string_view);
};
} // namespace lo6rs::editor
