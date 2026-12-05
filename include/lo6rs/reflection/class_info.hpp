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
                              bool require_keys = true) {
    const auto& schema = metadata_schema();
    for (auto& value : values) {
        auto definition = schema.find(value.key, target);
        const auto prefix = std::string(owner) + " metadata '" + std::string(value.key) + "': ";
        if (!definition)
            throw std::invalid_argument(prefix + "undeclared key or wrong target");
        try {
            definition->type->validateBoxed(value.value);
            value.value = definition->type->copyBoxed(value.value);
            value.type = definition->type;
        } catch (const std::bad_alloc&) {
            throw;
        } catch (const std::exception& error) {
            throw std::invalid_argument(prefix + error.what());
        }
    }
    for (const auto& definition : schema.definitions())
        if (require_keys && definition.required && metadata_applies(definition.target, target) &&
            !find_metadata_value(values, definition.name.programmatic))
            throw std::invalid_argument(std::string(owner) + " metadata '" +
                                        std::string(definition.name.programmatic) +
                                        "': required key missing");
}

namespace detail {
inline void register_class(CClassInfo&, bool internal = false);
}
/** A native or authoritative runtime class definition.
 * Build before publication; inherited descriptors remain owned by their
 * declaring classes. Factories and metadata are executable-local bindings.
 */
