/** @file
 * @brief Application-owned named serialization configurations.
 */
#pragma once
#include <lo6rs/configured_stream.hpp>
#include <map>

namespace lo6rs::serialization {
using DefaultSerializationTypes = CCompiledDocumentFormat::DefaultSerializationTypes;
/// Registry of immutable prepared plans in one unsigned int ID space.
/// Each instance starts with the standard modes. Configure before sharing;
/// concurrent registry mutation requires external synchronization.
class CSerializationRegistry {
public:
    using Plan = std::shared_ptr<const CCompiledDocumentFormat>;

private:
    std::map<unsigned int, Plan> m_modes;
    struct CClassOverride {
        // Context-local definitions are not process-lifetime native descriptors.
        std::shared_ptr<const CClassInfo> m_pOwner;
        Plan m_pPlan;
    };
    using ClassOverrides = std::map<const CClassInfo*, CClassOverride>;
    std::map<unsigned int, ClassOverrides> m_classOverrides;

    void insertClassMode(unsigned int mode, const CClassInfo& cls, Plan plan_ptr) {
        auto owner_ptr = detail::retain_serialization_class(cls);
        if (!m_classOverrides[mode].emplace(&cls, CClassOverride{std::move(owner_ptr),
                                                               std::move(plan_ptr)}).second)
            throw CError("duplicate class serialization override");
    }
    CClassOverride& requireClassMode(unsigned int mode, const CClassInfo& cls) {
        (void)lookup(mode);
        auto modes = m_classOverrides.find(mode);
        if (modes != m_classOverrides.end()) {
            auto entry = modes->second.find(&cls);
            if (entry != modes->second.end())
                return entry->second;
        }
        throw CError("unknown class serialization override");
    }
    static Plan prepare(CDocumentConfiguration configuration) {
        return std::make_shared<const CCompiledDocumentFormat>(std::move(configuration));
    }

public:
    CSerializationRegistry() {
        registerMode(DefaultSerializationTypes::TEXT, CDocumentConfiguration::text());
        registerMode(DefaultSerializationTypes::BINARY, CDocumentConfiguration::binary());
        registerMode(DefaultSerializationTypes::WIRE, CDocumentConfiguration::wire());
    }
    /// Return an owning snapshot, valid even after explicit replacement.
    Plan lookup(unsigned int mode) const {
        const auto it = m_modes.find(mode);
        if (it == m_modes.end())
            throw CError("unknown serialization mode");
        return it->second;
    }
    /// Resolve an application override by exact descriptor identity, without
    /// constructing an object. Null means no override, not rejection.
    Plan lookupClassOverride(unsigned int mode, const CClassInfo& cls) const {
        (void)lookup(mode);
        const auto modes = m_classOverrides.find(mode);
        if (modes == m_classOverrides.end())
            return {};
        const auto entry = modes->second.find(&cls);
        return entry == modes->second.end() ? Plan{} : entry->second.m_pPlan;
    }
    /// Override the class's virtual policy for this mode, using a prepared plan.
    /// No inherited matching; same-named contextual definitions remain distinct.
    void registerClassMode(unsigned int mode, const CClassInfo& cls,
                           CDocumentConfiguration configuration) {
        (void)lookup(mode);
        if (lookupClassOverride(mode, cls))
            throw CError("duplicate class serialization override");
        insertClassMode(mode, cls, prepare(std::move(configuration)));
    }
    /// Override one exact class with a trusted structural record layout.
    void registerClassMode(unsigned int mode, const CReflectedRecordLayout& layout) {
        (void)lookup(mode);
        const auto& cls = layout.targetClass();
        if (lookupClassOverride(mode, cls))
            throw CError("duplicate class serialization override");
        insertClassMode(mode, cls, std::make_shared<const CCompiledDocumentFormat>(layout));
    }
    /// Replace a class override with a new structural snapshot.
    void replaceClassMode(unsigned int mode, const CReflectedRecordLayout& layout) {
        auto& entry = requireClassMode(mode, layout.targetClass());
        entry.m_pPlan = std::make_shared<const CCompiledDocumentFormat>(layout);
    }
    /// Explicitly use the ordinary mode plan, bypassing virtual selection.
    /// Retain the current mode snapshot even if replaceMode is called later.
    void registerClassMode(unsigned int mode, const CClassInfo& cls) {
        insertClassMode(mode, cls, lookup(mode));
    }
    /// Replace an existing exact-class override without invalidating prior snapshots.
    void replaceClassMode(unsigned int mode, const CClassInfo& cls,
                          CDocumentConfiguration configuration) {
        auto& entry = requireClassMode(mode, cls);
        entry.m_pPlan = prepare(std::move(configuration));
    }
    /// Restore normal virtual selection for this class and mode.
    void removeClassMode(unsigned int mode, const CClassInfo& cls) {
        (void)requireClassMode(mode, cls);
        auto modes = m_classOverrides.find(mode);
        modes->second.erase(&cls);
        if (modes->second.empty())
            m_classOverrides.erase(modes);
    }
    /// Resolve an application override first, then the root object's virtual policy.
    /// A null selection rejects before any document I/O takes place.
    Plan select(const CObject& object, unsigned int mode) const {
        if (auto override_ptr = lookupClassOverride(mode, object.classInfo()))
            return override_ptr;
        auto plan_ptr = object.selectSerialization(mode, *this, lookup(mode));
        if (!plan_ptr)
            throw CError("serialization mode rejected by object");
        return plan_ptr;
    }
    /// Freeze a structural class body for an enclosing layout, using the same
    /// application-before-class precedence. Supply a prototype independent of
    /// unread field values. Whole-document selections are not inline bodies.
    std::shared_ptr<const CReflectedRecordLayout> selectInlineLayout(
        const CObject& prototype, unsigned int mode) const {
        auto layout_ptr = select(prototype, mode)->inlineLayout();
        if (&layout_ptr->targetClass() != &prototype.classInfo())
            throw CError("selected inline body class mismatch");
        return layout_ptr;
    }
    /// Register a new ID; existing IDs (including reserved ones) reject.
    void registerMode(unsigned int mode, CDocumentConfiguration configuration) {
        if (m_modes.contains(mode))
            throw CError("duplicate serialization mode");
        m_modes.emplace(mode, prepare(std::move(configuration)));
    }
    /// Deliberately change an existing mapping, including a standard mode.
    /// A failed preparation leaves the old plan installed.
    void replaceMode(unsigned int mode, CDocumentConfiguration configuration) {
        const auto it = m_modes.find(mode);
        if (it == m_modes.end())
            throw CError("unknown serialization mode");
        it->second = prepare(std::move(configuration));
    }
};
/// Read-only standard registry for consumers without application-specific modes.
inline const CSerializationRegistry& default_serialization_registry() {
    static const CSerializationRegistry registry;
    return registry;
}
} // namespace lo6rs::serialization

namespace lo6rs {
inline std::string CObject::serialize(unsigned int mode,
                                      const serialization::CSerializationRegistry& registry,
                                      const serialization::CContext& context) const {
    const auto plan_ptr = registry.select(*this, mode);
    return plan_ptr->encodeObject(*this, context);
}
inline std::string CObject::serialize(unsigned int mode,
                                      const serialization::CSerializationRegistry& registry) const {
    return serialize(mode, registry, {});
}
inline std::string CObject::serialize(unsigned int mode) const {
    return serialize(mode, serialization::default_serialization_registry());
}
inline void CObject::deserialize(std::istream& in, std::size_t size, unsigned int mode,
                                 const serialization::CSerializationRegistry& registry,
                                 const serialization::CContext& context) {
    const auto plan_ptr = registry.select(*this, mode);
    plan_ptr->readObject(in, size, *this, context);
}
inline void CObject::deserialize(std::istream& in, std::size_t size, unsigned int mode,
                                 const serialization::CSerializationRegistry& registry) {
    deserialize(in, size, mode, registry, {});
}
inline void CObject::deserialize(std::istream& in, std::size_t size, unsigned int mode) {
    deserialize(in, size, mode, serialization::default_serialization_registry());
}
} // namespace lo6rs
