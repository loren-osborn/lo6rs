/** @file
 * @brief Compact semantic fallback storage for recovered values.
 */
#pragma once
#include <lo6rs/localization.hpp>
#include <lo6rs/cstring.hpp>
#include <lo6rs/reflection/registry.hpp>
#include <lo6rs/runtime_value.hpp>
#include <variant>

namespace lo6rs {
/// Exactly four canonical storage alternatives; the accompanying descriptor
/// carries the native type, constraints, semantic identity and codec.
using CFallbackStorage =
    std::variant<double, std::uint64_t, std::shared_ptr<CObject>, localization::CLocalizedString>;

/// Internal compound-value box. It is not a reconstructed graph node or a
/// separately serializable class. The original descriptor still drives native
/// layout, collection editing, and wire encoding of its independently owned value.
class CFallbackObject final : public CObject {
    CRuntimeValue m_value;

public:
    explicit CFallbackObject(CRuntimeValue value) : m_value(std::move(value)) {
        if (!m_value)
            throw std::invalid_argument("empty fallback object value");
    }
    const CRuntimeValue& value() const noexcept {
        return m_value;
    }
    static const CClassInfo& GetStaticClassInfo() {
        // Never publish this storage implementation in the application registry.
        static const CClassInfo info(CName{"lo6rs::CFallbackObject", "Fallback Storage"},
                                     &CObject::GetStaticClassInfo());
        return info;
    }
    LO6RS_DECLARE_NATIVE_CAST(CFallbackObject, CObject);
    const CClassInfo& GetClassInfo() const override {
        return GetStaticClassInfo();
    }
};

/// An immutable value-only fallback with the exact original CType. The native
/// address bridge is materialized only when a legacy address-based caller asks
/// for one; ordinary boxing, evidence and serialization need not cache it.
class CFallbackValue {
    TypePtr m_pType;
    CFallbackStorage m_storage;
    // Shared snapshots of fallback values are immutable. Materialization follows
    // the existing single-threaded reflection/asset context contract.
    mutable std::shared_ptr<const CRuntimeValue> m_pNativeView;
    bool m_bCompound = false;

