/** @file
 * @brief Class definitions, inherited fields and methods, publication contracts.
 */
#pragma once
#include <lo6rs/reflection/property.hpp>
#include <lo6rs/reflection/method.hpp>
#include <lo6rs/reflection/compatibility.hpp>
#include <lo6rs/reflection/bridge_contract.hpp>

namespace lo6rs {
// Validate only completed descriptors; values remain distinguishable from absence.
inline void validate_metadata(MetadataValues& values, MetadataTarget target, std::string_view owner,
                              bool require_keys_bool = true) {
    const auto& schema = metadata_schema();
    for (auto& value : values) {
        auto definition_ptr = schema.find(value.m_key, target);
        const auto prefix = std::string(owner) + " metadata '" + std::string(value.m_key) + "': ";
        if (!definition_ptr)
            throw std::invalid_argument(prefix + "undeclared key or wrong target");
        try {
            definition_ptr->m_pType->validateBoxed(value.m_value);
            value.m_value = definition_ptr->m_pType->copyBoxed(value.m_value);
            value.m_pType = definition_ptr->m_pType;
        } catch (const std::bad_alloc&) {
            throw;
        } catch (const std::exception& error) {
            throw std::invalid_argument(prefix + error.what());
        }
    }
    for (const auto& definition : schema.definitions())
        if (require_keys_bool && definition.m_bRequired && metadata_applies(definition.m_target, target) &&
            !find_metadata_value(values, definition.m_name.m_programmatic))
            throw std::invalid_argument(std::string(owner) + " metadata '" +
                                        std::string(definition.m_name.m_programmatic) +
                                        "': required key missing");
}

namespace detail {
inline void register_class(CClassInfo&, bool internal_bool = false);
}
/** A native or authoritative runtime class definition.
 * Build before publication; inherited descriptors remain owned by their
 * declaring classes. Factories and metadata are executable-local bindings.
 */
class CClassInfo : public memory::CAllocated {
    friend void detail::register_class(CClassInfo&, bool);
    friend const CClassInfo& register_runtime_class(std::unique_ptr<CClassInfo>,
                                                    RuntimeClassFactory);
    MetadataValues m_metadata;
    bool m_bPublished = false;
    bool m_bRecoveryOnly = false;
    void validatePropertyMetadata(bool require_keys_bool) {
        for (auto& property : m_properties)
            validate_metadata(property.m_metadata, MetadataTarget::PROPERTY,
                              std::string(m_name.m_programmatic) +
                                  "::" + std::string(property.name().m_programmatic),
                              require_keys_bool);
    }
    void requireUnpublished() const {
        if (m_bPublished)
            throw std::logic_error("class definition already published");
    }
    CName m_name;
    const CClassInfo* m_pParent;
    memory::Vector<CProperty> m_properties;
    memory::Vector<CCompatibilityProfile> m_profiles;
    memory::Vector<CMethod> m_methods;
    std::function<std::unique_ptr<CObject>()> m_factory;
    detail::UnknownMaker m_pGeneratedUnknown = nullptr;
    RuntimeClassFactory m_generatedRuntime;
    virtual void validateRuntimeInstance(CObject&) const {}
    virtual void validateRuntimeDefinition() const {}

protected:
    template <class T>
    void addRuntimeProperty(CName name, TypedType<T> type,
                              PropertyPresentation presentation = PropertyPresentation::NORMAL) {
        requireUnpublished();
        static_assert(
            serialization::FullySerializable<T>,
            "serializable property must implement both directions of every configured format");
        static_assert(std::is_copy_constructible_v<T> &&
                          ((std::is_copy_assignable_v<T> && std::is_move_assignable_v<T>) ||
                           detail::CIsStructuredCollection<T>::value),
                      "serializable property must support copy snapshots and assignment");
        if constexpr (detail::CIsStructuredCollection<T>::value &&
                      !detail::CSafeCopyAssignment<T>::value) {
            if (!type || (type->kind() != TypeKind::ARRAY && type->kind() != TypeKind::OPTIONAL))
                throw std::invalid_argument(
                    "nonassignable collection requires compositional descriptor");
        }
        for (auto p_ptr : properties())
            if (p_ptr->name().m_programmatic == name.m_programmatic || p_ptr->name().m_human == name.m_human)
                throw std::invalid_argument("duplicate property name");
        m_properties.push_back(CProperty(std::move(name), std::move(type), presentation));
    }

public:
    CClassInfo(CName name, const CClassInfo* parent_ptr) : m_name(std::move(name)), m_pParent(parent_ptr) {
        m_name.validate();
    }
    // Descriptor identity is its address. The registry, inherited layouts and
    // runtime slots borrow descriptors; never copy or replace one in place.
    CClassInfo(const CClassInfo&) = delete;
    CClassInfo& operator=(const CClassInfo&) = delete;
    CClassInfo(CClassInfo&&) = delete;
    CClassInfo& operator=(CClassInfo&&) = delete;
    virtual ~CClassInfo() = default;
    bool isPublished() const noexcept {
        return m_bPublished;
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
    void addMetadata(std::string_view key, memory::any value) {
        requireUnpublished();
        append_metadata(m_metadata, key, std::move(value), m_name.m_programmatic);
    }
    void addPropertyMetadata(std::string_view property, std::string_view key, memory::any value) {
        requireUnpublished();
        for (auto& p : m_properties) {
            if (p.name().m_programmatic == property) {
                append_metadata(p.m_metadata, key, std::move(value),
                                std::string(m_name.m_programmatic) + "::" + std::string(property));
                return;
            }
        }
        throw std::invalid_argument(std::string(m_name.m_programmatic) + "::" + std::string(property) +
                                    " metadata: no declared property");
    }
    const CName& name() const noexcept {
        return m_name;
    }
    template <class C> void setFactory() {
        requireUnpublished();
        if constexpr (std::derived_from<C, CObject> && std::default_initializable<C> &&
                      !std::is_abstract_v<C>)
            m_factory = []() -> std::unique_ptr<CObject> { return std::make_unique<C>(); };
    }
    void setGeneratedBridges(detail::UnknownMaker unknown_ptr, RuntimeClassFactory runtime) {
        requireUnpublished();
        m_pGeneratedUnknown = unknown_ptr;
        m_generatedRuntime = std::move(runtime);
    }
    detail::UnknownMaker generatedUnknownFactory() const noexcept {
        return m_pGeneratedUnknown;
    }
    const RuntimeClassFactory& generatedRuntimeFactory() const noexcept {
        return m_generatedRuntime;
    }
    void markRecoveryOnly() {
        requireUnpublished();
        m_bRecoveryOnly = true;
    }
    bool recoveryOnly() const noexcept {
        return m_bRecoveryOnly;
    }
    bool constructible() const noexcept {
        return bool(m_factory) && !m_bRecoveryOnly;
    }
    std::unique_ptr<CObject> create() const {
        if (!constructible())
            throw std::logic_error("class has no public default factory");
        auto object_ptr = m_factory();
        if (!object_ptr)
            throw std::logic_error("factory returned an incompatible object: null");
        validateFactoryResult(*object_ptr);
        return object_ptr;
    }
    // Independent reconstruction factories must satisfy the same descriptor
    // and runtime bridge contract as registered runtime factories.
    void validateFactoryResult(CObject& object) const {
        if (&object.classInfo() != this)
            throw std::logic_error("factory returned an incompatible object");
        validateRuntimeInstance(object);
    }
    const CClassInfo* parent() const noexcept {
        return m_pParent;
    }
    bool isA(const CClassInfo& other) const noexcept {
        for (auto p_ptr = this; p_ptr; p_ptr = p_ptr->m_pParent)
            if (p_ptr == &other)
                return true;
        return false;
    }
    const memory::Vector<CProperty>& ownProperties() const noexcept {
        return m_properties;
    }
    std::vector<const CProperty*> properties() const {
        auto v = m_pParent ? m_pParent->properties() : std::vector<const CProperty*>{};
        for (auto& p : m_properties)
            v.push_back(&p);
        return v;
    }
    const CProperty& property(std::string_view name) const {
        for (auto p_ptr : properties())
            if (p_ptr->name().m_programmatic == name)
                return *p_ptr;
        throw std::out_of_range("unknown property: " + std::string(name));
    }
    const auto& ownMethods() const noexcept {
        return m_methods;
    }
    std::vector<const CMethod*> methods() const {
        auto v = m_pParent ? m_pParent->methods() : std::vector<const CMethod*>{};
        for (auto& m : m_methods) {
            auto it = std::find_if(v.begin(), v.end(), [&](auto p) {
                return p->name().m_programmatic == m.name().m_programmatic;
            });
            if (it != v.end())
                *it = &m;
            else
                v.push_back(&m);
        }
        return v;
    }
    const CMethod& method(std::string_view n) const {
        for (auto p_ptr : methods())
            if (p_ptr->name().m_programmatic == n)
                return *p_ptr;
        throw std::out_of_range("unknown method");
    }
    // Method descriptor addresses are stable once published; runtime bindings
    // refer to these exact descriptors rather than duplicating their signatures.
    void markRuntimeExtensible(std::string_view name, RuntimeOverride policy) {
        requireUnpublished();
        if (policy != RuntimeOverride::REQUIRED && policy != RuntimeOverride::FALLBACK_ALLOWED)
            throw std::invalid_argument("invalid RuntimeOverride policy");
        for (auto& m : m_methods) {
            if (m.name().m_programmatic != name)
                continue;
            if (m.returnPassing() != Passing::VALUE)
                throw std::invalid_argument("runtime methods require value results");
            for (const auto& p : m.parameters())
                if (p.m_passing != Passing::VALUE || p.m_pType->kind() == TypeKind::VOID_TYPE)
                    throw std::invalid_argument("runtime methods require value parameters");
            m.m_bRuntimeExtensible = true;
            m.m_bRuntimeImplementationRequired = policy == RuntimeOverride::REQUIRED;
            return;
        }
        throw std::out_of_range("no own method to mark runtime extensible");
    }
    // Preserve the original direct-registration API for existing consumers.
    void markRuntimeExtensible(std::string_view name, bool required_bool = false) {
        markRuntimeExtensible(name, required_bool ? RuntimeOverride::REQUIRED
                                               : RuntimeOverride::FALLBACK_ALLOWED);
    }
    template <class Fn, class... D> void addMethod(CName n, Fn fn, D... d) {
        requireUnpublished();
        for (auto& m : m_methods)
            if (m.name().m_programmatic == n.m_programmatic)
                throw std::invalid_argument("duplicate method name");
        m_methods.push_back(CMethod::create(std::move(n), fn, std::move(d)...));
    }
    const auto& profiles() const noexcept {
        return m_profiles;
    }
    const CCompatibilityProfile& profile(std::string_view name) const {
        for (auto& p : m_profiles)
            if (p.m_name.m_programmatic == name)
                return p;
        throw std::out_of_range("unknown compatibility profile");
    }
    void addProfile(CName name, std::vector<CSerializedField> fields,
                     std::optional<CName> serialized_class_name = {}) {
        requireUnpublished();
        name.validate();
        if (serialized_class_name)
            serialized_class_name->validate();
        for (auto& p : m_profiles)
            if (p.m_name.m_programmatic == name.m_programmatic)
                throw std::invalid_argument("duplicate profile");
        for (std::size_t i = 0; i < fields.size(); ++i) {
            auto& f = fields[i];
            bool found_bool = false;
            for (auto& p : m_properties)
                if (p.name().m_programmatic == std::string_view(f.m_property))
                    found_bool = true;
            if ((!found_bool && !(f.m_customWrite && f.m_customStage && f.m_pType)) || f.m_human.empty())
                throw std::invalid_argument("invalid profile field");
            for (std::size_t j = 0; j < i; ++j)
                if (fields[j].m_human == f.m_human ||
                    (!f.m_property.empty() && fields[j].m_property == f.m_property))
                    throw std::invalid_argument("duplicate profile field");
        }
        m_profiles.push_back({std::move(name), std::move(fields), std::move(serialized_class_name)});
    }
    template <class C, class T>
    void addProperty(CName n, T C::* member_ptr, TypedType<T> type,
                      PropertyPresentation presentation = PropertyPresentation::NORMAL) {
        requireUnpublished();
        static_assert(
            serialization::FullySerializable<T>,
            "serializable property must implement both directions of every configured format");
        static_assert(std::is_copy_constructible_v<T> &&
                          ((std::is_copy_assignable_v<T> && std::is_move_assignable_v<T>) ||
                           detail::CIsStructuredCollection<T>::value),
                      "serializable property must support copy snapshots and assignment");
        if constexpr (detail::CIsStructuredCollection<T>::value &&
                      !detail::CSafeCopyAssignment<T>::value) {
            if (!type || (type->kind() != TypeKind::ARRAY && type->kind() != TypeKind::OPTIONAL))
                throw std::invalid_argument(
                    "nonassignable collection requires compositional descriptor");
        }
        for (auto p_ptr : properties())
            if (p_ptr->name().m_programmatic == n.m_programmatic || p_ptr->name().m_human == n.m_human)
                throw std::invalid_argument("duplicate property name");
        m_properties.emplace_back(std::move(n), member_ptr, std::move(type), presentation);
    }
    template <class C, class T, class Setter>
    void addManagedProperty(CName n, T C::* member_ptr, TypedType<T> type, Setter setter,
                              PropertyPresentation presentation = PropertyPresentation::NORMAL) {
        requireUnpublished();
        static_assert(
            serialization::FullySerializable<T>,
            "serializable property must implement both directions of every configured format");
        static_assert(std::is_copy_constructible_v<T> && std::is_invocable_v<Setter, C&, const T&>,
                      "managed property requires copy snapshots and a typed setter");
        for (auto p_ptr : properties())
            if (p_ptr->name().m_programmatic == n.m_programmatic || p_ptr->name().m_human == n.m_human)
                throw std::invalid_argument("duplicate property name");
        m_properties.emplace_back(std::move(n), member_ptr, std::move(type), std::move(setter),
                                 presentation);
    }
};
inline void CObject::setDynamicProperties(CDynamicPropertyBag next) {
    if (!next.empty() && !dynamic_property_schema())
        throw std::logic_error("dynamic property mode disabled");
    for (const auto& entry : next.entries()) {
        for (auto p_ptr : classInfo().properties())
            if (p_ptr->name().m_programmatic == entry.m_key || p_ptr->name().m_human == entry.m_key)
                throw std::invalid_argument("dynamic property collides with declared property");
        for (const auto& field : genericProperties())
            if (field.m_key == entry.m_key)
                throw std::invalid_argument("dynamic property collides with recovered property");
        entry.m_value.type().validate(entry.m_value.address());
    }
    auto staged_ptr = next.empty() ? nullptr : std::make_unique<CDynamicPropertyBag>(std::move(next));
    replaceDynamicData(std::move(staged_ptr));
}

inline void visit_owned_resource_references(const CObject& obj,
                                            const ResourceReferenceVisitor& visit) {
    for (auto p_ptr : obj.classInfo().properties())
        p_ptr->type().visitResourceReferences(p_ptr->address(obj), visit);
    for (const auto& entry : obj.dynamicProperties())
        entry.m_value.type().visitResourceReferences(entry.m_value.address(), visit);
}
} // namespace lo6rs
