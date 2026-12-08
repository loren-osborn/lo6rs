/** @file
 * @brief Native object identity, lifetime, and retained dynamic/opaque state.
 */
#pragma once
#include <iosfwd>
#include <span>
#include <utility>
#include <lo6rs/event_listener.hpp>
#include <lo6rs/formats/opaque.hpp>

namespace lo6rs {
namespace serialization {
struct CContext;
class CCompiledDocumentFormat;
class CSerializationRegistry;
inline const CSerializationRegistry& default_serialization_registry();
} // namespace serialization
class CDynamicPropertyBag;
struct CDynamicProperty;
namespace detail {
struct CSelfReflectionBuilder;
// The optional property bag has a type-directed lifetime, but CObject itself
// must be complete before CType. Only the allocated bag needs this vtable.
class CDynamicStorage {
public:
    virtual ~CDynamicStorage() = default;
    virtual std::unique_ptr<CDynamicStorage> clone() const = 0;
};
// Header-only value consumers need not link the class registry or metadata
// provider. The self-reflection layer installs these fixed accessors when used.
// No metaclass is constructed during native type construction.
template <class T> inline constinit const CClassInfo& (*g_pDescriptorClass)() = nullptr;
template <class T> const CClassInfo& descriptor_class() {
    if (!g_pDescriptorClass<T>)
        throw std::logic_error("include lo6rs/self_reflection.hpp and initialize self-reflection");
    return g_pDescriptorClass<T>();
}
} // namespace detail
/** Native object base. Copy construction establishes a distinct identity;
 * assignment preserves the destination identity and shared ownership block.
 */
class CObject : public std::enable_shared_from_this<CObject>,
                public memory::CAllocated,
                public CEventListener {
    friend class CObjectView;
    friend class CClassInfo;
    // Declared before the owned values so their descriptors remain valid
    // through destruction. Native instances leave this empty.
    std::shared_ptr<const CClassInfo> m_pContextClass;
    friend class serialization::detail::CUnknownPopulationBuilder;
    mutable std::shared_ptr<int> m_pLife;
    std::unique_ptr<serialization::CGenericData> m_pGeneric;
    std::unique_ptr<detail::CDynamicStorage> m_pDynamic;
    bool m_bDefinitionObject = false;
    std::weak_ptr<int> lifetime() const {
        if (!m_pLife)
            m_pLife = memory::make_shared<int>(0);
        return m_pLife;
    }

protected:
    enum class ReflectionAccess { DEFINITION };
    explicit CObject(ReflectionAccess) noexcept : m_bDefinitionObject(true) {}
    void retainContextClass(std::shared_ptr<const CClassInfo> owner_ptr) noexcept {
        m_pContextClass = std::move(owner_ptr);
    }

public:
    CObject() = default;
    bool definitionObject() const noexcept {
        return m_bDefinitionObject;
    }
    CObject(const CObject& other)
        : std::enable_shared_from_this<CObject>(), m_pContextClass(other.m_pContextClass),
          m_pGeneric(other.m_pGeneric
                         ? std::make_unique<serialization::CGenericData>(*other.m_pGeneric)
                         : nullptr),
          m_pDynamic(other.m_pDynamic ? other.m_pDynamic->clone() : nullptr),
          m_bDefinitionObject(other.m_bDefinitionObject) {}
    CObject(CObject&& other) noexcept
        : m_pContextClass(other.m_pContextClass), m_pGeneric(std::move(other.m_pGeneric)),
          m_pDynamic(std::move(other.m_pDynamic)), m_bDefinitionObject(other.m_bDefinitionObject) {}
    CObject& operator=(const CObject& other) {
        if (this != &other) {
            auto next_generic_ptr =
                other.m_pGeneric ? std::make_unique<serialization::CGenericData>(*other.m_pGeneric)
                                 : nullptr;
            auto next_dynamic_ptr = other.m_pDynamic ? other.m_pDynamic->clone() : nullptr;
            m_pGeneric = std::move(next_generic_ptr);
            m_pDynamic = std::move(next_dynamic_ptr);
        }
        return *this;
    }
    CObject& operator=(CObject&& other) noexcept {
        if (this != &other) {
            m_pGeneric = std::move(other.m_pGeneric);
            m_pDynamic = std::move(other.m_pDynamic);
        }
        return *this;
    }
    std::span<const CDynamicProperty> dynamicProperties() const noexcept;
    const CDynamicProperty& dynamicProperty(std::string_view key) const;
    CDynamicPropertyBag dynamicSnapshot() const;
    std::unique_ptr<CDynamicPropertyBag> copyDynamicData() const;
    void replaceDynamicData(std::unique_ptr<CDynamicPropertyBag> data_ptr) noexcept;
    void setDynamicProperties(CDynamicPropertyBag next);
    void addDynamicProperty(std::string_view key, std::string_view tag, const memory::any& value);
    void setDynamicProperty(std::string_view key, const memory::any& value);
    void eraseDynamicProperty(std::string_view key);
    void renameDynamicProperty(std::string_view key, std::string_view replacement);
    const serialization::CGenericData* genericData() const noexcept {
        return m_pGeneric.get();
    }
    const memory::Vector<serialization::CGenericProperty>& genericProperties() const noexcept {
        static const memory::Vector<serialization::CGenericProperty> empty;
        return m_pGeneric ? m_pGeneric->m_properties : empty;
    }
    void replaceGenericData(std::unique_ptr<serialization::CGenericData> data_ptr) noexcept {
        m_pGeneric = std::move(data_ptr);
    }
    void editGenericProperty(std::string_view key, serialization::CGenericValue value) {
        if (m_pGeneric && m_pGeneric->m_pStreamProvenance)
            throw serialization::CError(
                "opaque dictionary-backed fields cannot be edited as raw bytes");
        if (m_pGeneric)
            for (auto& p : m_pGeneric->m_properties)
                if (p.m_key == key) {
                    if (p.m_pOverrideNative)
                        throw std::invalid_argument(
                            "use typed editing for a native property override");
                    p.m_value = std::move(value);
                    p.m_pPromoted.reset();
                    return;
                }
        throw std::out_of_range("unknown generic property");
    }
    // Restore a complete field snapshot (including a promoted interpretation).
    // As with replace_generic_data, the caller supplies trusted consistent data.
    void replaceGenericProperty(serialization::CGenericProperty value) {
        if (m_pGeneric)
            for (auto& p : m_pGeneric->m_properties)
                if (p.m_key == value.m_key) {
                    p = std::move(value);
                    return;
                }
        throw std::out_of_range("unknown generic property");
    }
    /// Select a prepared plan for a named request, before any I/O. Return null
    /// to reject the mode. Inherit this policy or override it in a derived class.
    virtual std::shared_ptr<const serialization::CCompiledDocumentFormat>
    selectSerialization(unsigned int, const serialization::CSerializationRegistry&,
                        std::shared_ptr<const serialization::CCompiledDocumentFormat> plan_ptr) const {
        return plan_ptr;
    }
    /// Encode a direct object using named dispatch. Include serialization/modes.hpp.
    std::string serialize(unsigned int mode, const serialization::CSerializationRegistry& registry,
                          const serialization::CContext& context) const;
    std::string serialize(unsigned int mode, const serialization::CSerializationRegistry& registry =
                                                serialization::default_serialization_registry()) const;
    /// Restore this existing object from an explicitly bounded direct-object payload.
    void deserialize(std::istream& in, std::size_t size, unsigned int mode,
                     const serialization::CSerializationRegistry& registry,
                     const serialization::CContext& context);
    void deserialize(std::istream& in, std::size_t size, unsigned int mode,
                     const serialization::CSerializationRegistry& registry =
                         serialization::default_serialization_registry());
    virtual bool handleUnknownProperty(std::string_view, const serialization::CGenericValue&) {
        return false;
    }
    virtual ~CObject() {
        m_pLife.reset();
    }
    virtual const CClassInfo& classInfo() const = 0;
    static const CClassInfo& staticClassInfo();
    static std::unique_ptr<CObject> lo6rsMakeUnknown();
};
} // namespace lo6rs
