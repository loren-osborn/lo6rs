/** @file
 * @brief Native object identity, lifetime, and retained dynamic/opaque state.
 */
#pragma once
#include <lo6rs/reflection/dynamic_properties.hpp>
#include <lo6rs/formats/opaque.hpp>

namespace lo6rs {
/** Native object base. Copy construction establishes a distinct identity;
 * assignment preserves the destination identity and shared ownership block.
 */
class CObject : public std::enable_shared_from_this<CObject>, public memory::CAllocated {
    friend class CObjectView;
    friend class CClassInfo;
    // Declared before the owned values so their descriptors remain valid
    // through destruction. Native instances leave this empty.
    std::shared_ptr<const CClassInfo> m_pContextClass;
    friend class serialization::detail::CUnknownPopulationBuilder;
    mutable std::shared_ptr<int> m_pLife;
    std::unique_ptr<serialization::CGenericData> m_pGeneric;
    std::unique_ptr<CDynamicPropertyBag> m_pDynamic;
    std::weak_ptr<int> lifetime() const {
        if (!m_pLife)
            m_pLife = memory::make_shared<int>(0);
        return m_pLife;
    }

protected:
    void retainContextClass(std::shared_ptr<const CClassInfo> owner_ptr) noexcept {
        m_pContextClass = std::move(owner_ptr);
    }

public:
    CObject() = default;
    CObject(const CObject& other)
        : std::enable_shared_from_this<CObject>(),
          m_pContextClass(other.m_pContextClass),
          m_pGeneric(other.m_pGeneric
                         ? std::make_unique<serialization::CGenericData>(*other.m_pGeneric)
                         : nullptr),
          m_pDynamic(other.copyDynamicData()) {}
    CObject(CObject&& other) noexcept
        : m_pContextClass(other.m_pContextClass), m_pGeneric(std::move(other.m_pGeneric)),
          m_pDynamic(std::move(other.m_pDynamic)) {}
    CObject& operator=(const CObject& other) {
        if (this != &other) {
            auto next_generic_ptr =
                other.m_pGeneric ? std::make_unique<serialization::CGenericData>(*other.m_pGeneric)
                                 : nullptr;
            auto next_dynamic_ptr = other.copyDynamicData();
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
    std::span<const CDynamicProperty> dynamicProperties() const noexcept {
        return m_pDynamic ? std::span<const CDynamicProperty>(m_pDynamic->entries())
                          : std::span<const CDynamicProperty>{};
    }
    const CDynamicProperty& dynamicProperty(std::string_view key) const {
        if (!m_pDynamic)
            throw std::out_of_range("unknown dynamic property");
        return m_pDynamic->at(key);
    }
    CDynamicPropertyBag dynamicSnapshot() const {
        return m_pDynamic ? *m_pDynamic : CDynamicPropertyBag{};
    }
    std::unique_ptr<CDynamicPropertyBag> copyDynamicData() const {
        return m_pDynamic ? std::make_unique<CDynamicPropertyBag>(*m_pDynamic) : nullptr;
    }
    // Trusted transaction rollback, analogous to replace_generic_data.
    void replaceDynamicData(std::unique_ptr<CDynamicPropertyBag> data_ptr) noexcept {
        m_pDynamic = std::move(data_ptr);
    }
    void setDynamicProperties(CDynamicPropertyBag next);
    void addDynamicProperty(std::string_view key, std::string_view tag, const memory::any& value) {
        auto next = dynamicSnapshot();
        next.add(key, tag, value);
        setDynamicProperties(std::move(next));
    }
    void setDynamicProperty(std::string_view key, const memory::any& value) {
        auto next = dynamicSnapshot();
        next.set(key, value);
        setDynamicProperties(std::move(next));
    }
    void eraseDynamicProperty(std::string_view key) {
        auto next = dynamicSnapshot();
        next.erase(key);
        setDynamicProperties(std::move(next));
    }
    void renameDynamicProperty(std::string_view key, std::string_view replacement) {
        auto next = dynamicSnapshot();
        next.rename(key, replacement);
        setDynamicProperties(std::move(next));
    }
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
                        throw std::invalid_argument("use typed editing for a native property override");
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
