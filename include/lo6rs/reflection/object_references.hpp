/** @file
 * @brief Borrowed, shared and weak object-reference descriptors.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>
#include <lo6rs/reflection/reference_codecs.hpp>

namespace lo6rs {
template <class T>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
class CObjectPointerType final : public CNativeType<T*> {
    using Base = std::remove_const_t<T>;
    ClassAccessor m_pAccessor = &Base::staticClassInfo;
    bool m_bNullable;

public:
    explicit CObjectPointerType(bool nullable_bool) : m_bNullable(nullable_bool) {}
    ObjectReferenceKind objectReferenceKind() const noexcept override {
        return ObjectReferenceKind::BORROWED;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::POINTER;
    }
    ClassAccessor classAccessor() const noexcept override {
        return m_pAccessor;
    }
    bool nullable() const noexcept override {
        return m_bNullable;
    }
    const void* dereference(const void* p_ptr) const override {
        return *static_cast<T* const*>(p_ptr);
    }
    const CObject* objectTarget(const void* p_ptr) const override {
        return *static_cast<T* const*>(p_ptr);
    }
    const CObject* objectFromValue(const memory::any& a) const override {
        return memory::any_cast<T*>(a);
    }
    bool pointeeConst() const noexcept override {
        return std::is_const_v<T>;
    }
    memory::any objectValue(const CObject* obj_ptr, bool read_only_bool = false) const override {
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
    : public CNativeType<std::conditional_t<Weak, std::weak_ptr<T>, std::shared_ptr<T>>> {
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
    ObjectReferenceKind objectReferenceKind() const noexcept override {
        return Weak ? ObjectReferenceKind::WEAK : ObjectReferenceKind::SHARED;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::POINTER;
    }
    ClassAccessor classAccessor() const noexcept override {
        return &Base::staticClassInfo;
    }
    bool nullable() const noexcept override {
        return m_bNullable;
    }
    bool pointeeConst() const noexcept override {
        return std::is_const_v<T>;
    }
    bool equals(const CType& other) const noexcept override {
        auto p = dynamic_cast<const CSmartObjectType*>(&other);
        return p && p->m_bNullable == m_bNullable;
    }
    const void* dereference(const void* p_ptr) const override {
        return objectTarget(p_ptr);
    }
    const CObject* objectTarget(const void* p_ptr) const override {
        return lock(*static_cast<const Storage*>(p_ptr)).get();
    }
    bool canFollowUnboundObject() const noexcept override {
        return true;
    }
    const CObject* objectFromValue(const memory::any& v) const override {
        return lock(memory::any_cast<const Storage&>(v)).get();
    }
    void validate(const void* p_ptr) const override {
        if (!m_bNullable && !lock(*static_cast<const Storage*>(p_ptr)))
            throw std::invalid_argument("null or expired smart object reference");
    }
    memory::any objectValue(const CObject* o_ptr, bool read_only_bool = false) const override {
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
