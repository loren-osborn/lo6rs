#include <lo6rs/reflection/object_base.hpp>

// The identity used by the virtual query must be the same in every TU.
lo6rs::detail::CNativeClassId peer_object_identity() noexcept {
    return lo6rs::detail::native_class_id<lo6rs::CObject>();
}
const lo6rs::CObject* peer_object_cast(const lo6rs::CObject* ptr) noexcept {
    return lo6rs::object_cast<lo6rs::CObject>(ptr);
}
