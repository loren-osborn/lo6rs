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
class CNativePointerType final : public CNativeType<T*> {
    TypedType<std::remove_const_t<T>> element_;
    bool nullable_;

public:
    CNativePointerType(TypedType<std::remove_const_t<T>> e, bool nullable)
        : element_(std::move(e)), nullable_(nullable) {
        if (!element_)
            throw std::invalid_argument("null pointee descriptor");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::POINTER;
    }
    const CType* element_type() const noexcept override {
        return element_.get();
    }
    bool nullable() const noexcept override {
        return nullable_;
    }
    bool pointee_const() const noexcept override {
        return std::is_const_v<T>;
    }
    bool equals(const CType& r) const noexcept override {
        auto p = dynamic_cast<const CNativePointerType*>(&r);
        return p && p->nullable_ == nullable_ && element_->equals(*p->element_);
    }
    void validate(const void* p) const override {
        if (!nullable_ && !*static_cast<T* const*>(p))
            throw std::invalid_argument("null native pointer");
    }
    const void* dereference(const void* p) const override {
        validate(p);
        return *static_cast<T* const*>(p);
    }
};
template <class T>
    requires((std::is_object_v<T> || std::is_void_v<T>) && !std::is_volatile_v<T>)
TypedType<T*> native_pointer_type(TypedType<std::remove_const_t<T>> e, bool nullable = true) {
    return make_type<CNativePointerType<T>>(std::move(e), nullable);
}
} // namespace lo6rs