class CClassInfo : public memory::Allocated {
    friend void detail::register_class(CClassInfo&, bool);
    friend const CClassInfo& register_runtime_class(std::unique_ptr<CClassInfo>,
                                                    RuntimeClassFactory);
    MetadataValues m_metadata;
    bool m_published = false;
    bool m_recoveryOnly = false;
    void validate_property_metadata(bool require_keys) {
        for (auto& property : m_properties)
            validate_metadata(property.m_metadata, MetadataTarget::PROPERTY,
                              std::string(m_name.programmatic) +
                                  "::" + std::string(property.name().programmatic),
                              require_keys);
    }
    void require_unpublished() const {
        if (m_published)
            throw std::logic_error("class definition already published");
    }
    Name m_name;
    const CClassInfo* m_pParent;
    memory::Vector<CProperty> m_properties;
    memory::Vector<CCompatibilityProfile> m_profiles;
    memory::Vector<CMethod> m_methods;
    std::function<std::unique_ptr<CObject>()> m_factory;
    detail::UnknownMaker m_pGeneratedUnknown = nullptr;
    RuntimeClassFactory m_generatedRuntime;
    virtual void validate_runtime_instance(CObject&) const {}
    virtual void validate_runtime_definition() const {}

protected:
    template <class T>
    void add_runtime_property(Name name, TypedType<T> type,
                              PropertyPresentation presentation = PropertyPresentation::NORMAL) {
        require_unpublished();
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
        for (auto p : properties())
            if (p->name().programmatic == name.programmatic || p->name().human == name.human)
                throw std::invalid_argument("duplicate property name");
        m_properties.push_back(CProperty(std::move(name), std::move(type), presentation));
    }

public:
    CClassInfo(Name name, const CClassInfo* parent) : m_name(std::move(name)), m_pParent(parent) {
        m_name.validate();
    }
    // Descriptor identity is its address. The registry, inherited layouts and
    // runtime slots borrow descriptors; never copy or replace one in place.
    CClassInfo(const CClassInfo&) = delete;
    CClassInfo& operator=(const CClassInfo&) = delete;
    CClassInfo(CClassInfo&&) = delete;
    CClassInfo& operator=(CClassInfo&&) = delete;
    virtual ~CClassInfo() = default;
    bool is_published() const noexcept {
        return m_published;
    }
    const MetadataValues& metadata_values() const noexcept {
        return m_metadata;
    }
    const CMetadataValue* find_metadata(std::string_view key) const noexcept {
        return find_metadata_value(m_metadata, key);
    }
    const CMetadataValue& metadata(std::string_view key) const {
        return require_metadata_value(m_metadata, key);
    }
    void add_metadata(std::string_view key, memory::any value) {
        require_unpublished();
        append_metadata(m_metadata, key, std::move(value), m_name.programmatic);
    }
    void add_property_metadata(std::string_view property, std::string_view key, memory::any value) {
        require_unpublished();
        for (auto& p : m_properties) {
            if (p.name().programmatic == property) {
                append_metadata(p.m_metadata, key, std::move(value),
                                std::string(m_name.programmatic) + "::" + std::string(property));
                return;
            }
        }
        throw std::invalid_argument(std::string(m_name.programmatic) + "::" + std::string(property) +
                                    " metadata: no declared property");
    }
    const Name& name() const noexcept {
        return m_name;
    }
    template <class C> void set_factory() {
        require_unpublished();
        if constexpr (std::derived_from<C, CObject> && std::default_initializable<C> &&
                      !std::is_abstract_v<C>)
            m_factory = []() -> std::unique_ptr<CObject> { return std::make_unique<C>(); };
    }
    void set_generated_bridges(detail::UnknownMaker unknown, RuntimeClassFactory runtime) {
        require_unpublished();
        m_pGeneratedUnknown = unknown;
        m_generatedRuntime = std::move(runtime);
    }
    detail::UnknownMaker generated_unknown_factory() const noexcept {
        return m_pGeneratedUnknown;
    }
    const RuntimeClassFactory& generated_runtime_factory() const noexcept {
        return m_generatedRuntime;
    }
    void mark_recovery_only() {
        require_unpublished();
        m_recoveryOnly = true;
    }
    bool recovery_only() const noexcept {
        return m_recoveryOnly;
    }
    bool constructible() const noexcept {
        return bool(m_factory) && !m_recoveryOnly;
    }
    std::unique_ptr<CObject> create() const {
        if (!constructible())
            throw std::logic_error("class has no public default factory");
        auto object = m_factory();
        if (!object)
            throw std::logic_error("factory returned an incompatible object: null");
        validate_factory_result(*object);
        return object;
    }
    // Independent reconstruction factories must satisfy the same descriptor
    // and runtime bridge contract as registered runtime factories.
    void validate_factory_result(CObject& object) const {
        if (&object.class_info() != this)
            throw std::logic_error("factory returned an incompatible object");
        validate_runtime_instance(object);
    }
    const CClassInfo* parent() const noexcept {
        return m_pParent;
    }
    bool is_a(const CClassInfo& other) const noexcept {
        for (auto p = this; p; p = p->m_pParent)
            if (p == &other)
                return true;
        return false;
    }
    const memory::Vector<CProperty>& own_properties() const noexcept {
        return m_properties;
    }
    std::vector<const CProperty*> properties() const {
        auto v = m_pParent ? m_pParent->properties() : std::vector<const CProperty*>{};
        for (auto& p : m_properties)
            v.push_back(&p);
        return v;
    }
    const CProperty& property(std::string_view name) const {
        for (auto p : properties())
            if (p->name().programmatic == name)
                return *p;
        throw std::out_of_range("unknown property: " + std::string(name));
    }
    const auto& own_methods() const noexcept {
        return m_methods;
    }
    std::vector<const CMethod*> methods() const {
        auto v = m_pParent ? m_pParent->methods() : std::vector<const CMethod*>{};
        for (auto& m : m_methods) {
            auto it = std::find_if(v.begin(), v.end(), [&](auto p) {
                return p->name().programmatic == m.name().programmatic;
            });
            if (it != v.end())
                *it = &m;
            else
                v.push_back(&m);
        }
        return v;
    }
    const CMethod& method(std::string_view n) const {
        for (auto p : methods())
            if (p->name().programmatic == n)
                return *p;
        throw std::out_of_range("unknown method");
    }
    // Method descriptor addresses are stable once published; runtime bindings
    // refer to these exact descriptors rather than duplicating their signatures.
    void mark_runtime_extensible(std::string_view name, RuntimeOverride policy) {
        require_unpublished();
        if (policy != RuntimeOverride::REQUIRED && policy != RuntimeOverride::FALLBACK_ALLOWED)
            throw std::invalid_argument("invalid RuntimeOverride policy");
        for (auto& m : m_methods) {
            if (m.name().programmatic != name)
                continue;
            if (m.return_passing() != Passing::VALUE)
                throw std::invalid_argument("runtime methods require value results");
            for (const auto& p : m.parameters())
                if (p.passing != Passing::VALUE || p.type->kind() == TypeKind::VOID_TYPE)
                    throw std::invalid_argument("runtime methods require value parameters");
            m.m_runtimeExtensible = true;
            m.m_runtimeImplementationRequired = policy == RuntimeOverride::REQUIRED;
            return;
        }
        throw std::out_of_range("no own method to mark runtime extensible");
    }
    // Preserve the original direct-registration API for existing consumers.
    void mark_runtime_extensible(std::string_view name, bool required = false) {
        mark_runtime_extensible(name, required ? RuntimeOverride::REQUIRED
                                               : RuntimeOverride::FALLBACK_ALLOWED);
    }
    template <class Fn, class... D> void add_method(Name n, Fn fn, D... d) {
        require_unpublished();
        for (auto& m : m_methods)
            if (m.name().programmatic == n.programmatic)
                throw std::invalid_argument("duplicate method name");
        m_methods.push_back(CMethod::create(std::move(n), fn, std::move(d)...));
    }
    const auto& profiles() const noexcept {
        return m_profiles;
    }
    const CCompatibilityProfile& profile(std::string_view name) const {
        for (auto& p : m_profiles)
            if (p.name.programmatic == name)
                return p;
        throw std::out_of_range("unknown compatibility profile");
    }
    void add_profile(Name name, std::vector<CSerializedField> fields,
                     std::optional<Name> serialized_class_name = {}) {
        require_unpublished();
        name.validate();
        if (serialized_class_name)
            serialized_class_name->validate();
        for (auto& p : m_profiles)
            if (p.name.programmatic == name.programmatic)
                throw std::invalid_argument("duplicate profile");
        for (std::size_t i = 0; i < fields.size(); ++i) {
            auto& f = fields[i];
            bool found = false;
            for (auto& p : m_properties)
                if (p.name().programmatic == std::string_view(f.property))
                    found = true;
            if ((!found && !(f.custom_write && f.custom_stage && f.type)) || f.human.empty())
                throw std::invalid_argument("invalid profile field");
            for (std::size_t j = 0; j < i; ++j)
                if (fields[j].human == f.human ||
                    (!f.property.empty() && fields[j].property == f.property))
                    throw std::invalid_argument("duplicate profile field");
        }
        m_profiles.push_back({std::move(name), std::move(fields), std::move(serialized_class_name)});
    }
    template <class C, class T>
    void add_property(Name n, T C::* member, TypedType<T> type,
                      PropertyPresentation presentation = PropertyPresentation::NORMAL) {
        require_unpublished();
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
        for (auto p : properties())
            if (p->name().programmatic == n.programmatic || p->name().human == n.human)
                throw std::invalid_argument("duplicate property name");
        m_properties.emplace_back(std::move(n), member, std::move(type), presentation);
    }
    template <class C, class T, class Setter>
    void add_managed_property(Name n, T C::* member, TypedType<T> type, Setter setter,
                              PropertyPresentation presentation = PropertyPresentation::NORMAL) {
        require_unpublished();
        static_assert(
            serialization::FullySerializable<T>,
            "serializable property must implement both directions of every configured format");
        static_assert(std::is_copy_constructible_v<T> && std::is_invocable_v<Setter, C&, const T&>,
                      "managed property requires copy snapshots and a typed setter");
        for (auto p : properties())
            if (p->name().programmatic == n.programmatic || p->name().human == n.human)
                throw std::invalid_argument("duplicate property name");
        m_properties.emplace_back(std::move(n), member, std::move(type), std::move(setter),
                                 presentation);
    }
};
inline void CObject::setDynamicProperties(CDynamicPropertyBag next) {
    if (!next.empty() && !dynamic_property_schema())
        throw std::logic_error("dynamic property mode disabled");
    for (const auto& entry : next.entries()) {
        for (auto p : class_info().properties())
            if (p->name().programmatic == entry.key || p->name().human == entry.key)
                throw std::invalid_argument("dynamic property collides with declared property");
        for (const auto& field : genericProperties())
            if (field.key == entry.key)
                throw std::invalid_argument("dynamic property collides with recovered property");
        entry.value.type().validate(entry.value.address());
    }
    auto staged = next.empty() ? nullptr : std::make_unique<CDynamicPropertyBag>(std::move(next));
    replaceDynamicData(std::move(staged));
}

inline void visit_owned_resource_references(const CObject& obj,
                                            const ResourceReferenceVisitor& visit) {
    for (auto p : obj.class_info().properties())
        p->type().visitResourceReferences(p->address(obj), visit);
    for (const auto& entry : obj.dynamicProperties())
        entry.value.type().visitResourceReferences(entry.value.address(), visit);
}
} // namespace lo6rs
