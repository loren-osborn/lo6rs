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
    static const auto info_ptr = [] {
        auto builder_ptr = std::make_unique<CClassInfo>(CName{"lo6rs::CEvent", "Event"},
                                                        &CObject::GetStaticClassInfo());
        detail::install_default_bridges<CEvent>(*builder_ptr);
        builder_ptr->setFactory<CEvent>();
        detail::register_native_class(*builder_ptr, true);
        return builder_ptr;
    }();
    return *info_ptr;
}
namespace detail {
[[maybe_unused]] inline const auto* const EVENT_REGISTRATION = &CEvent::GetStaticClassInfo();
}
} // namespace lo6rs
