/** @file
 * @brief Native object dynamic-property operations.
 */
#pragma once
#include <lo6rs/reflection/generic_properties.hpp>
#include <lo6rs/reflection/dynamic_properties.hpp>
#include <typeinfo>

namespace lo6rs {
namespace detail {
// Existing throwing callers preserve their bad-cast failure contract during
// the RTTI migration. Replace with structured failures in the exception pass.
template <class T, class S> decltype(auto) require_object_cast(S& object) {
    static_assert(DeclaredNativeCast<std::remove_const_t<T>>,
                  "declare the native target with LO6RS_DECLARE_NATIVE_CAST");
    auto* ptr = object_cast<T>(std::addressof(object));
    if (!ptr)
        throw std::bad_cast();
    return *ptr;
}
} // namespace detail
inline std::span<const CDynamicProperty> CObject::dynamicProperties() const noexcept {
    return m_pDynamic ? std::span<const CDynamicProperty>(
                            static_cast<const CDynamicPropertyBag&>(*m_pDynamic).entries())
                      : std::span<const CDynamicProperty>{};
}
inline const CDynamicProperty& CObject::dynamicProperty(std::string_view key) const {
    if (!m_pDynamic)
        throw std::out_of_range("unknown dynamic property");
    return static_cast<const CDynamicPropertyBag&>(*m_pDynamic).at(key);
}
inline CDynamicPropertyBag CObject::dynamicSnapshot() const {
    return m_pDynamic ? static_cast<const CDynamicPropertyBag&>(*m_pDynamic)
                      : CDynamicPropertyBag{};
}
inline std::unique_ptr<CDynamicPropertyBag> CObject::copyDynamicData() const {
    return m_pDynamic ? std::make_unique<CDynamicPropertyBag>(
                            static_cast<const CDynamicPropertyBag&>(*m_pDynamic))
                      : nullptr;
}
// Trusted transaction rollback, analogous to replace_generic_data.
inline void CObject::replaceDynamicData(std::unique_ptr<CDynamicPropertyBag> data_ptr) noexcept {
    m_pDynamic = std::move(data_ptr);
}
inline void CObject::addDynamicProperty(std::string_view key, std::string_view tag,
                                        const memory::any& value) {
    auto next = dynamicSnapshot();
    next.add(key, tag, value);
    setDynamicProperties(std::move(next));
}
inline void CObject::setDynamicProperty(std::string_view key, const memory::any& value) {
    auto next = dynamicSnapshot();
    next.set(key, value);
    setDynamicProperties(std::move(next));
}
inline void CObject::eraseDynamicProperty(std::string_view key) {
    auto next = dynamicSnapshot();
    next.erase(key);
    setDynamicProperties(std::move(next));
}
inline void CObject::renameDynamicProperty(std::string_view key, std::string_view replacement) {
    auto next = dynamicSnapshot();
    next.rename(key, replacement);
    setDynamicProperties(std::move(next));
}
} // namespace lo6rs
