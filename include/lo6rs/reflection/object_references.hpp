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
    ClassAccessor accessor_ = &Base::static_class_info;
    bool nullable_;

public:
    explicit CObjectPointerType(bool nullable) : nullable_(nullable) {}
    ObjectReferenceKind object_reference_kind() const noexcept override {
        return ObjectReferenceKind::borrowed;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::pointer;
    }
    ClassAccessor class_accessor() const noexcept override {
        return accessor_;
    }
    bool nullable() const noexcept override {
        return nullable_;
    }
    const void* dereference(const void* p) const override {
        return *static_cast<T* const*>(p);
    }
    const CObject* object_target(const void* p) const override {
        return *static_cast<T* const*>(p);
    }
    const CObject* object_from_value(const memory::any& a) const override {
        return memory::any_cast<T*>(a);
    }
    bool pointee_const() const noexcept override {
        return std::is_const_v<T>;
    }
    memory::any object_value(const CObject* obj, bool read_only = false) const override {
        if (obj && read_only && !std::is_const_v<T>)
            throw std::invalid_argument("read-only object cannot convert to mutable pointer");
        auto p = dynamic_cast<const Base*>(obj);
        if (obj && !p)
            throw std::invalid_argument("incompatible object type");
        T* result;
        if constexpr (std::is_const_v<T>)
            result = p;
        else
            result = const_cast<Base*>(p);
        validate(&result);
        return result;
    }
    bool equals(const CType& r) const noexcept override {
        auto p = dynamic_cast<const CObjectPointerType*>(&r);
        return p && p->nullable_ == nullable_;
    }
    void validate(const void* p) const override {
        if (!nullable_ && !*static_cast<T* const*>(p))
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
    bool nullable_;
    static std::shared_ptr<T> lock(const Storage& p) {
        if constexpr (Weak)
            return p.lock();
        else
            return p;
    }

public:
    explicit CSmartObjectType(bool nullable) : nullable_(nullable) {}
    ObjectReferenceKind object_reference_kind() const noexcept override {
        return Weak ? ObjectReferenceKind::weak : ObjectReferenceKind::shared;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::pointer;
    }
    ClassAccessor class_accessor() const noexcept override {
        return &Base::static_class_info;
    }
    bool nullable() const noexcept override {
        return nullable_;
    }
    bool pointee_const() const noexcept override {
        return std::is_const_v<T>;
    }
    bool equals(const CType& other) const noexcept override {
        auto p = dynamic_cast<const CSmartObjectType*>(&other);
        return p && p->nullable_ == nullable_;
    }
    const void* dereference(const void* p) const override {
        return object_target(p);
    }
    const CObject* object_target(const void* p) const override {
        return lock(*static_cast<const Storage*>(p)).get();
    }
    bool can_follow_unbound_object() const noexcept override {
        return true;
    }
    const CObject* object_from_value(const memory::any& v) const override {
        return lock(memory::any_cast<const Storage&>(v)).get();
    }
    void validate(const void* p) const override {
        if (!nullable_ && !lock(*static_cast<const Storage*>(p)))
            throw std::invalid_argument("null or expired smart object reference");
    }
    memory::any object_value(const CObject* o, bool read_only = false) const override {
        if (o && read_only && !std::is_const_v<T>)
            throw std::invalid_argument("read-only object cannot convert to mutable smart pointer");
        std::shared_ptr<T> value;
        if (o) {
            auto p = dynamic_cast<const Base*>(o);
            if (!p)
                throw std::invalid_argument("incompatible smart object reference");
            if constexpr (std::is_const_v<T>) {
                auto owner = o->weak_from_this().lock();
                if (!owner)
                    throw std::invalid_argument("object has no shared owner");
                value = std::shared_ptr<T>(std::move(owner), p);
            } else {
                auto owner = const_cast<CObject*>(o)->weak_from_this().lock();
                if (!owner)
                    throw std::invalid_argument("object has no shared owner");
                value = std::shared_ptr<T>(std::move(owner), const_cast<Base*>(p));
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
