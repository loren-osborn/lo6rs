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
    bool m_nullable;

public:
    explicit CObjectPointerType(bool nullable) : m_nullable(nullable) {}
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
        return m_nullable;
    }
    const void* dereference(const void* pP) const override {
        return *static_cast<T* const*>(pP);
    }
    const CObject* objectTarget(const void* pP) const override {
        return *static_cast<T* const*>(pP);
    }
    const CObject* objectFromValue(const memory::any& a) const override {
        return memory::any_cast<T*>(a);
    }
    bool pointeeConst() const noexcept override {
        return std::is_const_v<T>;
    }
    memory::any objectValue(const CObject* pObj, bool read_only = false) const override {
        if (pObj && read_only && !std::is_const_v<T>)
            throw std::invalid_argument("read-only object cannot convert to mutable pointer");
        auto p = dynamic_cast<const Base*>(pObj);
        if (pObj && !p)
            throw std::invalid_argument("incompatible object type");
        T* pResult;
        if constexpr (std::is_const_v<T>)
            pResult = p;
        else
            pResult = const_cast<Base*>(p);
        validate(&pResult);
        return pResult;
    }
    bool equals(const CType& r) const noexcept override {
        auto p = dynamic_cast<const CObjectPointerType*>(&r);
        return p && p->m_nullable == m_nullable;
    }
    void validate(const void* pP) const override {
        if (!m_nullable && !*static_cast<T* const*>(pP))
            throw std::invalid_argument("null object reference");
    }
};
template <class T>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
TypedType<T*> object_pointer_type(bool nullable = true) {
    return make_type<CObjectPointerType<T>>(nullable);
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
    bool m_nullable;
    static std::shared_ptr<T> lock(const Storage& p) {
        if constexpr (Weak)
            return p.lock();
        else
            return p;
    }

public:
    explicit CSmartObjectType(bool nullable) : m_nullable(nullable) {}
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
        return m_nullable;
    }
    bool pointeeConst() const noexcept override {
        return std::is_const_v<T>;
    }
    bool equals(const CType& other) const noexcept override {
        auto p = dynamic_cast<const CSmartObjectType*>(&other);
        return p && p->m_nullable == m_nullable;
    }
    const void* dereference(const void* pP) const override {
        return objectTarget(pP);
    }
    const CObject* objectTarget(const void* pP) const override {
        return lock(*static_cast<const Storage*>(pP)).get();
    }
    bool canFollowUnboundObject() const noexcept override {
        return true;
    }
    const CObject* objectFromValue(const memory::any& v) const override {
        return lock(memory::any_cast<const Storage&>(v)).get();
    }
    void validate(const void* pP) const override {
        if (!m_nullable && !lock(*static_cast<const Storage*>(pP)))
            throw std::invalid_argument("null or expired smart object reference");
    }
    memory::any objectValue(const CObject* pO, bool read_only = false) const override {
        if (pO && read_only && !std::is_const_v<T>)
            throw std::invalid_argument("read-only object cannot convert to mutable smart pointer");
        std::shared_ptr<T> value;
        if (pO) {
            auto p = dynamic_cast<const Base*>(pO);
            if (!p)
                throw std::invalid_argument("incompatible smart object reference");
            if constexpr (std::is_const_v<T>) {
                auto pOwner = pO->weak_from_this().lock();
                if (!pOwner)
                    throw std::invalid_argument("object has no shared owner");
                value = std::shared_ptr<T>(std::move(pOwner), p);
            } else {
                auto pOwner = const_cast<CObject*>(pO)->weak_from_this().lock();
                if (!pOwner)
                    throw std::invalid_argument("object has no shared owner");
                value = std::shared_ptr<T>(std::move(pOwner), const_cast<Base*>(p));
            }
        }
        Storage storage = value;
        validate(&storage);
        return storage;
    }
};
template <class T> TypedType<std::shared_ptr<T>> shared_object_type(bool nullable = true) {
    return make_type<CSmartObjectType<T, false>>(nullable);
}
template <class T> TypedType<std::weak_ptr<T>> weak_object_type(bool nullable = true) {
    return make_type<CSmartObjectType<T, true>>(nullable);
}
} // namespace lo6rs