    const CFallbackObject& compound() const {
        return static_cast<const CFallbackObject&>(*std::get<std::shared_ptr<CObject>>(m_storage));
    }
    CFallbackStorage pack(CRuntimeValue native) {
        const auto& type = native.type();
        const auto* ops_ptr = type.fallbackStorageCapability();
        const bool direct_bool = type.supportsDirectNativeAssignment();
        if (ops_ptr && (!ops_ptr->m_bRequiresDirectNativeStorage || direct_bool)) {
            const auto value = native.boxed();
            const auto kind = type.kind();
            if (kind != TypeKind::ENUMERATION && kind != TypeKind::BITFIELD &&
                ops_ptr->m_pToDouble && ops_ptr->m_pFromDouble) {
                if (auto result = ops_ptr->m_pToDouble(type, value))
                    return *result;
            }
            if (ops_ptr->m_pToWord && ops_ptr->m_pFromWord)
                return ops_ptr->m_pToWord(type, value);
            if (ops_ptr->m_pToObject && ops_ptr->m_pFromObject)
                return ops_ptr->m_pToObject(type, value);
        }
        // Only ordinary native storage and the library's localized/C-string
        // descriptors use the text carrier. A custom owned-value lifecycle
        // retains its actual initialized native storage in the object box.
        if (direct_bool && type.nativeType() == ilcpl::type_id<std::string>())
            return localization::CLocalizedString::literal(native.get<std::string>());
        if (direct_bool && type.nativeType() == ilcpl::type_id<memory::String>())
            return localization::CLocalizedString::literal(native.get<memory::String>());
        if (direct_bool && type.nativeType() == ilcpl::type_id<std::pmr::string>())
            return localization::CLocalizedString::literal(native.get<std::pmr::string>());
        if (type.nativeType() == ilcpl::type_id<localization::CLocalizedString>() &&
            (direct_bool || object_cast<const localization::CLocalizedStringType>(&type)))
            return native.get<localization::CLocalizedString>();
        if (type.nativeType() == ilcpl::type_id<CString>() &&
            (direct_bool || object_cast<const CStringType>(&type))) {
            const auto& text = native.get<CString>().value();
            return text ? CFallbackStorage(localization::CLocalizedString::literal(*text))
                        : CFallbackStorage(std::shared_ptr<CObject>{});
        }
        if (direct_bool && type.nativeType() == ilcpl::type_id<std::shared_ptr<CObject>>())
            return native.get<std::shared_ptr<CObject>>();
        m_bCompound = true;
        return std::shared_ptr<CObject>(memory::make_shared<CFallbackObject>(std::move(native)));
    }

public:
    /// Transfer an already validated native value without a second construction.
    explicit CFallbackValue(CRuntimeValue native) : m_pType(native.descriptor()) {
        m_storage = pack(std::move(native));
    }
    CFallbackValue(TypePtr type_ptr, const memory::any& value)
        : CFallbackValue(CRuntimeValue(std::move(type_ptr), value)) {}
    CFallbackValue(const CFallbackValue&) = default;
    CFallbackValue(CFallbackValue&&) noexcept = default;
    // A failed string allocation during copying must not separate storage
    // from its descriptor. Copy the complete snapshot before swapping it in.
    CFallbackValue& operator=(CFallbackValue other) noexcept {
        static_assert(std::is_nothrow_swappable_v<CFallbackStorage>);
        m_pType.swap(other.m_pType);
        m_storage.swap(other.m_storage);
        m_pNativeView.swap(other.m_pNativeView);
        std::swap(m_bCompound, other.m_bCompound);
        return *this;
    }
    const CType& type() const {
        if (!m_pType)
            throw std::logic_error("empty fallback value");
        return *m_pType;
    }
    TypePtr descriptor() const noexcept {
        return m_pType;
    }
    const CFallbackStorage& storage() const noexcept {
        return m_storage;
    }
    bool compoundStorage() const noexcept {
        return m_bCompound;
    }
    memory::any boxed() const {
        const auto& descriptor = type();
        if (m_bCompound)
            return compound().value().boxed();
        const auto* ops_ptr = descriptor.fallbackStorageCapability();
        if (const auto* number_ptr = std::get_if<double>(&m_storage))
            return ops_ptr->m_pFromDouble(type(), *number_ptr);
        if (const auto* word_ptr = std::get_if<std::uint64_t>(&m_storage))
            return ops_ptr->m_pFromWord(type(), *word_ptr);
        if (const auto* object_ptr = std::get_if<std::shared_ptr<CObject>>(&m_storage)) {
            if (ops_ptr && ops_ptr->m_pFromObject)
                return ops_ptr->m_pFromObject(descriptor, *object_ptr);
            if (descriptor.nativeType() == ilcpl::type_id<CString>())
                return CString{};
            return *object_ptr;
        }
        const auto& text = std::get<localization::CLocalizedString>(m_storage);
        if (type().nativeType() == ilcpl::type_id<std::string>())
            return std::string(text.source());
        if (descriptor.nativeType() == ilcpl::type_id<memory::String>())
            return memory::String(text.source());
        if (descriptor.nativeType() == ilcpl::type_id<std::pmr::string>())
            return std::pmr::string(std::string_view(text.source()), memory::resource());
        if (descriptor.nativeType() == ilcpl::type_id<CString>())
            return CString(text.source());
        return text;
    }
    /// Encode with the original descriptor, not the variant's physical layout.
    /// Managed native boxes retain the original address-based codec contract.
    void write(std::ostream& out, const serialization::CFormat& format,
               const serialization::CContext& context) const {
        const auto& descriptor = type();
        if (m_bCompound)
            descriptor.write(out, compound().value().address(), format, context);
        else
            descriptor.writeValue(out, boxed(), format, context);
    }
    /// A stable native address for existing erased reflection consumers.
    const void* address() const {
        (void)type();
        if (m_bCompound)
            return compound().value().address();
        if (!m_pNativeView)
            m_pNativeView = memory::make_shared<CRuntimeValue>(m_pType, boxed());
        return m_pNativeView->address();
    }
    template <class T> const T& get() const {
        if (type().nativeType() != ilcpl::type_id<std::remove_cvref_t<T>>())
            throw std::invalid_argument("fallback value native type mismatch");
        return *static_cast<const T*>(address());
    }
};
} // namespace lo6rs
