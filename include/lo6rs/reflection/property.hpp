/** @file
 * @brief Native and runtime property descriptors, address and setter contracts.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>
#include <lo6rs/reflection/object.hpp>

namespace lo6rs {
enum class PropertyPresentation { NORMAL, NON_EDITABLE, HIDDEN };
namespace detail {
// Only authoritative runtime bridges implement this storage contract. A slot
// is identified by its published property descriptor, not its name or offset.
class CRuntimePropertyAccess {
    friend class ::lo6rs::CProperty;
    virtual CResult<void*> runtimeAddressImpl(const CProperty&, CCallStackDebugContext&) = 0;
    virtual CResult<const void*> runtimeAddressImpl(const CProperty&,
                                                    CCallStackDebugContext&) const = 0;

protected:
    virtual ~CRuntimePropertyAccess() = default;
};
} // namespace detail
/** Reflected member or authoritative runtime slot.
 * Address access borrows live native storage; assign/restore respect a managed
 * setter when supplied, rather than bypassing retention or application checks.
 */
class CProperty : public CObject {
    friend class CClassInfo;
    friend struct detail::CSelfReflectionBuilder;
    MetadataValues m_metadata;
    CName m_name;
    TypePtr m_pType;
    TypePtr m_pFieldType;
    TypePtr m_pInteractionType;
    PropertyPresentation m_presentation;
    std::function<void*(CObject&)> m_mutable;
    std::function<const void*(const CObject&)> m_constAddress;
    std::function<void(CObject&, const memory::any&)> m_setter;
    using Status = CType::OperationResult;
    std::function<Status(CObject&, const memory::any&, CCallStackDebugContext&)> m_resultSetter;
    // Native-property constraint, independent of the reusable CType and its codecs.
    std::function<void(const void*)> m_constraint;
    std::function<Status(const void*, CCallStackDebugContext&)> m_resultConstraint;
    const void* (*m_pConstraintAddress)(const memory::any&) = nullptr;
    bool m_bRuntime = false;

    void validateConstraintBoxed(const memory::any& value) const {
        if (hasConstraint()) {
            const auto* ptr = m_pConstraintAddress(value);
            if (!ptr)
                throw memory::bad_any_cast();
            validateConstraintNative(ptr);
        }
    }
    void validateConstraintNative(const void* ptr) const {
        if (m_resultConstraint) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(m_resultConstraint(ptr, ctx));
        } else if (m_constraint)
            m_constraint(ptr);
    }
    struct CCheckedDefinition {};
    static Status validateDefinitionImpl(const CName& name, const TypePtr& type,
                                         PropertyPresentation presentation,
                                         CCallStackDebugContext& ctx) {
        if (auto valid = name.validateImpl(ctx); valid.encounteredError())
            return valid;
        if (!type)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null type descriptor"));
        if (presentation != PropertyPresentation::NORMAL &&
            presentation != PropertyPresentation::NON_EDITABLE &&
            presentation != PropertyPresentation::HIDDEN)
            LO6RS_FAIL(
                ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "invalid property presentation"));
        return std::monostate{};
    }
    CProperty(CCheckedDefinition, CName name, TypePtr type_ptr, PropertyPresentation presentation,
              bool runtime)
        : CObject(ReflectionAccess::DEFINITION), m_name(std::move(name)),
          m_pType(std::move(type_ptr)), m_presentation(presentation), m_bRuntime(runtime) {}

    template <class C, class T, class Getter>
    static CProperty checkedReadOnly(CName name, TypedType<T> type_ptr, Getter getter) {
        CProperty result(CCheckedDefinition{}, std::move(name), std::move(type_ptr),
                         PropertyPresentation::NON_EDITABLE, false);
        result.m_constAddress = [getter = std::move(getter)](const CObject& object) -> const void* {
            const auto* owner_ptr = object_cast<const C>(&object);
            return owner_ptr ? std::addressof(std::invoke(getter, *owner_ptr)) : nullptr;
        };
        return result;
    }

