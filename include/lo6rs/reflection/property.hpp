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
    virtual void* runtimeAddress(const CProperty&) = 0;
    virtual const void* runtimeAddress(const CProperty&) const = 0;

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
    // Native-property constraint, independent of the reusable CType and its codecs.
    std::function<void(const void*)> m_constraint;
    const void* (*m_pConstraintAddress)(const memory::any&) = nullptr;
    bool m_bRuntime = false;

    void validateConstraintBoxed(const memory::any& value) const {
        if (m_constraint)
            m_constraint(m_pConstraintAddress(value));
    }
    CProperty(CName name, TypePtr type_ptr, PropertyPresentation presentation)
        : CObject(ReflectionAccess::DEFINITION), m_name(std::move(name)),
          m_pType(std::move(type_ptr)), m_presentation(presentation), m_bRuntime(true) {
        m_name.validate();
        if (!detail::valid_owned_value_layout(m_pType))
            throw std::invalid_argument("unsupported runtime property type");
        if (m_presentation != PropertyPresentation::NORMAL &&
            m_presentation != PropertyPresentation::NON_EDITABLE &&
            m_presentation != PropertyPresentation::HIDDEN)
            throw std::invalid_argument("invalid property presentation");
        m_pType->validateBoxed(m_pType->defaultValue());
    }
    struct CReadOnlyTag {};
    CProperty(CName name, TypePtr type_ptr, CReadOnlyTag)
        : CObject(ReflectionAccess::DEFINITION), m_name(std::move(name)),
          m_pType(std::move(type_ptr)), m_presentation(PropertyPresentation::NON_EDITABLE) {
        m_name.validate();
        if (!m_pType)
            throw std::invalid_argument("null type descriptor");
    }

public:
    static const CClassInfo& staticClassInfo() {
        return detail::descriptor_class<CProperty>();
    }
    LO6RS_DECLARE_NATIVE_CAST(CProperty, CObject);
    const CClassInfo& classInfo() const override {
        return staticClassInfo();
    }
    /// An actual stable const subobject, not a computed temporary or writable member.
    template <class C, class T, class Getter>
        requires std::derived_from<C, CObject> &&
                 std::same_as<std::invoke_result_t<Getter, const C&>, const T&>
    static CProperty readOnlyMember(CName name, TypedType<T> type_ptr, Getter getter) {
        CProperty result(std::move(name), std::move(type_ptr), CReadOnlyTag{});
        result.m_constAddress = [getter = std::move(getter)](const CObject& object) -> const void* {
            return std::addressof(
                std::invoke(getter, lo6rs::detail::require_object_cast<const C>(object)));
        };
        return result;
    }
    bool readOnly() const noexcept {
        return !m_bRuntime && !m_mutable;
    }
    template <class C, class T>
        requires std::derived_from<C, CObject> && (!std::is_const_v<T>)
    CProperty(CName name, T C::* member_ptr, TypedType<T> type,
              PropertyPresentation presentation = PropertyPresentation::NORMAL)
        : CObject(ReflectionAccess::DEFINITION), m_name(std::move(name)), m_pType(std::move(type)),
          m_presentation(presentation), m_mutable([member_ptr](CObject& obj) -> void* {
              return std::addressof(lo6rs::detail::require_object_cast<C>(obj).*member_ptr);
          }),
          m_constAddress([member_ptr](const CObject& obj) -> const void* {
              return std::addressof(lo6rs::detail::require_object_cast<const C>(obj).*member_ptr);
          }) {
        m_name.validate();
        if (!m_pType)
            throw std::invalid_argument("null type descriptor");
        if (m_presentation != PropertyPresentation::NORMAL &&
            m_presentation != PropertyPresentation::NON_EDITABLE &&
            m_presentation != PropertyPresentation::HIDDEN)
            throw std::invalid_argument("invalid property presentation");
    }
    template <class C, class T, class Setter>
    CProperty(CName name, T C::* member_ptr, TypedType<T> type, Setter setter,
              PropertyPresentation presentation = PropertyPresentation::NORMAL)
        : CProperty(std::move(name), member_ptr, std::move(type), presentation) {
        m_setter = [setter = std::move(setter)](CObject& obj, const memory::any& value) {
            std::invoke(setter, lo6rs::detail::require_object_cast<C>(obj),
                        memory::any_cast<const T&>(value));
        };
    }
    /// Whether assignment invokes an application-managed setter.
    bool hasManagedSetter() const noexcept {
        return bool(m_setter);
    }
    /// True when this native property has an additional application constraint.
    bool hasConstraint() const noexcept {
        return bool(m_constraint);
    }
    /// Check only the property-local constraint on initialized native storage.
    /// Codecs continue to validate their own representation independently.
    void validateConstraint(const CObject& obj) const {
        if (m_constraint)
            m_constraint(address(obj));
    }
    /// Validate initialized storage using both the CType and property policy.
    void validate(const CObject& obj) const {
        const auto* ptr = address(obj);
        m_pType->validate(ptr);
        if (m_constraint)
            m_constraint(ptr);
    }
    /// Validate a proposed boxed value without changing live storage.
    void validateBoxed(const memory::any& value) const {
        m_pType->validateBoxed(value);
        validateConstraintBoxed(value);
    }
    void assign(CObject& obj, const memory::any& value) const {
        validateConstraintBoxed(value);
        if (m_setter)
            m_setter(obj, value);
        else
            m_pType->assignValue(address(obj), value);
    }
    void restore(CObject& obj, const memory::any& value) const {
        if (m_setter)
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
        if (!m_bRuntime)
            return m_mutable(obj);
        auto* storage_ptr = detail::CObjectCastAccess::runtimeProperties(obj);
        if (!storage_ptr)
            throw std::invalid_argument("object has no runtime property storage");
        return storage_ptr->runtimeAddress(*this);
    }
    const void* address(const CObject& obj) const {
        if (!m_bRuntime)
            return m_constAddress(obj);
        auto* storage_ptr = detail::CObjectCastAccess::runtimeProperties(obj);
        if (!storage_ptr)
            throw std::invalid_argument("object has no runtime property storage");
        return storage_ptr->runtimeAddress(*this);
    }
    // Relative to the complete live object, including inherited properties.
    std::size_t offset(const CObject& obj) const {
        if (m_bRuntime)
            throw std::logic_error("runtime property has no native member offset");
        return reinterpret_cast<std::uintptr_t>(address(obj)) -
               reinterpret_cast<std::uintptr_t>(dynamic_cast<const void*>(&obj));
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
            if (!m_setter && m_pType->supportsDirectNativeAssignment()) {
                auto* destination_ptr = address(obj);
                if (destination_ptr != std::addressof(value)) {
                    if (m_constraint)
                        m_constraint(std::addressof(value));
                    m_pType->assignNativeValue(destination_ptr, std::addressof(value));
                    return;
                }
            }
        }
        assign(obj, memory::any(value));
    }
};
} // namespace lo6rs
