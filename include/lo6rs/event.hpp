/** @file
 * @brief Reflected event base for explicitly delivered application events.
 */
#pragma once
#include <lo6rs/event_listener.hpp>
#include <lo6rs/reflection/macros.hpp>

namespace lo6rs {
/** An ordinary reflected object that can be serialized by a selected format.
 * Derived events declare their own reflected class and payload properties.
 * Reconstructing an event never delivers it to a listener automatically.
 */
class CEvent : public CObject {
    LO6RS_DECLARE_CLASS(CEvent, CObject);
};

inline const CClassInfo& CEvent::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto builder_ptr = std::make_unique<CNormalClassInfo>(&info_ptr, CName{"lo6rs::CEvent", "Event"},
                                                    &CObject::GetStaticClassInfo, &CEvent::GetStaticClassInfo);
    detail::install_default_bridges<CEvent>(*builder_ptr);
    builder_ptr->setFactory<CEvent>();
    detail::register_native_class(*builder_ptr, true);
    owner_ptr = std::move(builder_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
namespace detail {
[[maybe_unused]] inline const bool EVENT_REGISTRATION = ((void)CEvent::GetStaticClassInfo(), true);
}
} // namespace lo6rs