public:
    static const CClassInfo& GetStaticClassInfo() {
        return detail::descriptor_class<CProperty>();
    }
    LO6RS_DECLARE_NATIVE_CAST(CProperty, CObject);
    const CClassInfo& GetClassInfo() const override {
        return GetStaticClassInfo();
    }
    /// An actual stable const subobject, not a computed temporary or writable member.
    template <class C, class T, class Getter>
        requires std::derived_from<C, CObject> &&
                 std::same_as<std::invoke_result_t<Getter, const C&>, const T&>
    static CProperty readOnlyMember(CName name, TypedType<T> type_ptr, Getter getter) {
        CCallStackDebugContext ctx;
        auto valid =
            validateDefinitionImpl(name, type_ptr, PropertyPresentation::NON_EDITABLE, ctx);
        if (valid.encounteredError())
            throw std::invalid_argument(valid.getError()->what());
        return checkedReadOnly<C, T>(std::move(name), std::move(type_ptr), std::move(getter));
    }
    bool readOnly() const noexcept {
        return !m_bRuntime && !m_mutable;
    }

private:
    template <class C, class T>
        requires std::derived_from<C, CObject> && (!std::is_const_v<T>)
    CProperty(CCheckedDefinition, CName name, T C::* member_ptr, TypedType<T> type,
              PropertyPresentation presentation)
        : CProperty(CCheckedDefinition{}, std::move(name), std::move(type), presentation, false) {
        m_mutable = [member_ptr](CObject& obj) -> void* {
            auto* owner_ptr = object_cast<C>(&obj);
            return owner_ptr ? std::addressof(owner_ptr->*member_ptr) : nullptr;
        };
        m_constAddress = [member_ptr](const CObject& obj) -> const void* {
            const auto* owner_ptr = object_cast<const C>(&obj);
            return owner_ptr ? std::addressof(owner_ptr->*member_ptr) : nullptr;
        };
    }
    template <class C, class T, class Setter> void attachSetter(Setter setter) {
        if constexpr (std::is_invocable_r_v<Status, const Setter&, C&, const T&,
                                            CCallStackDebugContext&>) {
            m_resultSetter = [setter = std::move(setter)](CObject& obj, const memory::any& value,
                                                          CCallStackDebugContext& ctx) -> Status {
                auto* owner_ptr = object_cast<C>(&obj);
                if (!owner_ptr)
                    LO6RS_FAIL(ctx,
                               CError(ErrorCode::INVALID_PROPERTY_STORAGE, "wrong property owner"));
                const auto* value_ptr = memory::any_cast<T>(&value);
                if (!value_ptr)
                    LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                           "wrong boxed native type"));
                return std::invoke(setter, *owner_ptr, *value_ptr, ctx);
            };
        } else {
            m_setter = [setter = std::move(setter)](CObject& obj, const memory::any& value) {
                std::invoke(setter, lo6rs::detail::require_object_cast<C>(obj),
                            memory::any_cast<const T&>(value));
            };
        }
    }

