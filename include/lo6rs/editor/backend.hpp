/** @file
 * @brief Borrowed UI backend contract for reflected editing.
 */
#pragma once
#include <ilcpl/type_identity.hpp>
#include <concepts>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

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
    /// Backend-specific editor dispatch is opt-in; ordinary backends are generic.
    virtual std::optional<ilcpl::CTypeId> editorType() const noexcept {
        return std::nullopt;
    }
    // A UI-independent editor may use the backend's common text prompt.
    // Returning no value means cancel or unavailable; an immediate-mode UI
    // can instead provide its normal inline serialized-value control.
    virtual std::optional<std::string> prompt(const CProperty&, std::string_view) {
        return std::nullopt;
    }
    virtual std::optional<std::string> promptInferred(const CReflectedPropertyView&,
                                                      std::string_view) {
        return std::nullopt;
    }
};
/// Explicit identity for a concrete, final backend; never inherited by a different leaf.
/// Base may provide reusable backend behavior, but must not already be typed.
template <class Derived, class Base = CBackend>
    requires std::derived_from<Base, CBackend>
class CTypedBackend : public Base {
    friend Derived;
    template <class... Args> explicit CTypedBackend(Args&&... args)
        : Base(std::forward<Args>(args)...) {
        static_assert(std::is_final_v<Derived>, "typed editor backends must be final");
    }
    CTypedBackend(const CTypedBackend&) = default;
    CTypedBackend(CTypedBackend&&) = default;
    CTypedBackend& operator=(const CTypedBackend&) = default;
    CTypedBackend& operator=(CTypedBackend&&) = default;

public:
    using Lo6rsBackendBase = Base;
    std::optional<ilcpl::CTypeId> editorType() const noexcept final {
        return ilcpl::type_id<Derived>();
    }
};

/// Only explicitly identified concrete leaves support type-specific registration.
template <class UI>
concept TypedBackend = std::is_final_v<UI> && requires {
    typename UI::Lo6rsBackendBase;
    requires std::derived_from<UI, CTypedBackend<UI, typename UI::Lo6rsBackendBase>>;
};
} // namespace editor
} // namespace lo6rs
