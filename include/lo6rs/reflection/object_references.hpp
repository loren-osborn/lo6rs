/** @file
 * @brief Borrowed, shared and weak object-reference descriptors.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>
#include <lo6rs/reflection/reference_codecs.hpp>

namespace lo6rs {
template <class T>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
class CObjectPointerType final : public CCapabilityType<CObjectPointerType<T>, CNativeType<T*>> {
    using Base = std::remove_const_t<T>;
    ClassAccessor m_pAccessor = &Base::staticClassInfo;
    bool m_bNullable;

public:
    explicit CObjectPointerType(bool nullable_bool) : m_bNullable(nullable_bool) {}
    ObjectReferenceKind capObjectReferenceKind() const noexcept {
        return ObjectReferenceKind::BORROWED;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::POINTER;
    }
    ClassAccessor capClassAccessor() const noexcept {
        return m_pAccessor;
    }
    bool capNullable() const noexcept {
        return m_bNullable;
    }
    const void* capDereference(const void* p_ptr) const {
        return *static_cast<T* const*>(p_ptr);
    }
    const CObject* capObjectTarget(const void* p_ptr) const {
        return *static_cast<T* const*>(p_ptr);
    }
    const CObject* capObjectFromValue(const memory::any& a) const {
        return memory::any_cast<T*>(a);
    }
    bool capPointeeConst() const noexcept {
        return std::is_const_v<T>;
    }
    memory::any capObjectValue(const CObject* obj_ptr, bool read_only_bool = false) const {
        if (obj_ptr && read_only_bool && !std::is_const_v<T>)
            throw std::invalid_argument("read-only object cannot convert to mutable pointer");
        auto p = dynamic_cast<const Base*>(obj_ptr);
        if (obj_ptr && !p)
            throw std::invalid_argument("incompatible object type");
        T* result_ptr;
        if constexpr (std::is_const_v<T>)
            result_ptr = p;
        else
            result_ptr = const_cast<Base*>(p);
        validate(&result_ptr);
        return result_ptr;
    }
    bool equals(const CType& r) const noexcept override {
        auto p = dynamic_cast<const CObjectPointerType*>(&r);
        return p && p->m_bNullable == m_bNullable;
    }
    void validate(const void* p_ptr) const override {
        if (!m_bNullable && !*static_cast<T* const*>(p_ptr))
            throw std::invalid_argument("null object reference");
    }
};
template <class T>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
TypedType<T*> object_pointer_type(bool nullable_bool = true) {
    return make_type<CObjectPointerType<T>>(nullable_bool);
}
// Smart object properties preserve the existing shared control block. Never
// manufacture ownership from a raw address or turn a weak property into a
// long-lived retaining reference in the editor.
template <class T, bool Weak>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
class CSmartObjectType final
    : public CCapabilityType<
          CSmartObjectType<T, Weak>,
          CNativeType<std::conditional_t<Weak, std::weak_ptr<T>, std::shared_ptr<T>>>> {
    using Base = std::remove_const_t<T>;
    using Storage = std::conditional_t<Weak, std::weak_ptr<T>, std::shared_ptr<T>>;
    bool m_bNullable;
    static std::shared_ptr<T> lock(const Storage& p) {
        if constexpr (Weak)
            return p.lock();
        else
            return p;
    }

public:
    explicit CSmartObjectType(bool nullable_bool) : m_bNullable(nullable_bool) {}
    ObjectReferenceKind capObjectReferenceKind() const noexcept {
        return Weak ? ObjectReferenceKind::WEAK : ObjectReferenceKind::SHARED;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::POINTER;
    }
    ClassAccessor capClassAccessor() const noexcept {
        return &Base::staticClassInfo;
    }
    bool capNullable() const noexcept {
        return m_bNullable;
    }
    bool capPointeeConst() const noexcept {
        return std::is_const_v<T>;
    }
    bool equals(const CType& other) const noexcept override {
        auto p = dynamic_cast<const CSmartObjectType*>(&other);
        return p && p->m_bNullable == m_bNullable;
    }
    const void* capDereference(const void* p_ptr) const {
        return capObjectTarget(p_ptr);
    }
    const CObject* capObjectTarget(const void* p_ptr) const {
        return lock(*static_cast<const Storage*>(p_ptr)).get();
    }
    bool capCanFollowUnboundObject() const noexcept {
        return true;
    }
    const CObject* capObjectFromValue(const memory::any& v) const {
        return lock(memory::any_cast<const Storage&>(v)).get();
    }
    void validate(const void* p_ptr) const override {
        if (!m_bNullable && !lock(*static_cast<const Storage*>(p_ptr)))
            throw std::invalid_argument("null or expired smart object reference");
    }
    std::shared_ptr<CObject> capFallbackObject(const memory::any& value) const
        requires(!Weak && !std::is_const_v<T>)
    {
        return memory::any_cast<const Storage&>(value);
    }
    memory::any capFallbackFromObject(const std::shared_ptr<CObject>& value) const
        requires(!Weak && !std::is_const_v<T>)
    {
        // Preserve the incoming control block, including an aliased null.
        auto typed_ptr = std::dynamic_pointer_cast<T>(value);
        if (value && !typed_ptr)
            throw std::invalid_argument("incompatible fallback object");
        if (!value)
            typed_ptr = std::shared_ptr<T>(value, nullptr);
        validate(&typed_ptr);
        return typed_ptr;
    }
    memory::any capObjectValue(const CObject* o_ptr, bool read_only_bool = false) const {
        if (o_ptr && read_only_bool && !std::is_const_v<T>)
            throw std::invalid_argument("read-only object cannot convert to mutable smart pointer");
        std::shared_ptr<T> value;
        if (o_ptr) {
            auto p = dynamic_cast<const Base*>(o_ptr);
            if (!p)
                throw std::invalid_argument("incompatible smart object reference");
            if constexpr (std::is_const_v<T>) {
                auto owner_ptr = o_ptr->weak_from_this().lock();
                if (!owner_ptr)
                    throw std::invalid_argument("object has no shared owner");
                value = std::shared_ptr<T>(std::move(owner_ptr), p);
            } else {
                auto owner_ptr = const_cast<CObject*>(o_ptr)->weak_from_this().lock();
                if (!owner_ptr)
                    throw std::invalid_argument("object has no shared owner");
                value = std::shared_ptr<T>(std::move(owner_ptr), const_cast<Base*>(p));
            }
        }
        Storage storage = value;
        validate(&storage);
        return storage;
    }
};
template <class T> TypedType<std::shared_ptr<T>> shared_object_type(bool nullable_bool = true) {
    return make_type<CSmartObjectType<T, false>>(nullable_bool);
}
template <class T> TypedType<std::weak_ptr<T>> weak_object_type(bool nullable_bool = true) {
    return make_type<CSmartObjectType<T, true>>(nullable_bool);
}
} // namespace lo6rs