public:
    template <class C, class T>
        requires std::derived_from<C, CObject> && (!std::is_const_v<T>)
    CProperty(CName name, T C::* member_ptr, TypedType<T> type,
              PropertyPresentation presentation = PropertyPresentation::NORMAL)
        : CProperty(CCheckedDefinition{}, std::move(name), member_ptr, std::move(type),
                    presentation) {
        CCallStackDebugContext ctx;
        const auto valid = validateDefinitionImpl(m_name, m_pType, presentation, ctx);
        if (valid.encounteredError())
            throw std::invalid_argument(valid.getError()->what());
    }
    template <class C, class T, class Setter>
    CProperty(CName name, T C::* member_ptr, TypedType<T> type, Setter setter,
              PropertyPresentation presentation = PropertyPresentation::NORMAL)
        : CProperty(std::move(name), member_ptr, std::move(type), presentation) {
        attachSetter<C, T>(std::move(setter));
    }
    /// Whether assignment invokes an application-managed setter.
    bool hasManagedSetter() const noexcept {
        return bool(m_setter) || bool(m_resultSetter);
    }
    /// True when this native property has an additional application constraint.
    bool hasConstraint() const noexcept {
        return bool(m_constraint) || bool(m_resultConstraint);
    }
    /// Result contract for writable native members with migrated semantic
    /// descriptors and callbacks, including authoritative runtime slots.
    bool supportsResultOperations() const noexcept {
        return !readOnly() && !m_setter && !m_constraint &&
               m_pType->supportsResultValueOperations();
    }
    CResult<const void*> addressImpl(const CObject& obj, CCallStackDebugContext& ctx) const {
        if (readOnly())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "property address not migrated"));
        if (m_bRuntime) {
            const auto* storage_ptr = detail::CObjectCastAccess::runtimeProperties(obj);
            if (!storage_ptr)
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE,
                                       "object has no runtime property storage"));
            return storage_ptr->runtimeAddressImpl(*this, ctx);
        }
        const auto* ptr = m_constAddress(obj);
        if (!ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "wrong property owner"));
        return ptr;
    }
    CResult<void*> addressImpl(CObject& obj, CCallStackDebugContext& ctx) const {
        if (readOnly())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "property address not migrated"));
        if (m_bRuntime) {
            auto* storage_ptr = detail::CObjectCastAccess::runtimeProperties(obj);
            if (!storage_ptr)
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE,
                                       "object has no runtime property storage"));
            return storage_ptr->runtimeAddressImpl(*this, ctx);
        }
        auto* ptr = m_mutable(obj);
        if (!ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "wrong property owner"));
        return ptr;
    }
    CResult<memory::any> copyImpl(const CObject& obj, CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(
            ctx, {"copy property", {}, std::string(m_name.m_programmatic)});
        if (!supportsResultOperations())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "property copy not migrated"));
        const auto storage = addressImpl(obj, ctx);
        if (storage.encounteredError())
            return CResult<memory::any>::propagateFailure(storage);
        return m_pType->copyValueImpl(storage.value(), ctx);
    }
    Status validateImpl(const CObject& obj, CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(
            ctx, {"validate property", {}, std::string(m_name.m_programmatic)});
        if (!supportsResultOperations())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "property validation not migrated"));
        const auto storage = addressImpl(obj, ctx);
        if (storage.encounteredError())
            return Status::propagateFailure(storage);
        const auto valid = m_pType->validateImpl(storage.value(), ctx);
        if (valid.encounteredError())
            return valid;
        return m_resultConstraint ? m_resultConstraint(storage.value(), ctx)
                                  : Status(std::monostate{});
    }
    /// Validate a boxed candidate before committing any property of a record.
    Status validateBoxedImpl(const memory::any& value, CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(
            ctx, {"validate boxed property", {}, std::string(m_name.m_programmatic)});
        if (!supportsResultOperations())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "boxed property validation not migrated"));
        const auto valid = m_pType->validateBoxedImpl(value, ctx);
        if (valid.encounteredError())
            return valid;
        if (m_resultConstraint) {
            const auto* ptr = m_pConstraintAddress(value);
            if (!ptr)
                LO6RS_FAIL(
                    ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE, "wrong boxed native type"));
            return m_resultConstraint(ptr, ctx);
        }
        return std::monostate{};
    }
    Status assignImpl(CObject& obj, const memory::any& value, CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(
            ctx, {"assign property", {}, std::string(m_name.m_programmatic)});
        if (!supportsResultOperations())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "property assignment not migrated"));
        const auto storage = addressImpl(obj, ctx);
        if (storage.encounteredError())
            return Status::propagateFailure(storage);
        if (m_resultConstraint) {
            const auto* ptr = m_pConstraintAddress(value);
            if (!ptr)
                LO6RS_FAIL(
                    ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE, "wrong boxed native type"));
            const auto valid = m_resultConstraint(ptr, ctx);
            if (valid.encounteredError())
                return valid;
        }
        if (m_resultSetter) {
            const auto valid = m_pType->validateBoxedImpl(value, ctx);
            if (valid.encounteredError())
                return valid;
            return m_resultSetter(obj, value, ctx);
        }
        return m_pType->assignValueImpl(storage.value(), value, ctx);
    }
    Status restoreImpl(CObject& obj, const memory::any& value, CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(
            ctx, {"restore property", {}, std::string(m_name.m_programmatic)});
        if (!supportsResultOperations())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "property restoration not migrated"));
        const auto storage = addressImpl(obj, ctx);
        if (storage.encounteredError())
            return Status::propagateFailure(storage);
        // Rollback is not a new semantic assignment. The managed setter still
        // owns its retention and replacement semantics and can report failure.
        if (m_resultSetter)
            return m_resultSetter(obj, value, ctx);
        return m_pType->restoreValueImpl(storage.value(), value, ctx);
    }
    /// Check only the property-local constraint on initialized native storage.
    /// Codecs continue to validate their own representation independently.
    Status validateConstraintImpl(const CObject& obj, CCallStackDebugContext& ctx) const {
        if (!hasConstraint())
            return std::monostate{};
        auto storage = addressImpl(obj, ctx);
        if (storage.encounteredError())
            return Status::propagateFailure(storage);
        if (m_resultConstraint)
            return m_resultConstraint(storage.value(), ctx);
#if LO6RS_HAS_EXCEPTIONS
        // Explicit compatibility for a user-supplied legacy validator.
        m_constraint(storage.value());
        return std::monostate{};
#else
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "legacy property constraint requires exceptions"));
#endif
    }
    void validateConstraint(const CObject& obj) const {
        if (hasConstraint())
            validateConstraintNative(address(obj));
    }
    /// Validate initialized storage using both the CType and property policy.
    void validate(const CObject& obj) const {
        const auto* ptr = address(obj);
        if (supportsResultOperations()) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(validateImpl(obj, ctx));
            return;
        }
        m_pType->validate(ptr);
        validateConstraintNative(ptr);
    }
    /// Validate a proposed boxed value without changing live storage.
    void validateBoxed(const memory::any& value) const {
        m_pType->validateBoxed(value);
        validateConstraintBoxed(value);
    }
    void assign(CObject& obj, const memory::any& value) const {
        if (supportsResultOperations()) {
            // Preserve the old bad_cast contract for invalid legacy owners.
            (void)address(obj);
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(assignImpl(obj, value, ctx));
            return;
        }
        validateConstraintBoxed(value);
        if (m_resultSetter) {
            m_pType->validateBoxed(value);
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(m_resultSetter(obj, value, ctx));
        } else if (m_setter)
            m_setter(obj, value);
        else
            m_pType->assignValue(address(obj), value);
    }
    void restore(CObject& obj, const memory::any& value) const {
        if (supportsResultOperations()) {
            (void)address(obj);
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(restoreImpl(obj, value, ctx));
            return;
        }
        if (m_resultSetter) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(m_resultSetter(obj, value, ctx));
        } else if (m_setter)
            m_setter(obj, value);
        else
            m_pType->restoreValue(address(obj), value);
    }
    const MetadataValues& metadataValues() const noexcept {
        return m_metadata;
    }
    const CMetadataValue* findMetadata(std::string_view key) const noexcept {
        return find_metadata_value(m_metadata, key);
    }
    const CMetadataValue& metadata(std::string_view key) const {
        return require_metadata_value(m_metadata, key);
    }
    PropertyPresentation presentation() const noexcept {
        return m_presentation;
    }
    const CName& name() const noexcept {
        return m_name;
    }
    const CType& type() const noexcept {
        return *m_pType;
    }
    /// The default reflected-field codec, independent of semantic reflection.
    /// Explicit structural layouts and custom profile adapters select their own codecs.
    const CType& fieldType() const noexcept {
        return m_pFieldType ? *m_pFieldType : *m_pType;
    }
    bool hasFieldType() const noexcept {
        return bool(m_pFieldType);
    }
    /// The optional same-native-type editor and script value representation.
    /// It is never used for physical schema selection or native reflection.
    const CType& interactionType() const noexcept {
        return m_pInteractionType ? *m_pInteractionType : *m_pType;
    }
    TypePtr interactionTypeDescriptor() const noexcept {
        return m_pInteractionType ? m_pInteractionType : m_pType;
    }
    /// Native interaction validation additionally respects the optional editor representation.
    bool supportsResultInteraction() const noexcept {
        return supportsResultOperations() &&
               (!m_pInteractionType || m_pInteractionType->supportsResultValueOperations());
    }
    Status assignInteractionImpl(CObject& obj, const memory::any& value,
                                 CCallStackDebugContext& ctx) const {
        if (!supportsResultInteraction())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "property interaction not migrated"));
        if (m_pInteractionType) {
            const auto storage = addressImpl(obj, ctx);
            if (storage.encounteredError())
                return Status::propagateFailure(storage);
            const auto replacement =
                m_pInteractionType->requireReadReplacementImpl(storage.value(), ctx);
            if (replacement.encounteredError())
                return replacement;
            const auto valid = m_pInteractionType->validateBoxedImpl(value, ctx);
            if (valid.encounteredError())
                return valid;
        }
        return assignImpl(obj, value, ctx);
    }
    /// A checked interaction may not discard metadata hidden by its representation.
    void assignInteraction(CObject& obj, const memory::any& value) const {
        if (m_pInteractionType) {
            m_pInteractionType->requireReadReplacement(address(obj));
            m_pInteractionType->validateBoxed(value);
        }
        assign(obj, value);
    }
    bool isRuntime() const noexcept {
        return m_bRuntime;
    }
    TypePtr typeDescriptor() const noexcept {
        return m_pType;
    }
    void* address(CObject& obj) const {
        if (readOnly())
            throw std::invalid_argument("read-only reflected property");
        if (!m_bRuntime) {
            auto* ptr = m_mutable(obj);
            if (!ptr)
                throw std::bad_cast();
            return ptr;
        }
        CCallStackDebugContext ctx;
        auto result = addressImpl(obj, ctx);
        if (result.encounteredError())
            throw std::invalid_argument(result.getError()->what());
        return result.value();
    }
    const void* address(const CObject& obj) const {
        if (!m_bRuntime) {
            const auto* ptr = m_constAddress(obj);
            if (!ptr)
                throw std::bad_cast();
            return ptr;
        }
        CCallStackDebugContext ctx;
        auto result = addressImpl(obj, ctx);
        if (result.encounteredError())
            throw std::invalid_argument(result.getError()->what());
        return result.value();
    }
    Status resetImpl(CObject& obj, CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(
            ctx, {"reset property", {}, std::string(m_name.m_programmatic)});
        auto value = m_pType->defaultValueImpl(ctx);
        if (value.encounteredError())
            return Status::propagateFailure(value);
        return assignImpl(obj, value.value(), ctx);
    }
    void reset(CObject& obj) const {
        assign(obj, m_pType->defaultValue());
    }
    template <class T> const T& get(const CObject& obj) const {
        if (m_pType->nativeType() != ilcpl::type_id<std::remove_cvref_t<T>>())
            throw std::invalid_argument("property native type mismatch");
        return *static_cast<const T*>(address(obj));
    }
    template <class T> void set(CObject& obj, const T& value) const {
        if (m_pType->nativeType() != ilcpl::type_id<std::remove_cvref_t<T>>())
            throw std::invalid_argument("property native type mismatch");
        if constexpr (std::is_same_v<T, std::decay_t<T>> && !std::is_same_v<T, memory::any>) {
            if (!hasManagedSetter() && m_pType->supportsDirectNativeAssignment()) {
                auto* destination_ptr = address(obj);
                if (destination_ptr != std::addressof(value)) {
                    validateConstraintNative(std::addressof(value));
                    m_pType->assignNativeValue(destination_ptr, std::addressof(value));
                    return;
                }
            }
        }
        assign(obj, memory::any(value));
    }
};
} // namespace lo6rs
