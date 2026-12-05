/** @file
 * @brief Borrowed UI backend contract for reflected editing.
 */
#pragma once
#include <optional>
#include <string>
#include <string_view>

namespace lo6rs {
class CProperty;
class CReflectedPropertyView;
namespace editor {
class CSession;
/// UI interface; a Session never owns its backend.
class CBackend {
public:
    virtual ~CBackend() = default;
    virtual void present(CSession&) = 0;
    // A UI-independent editor may use the backend's common text prompt.
    // Returning no value means cancel or unavailable; an immediate-mode UI
    // can instead provide its normal inline serialized-value control.
    virtual std::optional<std::string> prompt(const CProperty&, std::string_view) {
        return std::nullopt;
    }
    virtual std::optional<std::string> prompt_inferred(const CReflectedPropertyView&,
                                                       std::string_view) {
        return std::nullopt;
    }
};
} // namespace editor
} // namespace lo6rs
