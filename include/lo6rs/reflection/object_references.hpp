/** @file
 * @brief Borrowed, shared and weak object-reference descriptors.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>
#include <lo6rs/reflection/reference_codecs.hpp>

namespace lo6rs {
template <class T>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
class CObjectPointerType final
    : public CCapabilityType<CObjectPointerType<T>, CNativeTypeBase<T*>> {
    using Base = std::remove_const_t<T>;
    ClassAccessor m_pAccessor = &Base::GetStaticClassInfo;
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
    const void* capDereference(const void* ptr) const {
        return *static_cast<T* const*>(ptr);
    }
    const CObject* capObjectTarget(const void* ptr) const {
        return *static_cast<T* const*>(ptr);
    }
    CResult<const CObject*> capObjectFromValueImpl(const memory::any& a,
                                                   CCallStackDebugContext& ctx) const {
        const auto* value_ptr = memory::any_cast<T*>(&a);
        if (!value_ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                   "wrong boxed object pointer type"));
        return *value_ptr;
    }
    const CObject* capObjectFromValue(const memory::any& a) const {
        CCallStackDebugContext ctx;
        return detail::legacy_property_result(capObjectFromValueImpl(a, ctx));
    }
    bool capPointeeConst() const noexcept {
        return std::is_const_v<T>;
    }
    CResult<memory::any> capObjectValueImpl(const CObject* obj_ptr, bool read_only_bool,
                                            CCallStackDebugContext& ctx) const {
        if (obj_ptr && read_only_bool && !std::is_const_v<T>)
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION,
                                   "read-only object cannot convert to mutable pointer"));
        auto p = object_cast<const Base>(obj_ptr);
        if (obj_ptr && !p)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "incompatible object type"));
        T* result_ptr;
        if constexpr (std::is_const_v<T>)
            result_ptr = p;
        else
            result_ptr = const_cast<Base*>(p);
        const auto valid = validateImpl(&result_ptr, ctx);
        if (valid.encounteredError())
            return CResult<memory::any>::propagateFailure(valid);
        return memory::any(result_ptr);
    }
    memory::any capObjectValue(const CObject* obj_ptr, bool read_only_bool = false) const {
        CCallStackDebugContext ctx;
        auto result = capObjectValueImpl(obj_ptr, read_only_bool, ctx);
        if (result.encounteredError())
            throw std::invalid_argument(result.getError()->what());
        return detail::take_fresh_success(std::move(result));
    }
    bool equals(const CType& r) const noexcept override {
        auto p = object_cast<const CObjectPointerType>(&r);
        return p && p->m_bNullable == m_bNullable;
    }
    bool supportsResultValueOperations() const noexcept override {
        return true;
    }
    CType::OperationResult validateImpl(const void* ptr,
                                        CCallStackDebugContext& ctx) const override {
        if (!ptr)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null object pointer storage"));
        if (!m_bNullable && !*static_cast<T* const*>(ptr))
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "null object reference"));
        return std::monostate{};
    }
    CResult<memory::any> defaultValueImpl(CCallStackDebugContext& ctx) const override {
        T* value_ptr = nullptr;
        const auto valid = validateImpl(&value_ptr, ctx);
        if (valid.encounteredError())
            return CResult<memory::any>::propagateFailure(valid);
        return memory::any(value_ptr);
    }
    void validate(const void* ptr) const override {
        CCallStackDebugContext ctx;
        const auto valid = validateImpl(ptr, ctx);
        if (valid.encounteredError())
            throw std::invalid_argument(valid.getError()->what());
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
          CNativeTypeBase<std::conditional_t<Weak, std::weak_ptr<T>, std::shared_ptr<T>>>> {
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
        return &Base::GetStaticClassInfo;
    }
    bool capNullable() const noexcept {
        return m_bNullable;
    }
    bool capPointeeConst() const noexcept {
        return std::is_const_v<T>;
    }
    bool equals(const CType& other) const noexcept override {
        auto p = object_cast<const CSmartObjectType>(&other);
        return p && p->m_bNullable == m_bNullable;
    }
    const void* capDereference(const void* ptr) const {
        return capObjectTarget(ptr);
    }
    const CObject* capObjectTarget(const void* ptr) const {
        return lock(*static_cast<const Storage*>(ptr)).get();
    }
    bool capCanFollowUnboundObject() const noexcept {
        return true;
    }
    CResult<const CObject*> capObjectFromValueImpl(const memory::any& v,
                                                   CCallStackDebugContext& ctx) const {
        const auto* value_ptr = memory::any_cast<Storage>(&v);
        if (!value_ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                   "wrong boxed smart object reference type"));
        return lock(*value_ptr).get();
    }
    const CObject* capObjectFromValue(const memory::any& v) const {
        CCallStackDebugContext ctx;
        return detail::legacy_property_result(capObjectFromValueImpl(v, ctx));
    }
    bool supportsResultValueOperations() const noexcept override {
        return true;
    }
    CType::OperationResult validateImpl(const void* ptr,
                                        CCallStackDebugContext& ctx) const override {
        if (!ptr)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null smart object storage"));
        if (!m_bNullable && !lock(*static_cast<const Storage*>(ptr)))
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION,
                                   "null or expired smart object reference"));
        return std::monostate{};
    }
    CResult<memory::any> defaultValueImpl(CCallStackDebugContext& ctx) const override {
        const Storage value{};
        const auto valid = validateImpl(&value, ctx);
        if (valid.encounteredError())
            return CResult<memory::any>::propagateFailure(valid);
        return memory::any(value);
    }
    void validate(const void* ptr) const override {
        CCallStackDebugContext ctx;
        const auto valid = validateImpl(ptr, ctx);
        if (valid.encounteredError())
            throw std::invalid_argument(valid.getError()->what());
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
        auto typed_ptr = shared_object_cast<T>(value);
        if (value && !typed_ptr)
            throw std::invalid_argument("incompatible fallback object");
        if (!value)
            typed_ptr = std::shared_ptr<T>(value, nullptr);
        validate(&typed_ptr);
        return typed_ptr;
    }
    CResult<memory::any> capObjectValueImpl(const CObject* o_ptr, bool read_only_bool,
                                            CCallStackDebugContext& ctx) const {
        if (o_ptr && read_only_bool && !std::is_const_v<T>)
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION,
                                   "read-only object cannot convert to mutable smart pointer"));
        std::shared_ptr<T> value;
        if (o_ptr) {
            auto p = object_cast<const Base>(o_ptr);
            if (!p)
                LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION,
                                       "incompatible smart object reference"));
            if constexpr (std::is_const_v<T>) {
                auto owner_ptr = o_ptr->weak_from_this().lock();
                if (!owner_ptr)
                    LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION,
                                           "object has no shared owner"));
                value = std::shared_ptr<T>(std::move(owner_ptr), p);
            } else {
                auto owner_ptr = const_cast<CObject*>(o_ptr)->weak_from_this().lock();
                if (!owner_ptr)
                    LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION,
                                           "object has no shared owner"));
                value = std::shared_ptr<T>(std::move(owner_ptr), const_cast<Base*>(p));
            }
        }
        Storage storage = value;
        const auto valid = validateImpl(&storage, ctx);
        if (valid.encounteredError())
            return CResult<memory::any>::propagateFailure(valid);
        return memory::any(storage);
    }
    memory::any capObjectValue(const CObject* o_ptr, bool read_only_bool = false) const {
        CCallStackDebugContext ctx;
        auto result = capObjectValueImpl(o_ptr, read_only_bool, ctx);
        if (result.encounteredError())
            throw std::invalid_argument(result.getError()->what());
        return detail::take_fresh_success(std::move(result));
    }
};
template <class T> TypedType<std::shared_ptr<T>> shared_object_type(bool nullable_bool = true) {
    return make_type<CSmartObjectType<T, false>>(nullable_bool);
}
template <class T> TypedType<std::weak_ptr<T>> weak_object_type(bool nullable_bool = true) {
    return make_type<CSmartObjectType<T, true>>(nullable_bool);
}
} // namespace lo6rs
