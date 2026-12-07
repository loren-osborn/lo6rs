/** @file
 * @brief Non-persistent native pointer descriptors.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs {
// Native pointers have no persistent identity by default. They are usable in
// method reflection, but not serializable properties unless a codec exists.
template <class T>
    requires((std::is_object_v<T> || std::is_void_v<T>) && !std::is_volatile_v<T>)
class CNativePointerType final : public CCapabilityType<CNativePointerType<T>, CNativeType<T*>> {
    TypedType<std::remove_const_t<T>> m_pElement;
    bool m_bNullable;

public:
    CNativePointerType(TypedType<std::remove_const_t<T>> e, bool nullable_bool)
        : m_pElement(std::move(e)), m_bNullable(nullable_bool) {
        if (!m_pElement)
            throw std::invalid_argument("null pointee descriptor");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::POINTER;
    }
    const CType* capElementType() const noexcept {
        return m_pElement.get();
    }
    bool capNullable() const noexcept {
        return m_bNullable;
    }
    bool capPointeeConst() const noexcept {
        return std::is_const_v<T>;
    }
    bool equals(const CType& r) const noexcept override {
        auto p = dynamic_cast<const CNativePointerType*>(&r);
        return p && p->m_bNullable == m_bNullable && m_pElement->equals(*p->m_pElement);
    }
    void validate(const void* p_ptr) const override {
        if (!m_bNullable && !*static_cast<T* const*>(p_ptr))
            throw std::invalid_argument("null native pointer");
    }
    const void* capDereference(const void* p_ptr) const {
        validate(p_ptr);
        return *static_cast<T* const*>(p_ptr);
    }
};
template <class T>
    requires((std::is_object_v<T> || std::is_void_v<T>) && !std::is_volatile_v<T>)
TypedType<T*> native_pointer_type(TypedType<std::remove_const_t<T>> e, bool nullable_bool = true) {
    return make_type<CNativePointerType<T>>(std::move(e), nullable_bool);
}
} // namespace lo6rs
