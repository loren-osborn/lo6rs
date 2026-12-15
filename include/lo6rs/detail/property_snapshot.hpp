/** @file
 * @brief Native property capture/restore shared by reconstruction and editing.
 */
#pragma once
#include <lo6rs/reflection/property.hpp>

namespace lo6rs::detail {
/// Capture the actual native value, including owning resource or object handles.
/// The descriptor and source object are borrowed only for the copy operation.
inline memory::any copy_property_value(const CProperty& property, CObject& object) {
    if (property.supportsResultOperations()) {
        (void)property.address(object);
        CCallStackDebugContext ctx;
        return legacy_property_result(property.copyImpl(object, ctx));
    }
    return property.type().copyValue(property.address(object));
}

/// A saved value borrows its stable descriptor, not an object. The transaction
/// owner chooses the live destination, restore order and failure policy.
struct CPropertySnapshot {
    const CProperty* m_pProperty;
    memory::any m_value;

    static CPropertySnapshot capture(const CProperty& property, CObject& object) {
        return {&property, copy_property_value(property, object)};
    }
    void restore(CObject& object) const {
        m_pProperty->restore(object, m_value);
    }
};
} // namespace lo6rs::detail
