/** @file
 * @brief Native property capture/restore shared by reconstruction and editing.
 */
#pragma once
#include <lo6rs/reflection/property.hpp>

namespace lo6rs::detail {
/// Capture the actual native value, including owning resource or object handles.
/// The descriptor and source object are borrowed only for the copy operation.
[[nodiscard]] inline CResult<memory::any> copy_property_value_impl(
    const CProperty& property, const CObject& object, CCallStackDebugContext& ctx) {
    return property.copyImpl(object, ctx);
}
#if LO6RS_HAS_EXCEPTIONS
inline memory::any copy_property_value(const CProperty& property, CObject& object) {
    if (property.supportsResultOperations()) {
        (void)property.address(object);
        CCallStackDebugContext ctx;
        return legacy_property_result(copy_property_value_impl(property, object, ctx));
    }
    return property.type().copyValue(property.address(object));
}

#endif

/// A saved value borrows its stable descriptor, not an object. The transaction
/// owner chooses the live destination, restore order and failure policy.
struct CPropertySnapshot {
    const CProperty* m_pProperty;
    memory::any m_value;

    /// Capture only through an explicitly migrated property contract; never
    /// invoke a legacy custom descriptor from a result operation.
    [[nodiscard]] static CResult<CPropertySnapshot> captureImpl(
        const CProperty& property, const CObject& object, CCallStackDebugContext& ctx) {
        auto value = copy_property_value_impl(property, object, ctx);
        if (value.encounteredError())
            return CResult<CPropertySnapshot>::propagateFailure(value);
        return CPropertySnapshot{&property, take_fresh_success(std::move(value))};
    }
    [[nodiscard]] CResult<std::monostate> restoreImpl(CObject& object, CCallStackDebugContext& ctx) const {
        return m_pProperty->restoreImpl(object, m_value, ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    static CPropertySnapshot capture(const CProperty& property, CObject& object) {
        if (property.supportsResultOperations()) {
            // Preserve historical storage-error exception categories at this adapter.
            (void)property.address(object);
            CCallStackDebugContext ctx;
            return legacy_property_result(captureImpl(property, object, ctx));
        }
        return {&property, copy_property_value(property, object)};
    }
    void restore(CObject& object) const {
        if (m_pProperty->supportsResultOperations()) {
            (void)m_pProperty->address(object);
            CCallStackDebugContext ctx;
            (void)legacy_property_result(restoreImpl(object, ctx));
        } else
            m_pProperty->restore(object, m_value);
    }
#endif
};
} // namespace lo6rs::detail
