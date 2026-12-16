/** @file
 * @brief Class definitions, inherited fields and methods, publication contracts.
 */
#pragma once
#include <lo6rs/reflection/property.hpp>
#include <lo6rs/reflection/method.hpp>
#include <lo6rs/reflection/compatibility.hpp>
#include <lo6rs/reflection/bridge_contract.hpp>
#include <lo6rs/reflection/object_view.hpp>
#include <ilcpl/object_handles.hpp>

namespace lo6rs {
// Normalize metadata into a fresh vector. No supplied value or type binding is
// changed before all keys, constraints and copies have succeeded.
namespace detail {
inline CResult<MetadataValues>
prepare_metadata_impl(const CMetadataSchema& schema, const MetadataValues& values,
                      MetadataTarget target, std::string_view owner, bool require_keys_bool,
                      CCallStackDebugContext& ctx,
                      [[maybe_unused]] bool allow_legacy_bool = false) {
    MetadataValues staged;
    staged.reserve(values.size());
    for (const auto& value : values) {
        const auto prefix = std::string(owner) + " metadata '" + std::string(value.m_key) + "': ";
        CCallStackDebugContext::CFrame frame(
            ctx, {"validate metadata", {}, std::string(value.m_key), std::string(owner)});
        const auto* definition_ptr = schema.find(value.m_key, target);
        if (!definition_ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_METADATA_DEFINITION,
                                   prefix + "undeclared key or wrong target"));
        if (find_metadata_value(staged, value.m_key))
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_METADATA_KEY, prefix + "duplicate key"));
        const auto& type = *definition_ptr->m_pType;
#if LO6RS_HAS_EXCEPTIONS
        // Legacy application descriptors are explicitly selected only by
        // migration-era publication entry points. Never retry a failed result.
        if (allow_legacy_bool && !type.supportsResultValueOperations()) {
            try {
                type.validateBoxed(value.m_value);
                staged.push_back(
                    {value.m_key, type.copyBoxed(value.m_value), definition_ptr->m_pType});
            } catch (const std::bad_alloc&) {
                throw;
            } catch (const std::exception& error) {
                LO6RS_FAIL(ctx,
                           CError(ErrorCode::INVALID_METADATA_DEFINITION, prefix + error.what()));
            }
            continue;
        }
#endif
        const auto valid = type.validateBoxedImpl(value.m_value, ctx);
        if (valid.encounteredError())
            return CResult<MetadataValues>::propagateFailure(valid);
        auto copied = type.copyBoxedImpl(value.m_value, ctx);
        if (copied.encounteredError())
            return CResult<MetadataValues>::propagateFailure(copied);
        staged.push_back(
            {value.m_key, take_fresh_success(std::move(copied)), definition_ptr->m_pType});
    }
    for (const auto& definition : schema.definitions())
        if (require_keys_bool && definition.m_bRequired &&
            metadata_applies(definition.m_target, target) &&
            !find_metadata_value(staged, definition.m_name.m_programmatic)) {
            CCallStackDebugContext::CFrame frame(ctx,
                                                 {"validate metadata",
                                                  {},
                                                  std::string(definition.m_name.m_programmatic),
                                                  std::string(owner)});
            LO6RS_FAIL(ctx, CError(ErrorCode::MISSING_METADATA_VALUE,
                                   std::string(owner) + " metadata '" +
                                       std::string(definition.m_name.m_programmatic) +
                                       "': required key missing"));
        }
    return staged;
}
} // namespace detail

namespace detail {
#if LO6RS_HAS_EXCEPTIONS
inline void register_class(CClassInfo&, bool internal_bool = false);
#endif
inline CResult<std::monostate> register_class_impl(CClassInfo&, bool, CCallStackDebugContext&,
                                                   bool);
inline CResult<std::monostate> publish_class_impl(CClassInfo&, const CMetadataSchema& (*)(), bool,
                                                  CCallStackDebugContext&, bool);
inline CResult<const CClassInfo*> register_runtime_class_impl(std::unique_ptr<CClassInfo>,
                                                              RuntimeClassFactory,
                                                              CCallStackDebugContext&, bool);
} // namespace detail
/** A native or authoritative runtime class definition.
 * Build before publication; inherited descriptors remain owned by their
 * declaring classes. Factories and metadata are executable-local bindings.
 */
class CClassInfo : public CObject {
    friend class CNormalClassInfo;
    struct CDeferredParent {};
    CClassInfo(CDeferredParent, CName name)
        : CObject(ReflectionAccess::DEFINITION), m_name(std::move(name)), m_pParent(nullptr) {}
    friend CResult<std::monostate> detail::publish_class_impl(CClassInfo&,
                                                              const CMetadataSchema& (*)(), bool,
                                                              CCallStackDebugContext&, bool);
    friend CResult<const CClassInfo*>
    detail::register_runtime_class_impl(std::unique_ptr<CClassInfo>, RuntimeClassFactory,
                                        CCallStackDebugContext&, bool);
    friend struct detail::CSelfReflectionBuilder;
    friend class serialization::CAssetContext;
    // Context-local class descriptors are retained by their instances and
    // by their derived descriptors. The factory itself must not form a cycle.
    std::weak_ptr<const CClassInfo> m_pLocalOwner;
    std::shared_ptr<const CClassInfo> m_pLocalParent;
    MetadataValues m_metadata;
    bool m_bPublished = false;
    bool m_bRecoveryOnly = false;
    bool m_bInspectionOnly = false;
    struct CPublicationMetadata {
        MetadataValues m_classValues;
        std::vector<MetadataValues> m_propertyValues;
    };
    CResult<CPublicationMetadata> preparePublicationImpl(const CMetadataSchema& schema,
                                                         bool require_keys_bool,
                                                         CCallStackDebugContext& ctx,
                                                         bool allow_legacy_bool) const {
        auto class_values = detail::prepare_metadata_impl(
            schema, m_metadata, MetadataTarget::CLASS_DEFINITION, m_name.m_programmatic,
            require_keys_bool, ctx, allow_legacy_bool);
        if (class_values.encounteredError())
            return CResult<CPublicationMetadata>::propagateFailure(class_values);
        CPublicationMetadata staged{detail::take_fresh_success(std::move(class_values)), {}};
        staged.m_propertyValues.reserve(m_properties.size());
        for (const auto& property : m_properties) {
            auto values =
                detail::prepare_metadata_impl(schema, property.m_metadata, MetadataTarget::PROPERTY,
                                              std::string(m_name.m_programmatic) + "::" +
                                                  std::string(property.name().m_programmatic),
                                              require_keys_bool, ctx, allow_legacy_bool);
            if (values.encounteredError())
                return CResult<CPublicationMetadata>::propagateFailure(values);
            staged.m_propertyValues.push_back(detail::take_fresh_success(std::move(values)));
        }
        const auto runtime = validateRuntimeDefinitionImpl(ctx);
        if (runtime.encounteredError())
            return CResult<CPublicationMetadata>::propagateFailure(runtime);
        return staged;
    }
    void publishMetadata(CPublicationMetadata staged) noexcept {
        m_metadata.swap(staged.m_classValues);
        for (std::size_t i = 0; i < m_properties.size(); ++i)
            m_properties[i].m_metadata.swap(staged.m_propertyValues[i]);
    }
    CResult<std::monostate> unpublishedImpl(CCallStackDebugContext& ctx) const {
        if (m_bPublished)
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "class definition already published"));
        return std::monostate{};
    }
    void requireUnpublished() const {
        CCallStackDebugContext ctx;
        requirePropertyBinding(unpublishedImpl(ctx));
    }
    CResult<std::monostate> propertyDefinitionImpl(const CName& name, const TypePtr& type,
                                                   PropertyPresentation presentation,
                                                   bool read_only,
                                                   CCallStackDebugContext& ctx) const {
        if (auto valid = unpublishedImpl(ctx); valid.encounteredError())
            return valid;
        if (m_bInspectionOnly != read_only)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                              read_only ? "read-only member requires an inspection-only class"
                                        : "inspection-only class cannot have writable properties"));
        if (auto valid = CProperty::validateDefinitionImpl(name, type, presentation, ctx);
            valid.encounteredError())
            return valid;
        for (const auto* ptr : properties())
            if (ptr->name().m_programmatic == name.m_programmatic ||
                ptr->name().m_human == name.m_human)
                LO6RS_FAIL(ctx,
                           CError(ErrorCode::INVALID_PROPERTY_STORAGE, "duplicate property name"));
        return std::monostate{};
    }
    template <class T>
    static CResult<std::monostate> collectionDefinitionImpl(const TypedType<T>& type,
                                                            CCallStackDebugContext& ctx) {
        if constexpr (detail::CIsStructuredCollection<T>::value &&
                      !detail::CSafeCopyAssignment<T>::value) {
            if (!type || (type->kind() != TypeKind::ARRAY && type->kind() != TypeKind::OPTIONAL))
                LO6RS_FAIL(ctx,
                           CError(ErrorCode::INVALID_PROPERTY_STORAGE,
                                  "nonassignable collection requires compositional descriptor"));
        }
        return std::monostate{};
    }
    CName m_name;
    const CClassInfo* m_pParent;
    ClassAccessor m_pStaticAccessor = nullptr;
    memory::Vector<CProperty> m_properties;
    memory::Vector<CCompatibilityProfile> m_profiles;
    memory::Vector<CMethod> m_methods;
    std::function<std::unique_ptr<CObject>()> m_factory;
    const ilcpl::CNativeType* m_pNativeObjectType{};
    CResult<ilcpl::CObjectHandle> (*m_pBorrowNative)(ilcpl::CObjectRegistry&, CObjectView,
                                                     CCallStackDebugContext&){};
    // Register direct adjustments from the exact exposed native type to each
    // declared C++ ancestor. No engine or semantic class layout is involved.
    template <class Concrete, class Base>
    static void registerNativeBases(ilcpl::CObjectRegistry& registry) {
        if constexpr (!std::same_as<Concrete, Base>)
            registry.template registerBase<Concrete, Base>();
        if constexpr (!std::same_as<Base, CObject>) {
            if constexpr (requires { typename Base::Lo6rsParent; }) {
                using Parent = typename Base::Lo6rsParent;
                static_assert(!std::same_as<Base, Parent> && std::derived_from<Base, Parent>);
                registerNativeBases<Concrete, Parent>(registry);
            } else
                registerNativeBases<Concrete, CObject>(registry);
        }
    }
    detail::UnknownMaker m_pGeneratedUnknown = nullptr;
    RuntimeClassFactory m_generatedRuntime;
    virtual CResult<std::monostate> validateRuntimeInstanceImpl(CObject&,
                                                                CCallStackDebugContext&) const {
        return std::monostate{};
    }
    virtual CResult<std::monostate> validateRuntimeDefinitionImpl(CCallStackDebugContext&) const {
        return std::monostate{};
    }

protected:
    template <class T>
    CResult<std::monostate>
    addRuntimePropertyImpl(CName name, TypedType<T> type, PropertyPresentation presentation,
                           CCallStackDebugContext& ctx, bool allow_legacy = false) {
        static_assert(
            serialization::FullySerializable<T>,
            "serializable property must implement both directions of every configured format");
        static_assert(std::is_copy_constructible_v<T> &&
                          ((std::is_copy_assignable_v<T> && std::is_move_assignable_v<T>) ||
                           detail::CIsStructuredCollection<T>::value),
                      "serializable property must support copy snapshots and assignment");
        if (auto valid = propertyDefinitionImpl(name, type, presentation, false, ctx);
            valid.encounteredError())
            return valid;
        if (auto valid = collectionDefinitionImpl(type, ctx); valid.encounteredError())
            return valid;
        if (!detail::valid_owned_value_layout(type))
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE,
                                   "unsupported runtime property type"));
#if LO6RS_HAS_EXCEPTIONS
        if (allow_legacy && !type->supportsResultValueOperations())
            type->validateBoxed(type->defaultValue());
        else
#endif
        {
            auto initial = type->defaultValueImpl(ctx);
            if (initial.encounteredError())
                return CResult<std::monostate>::propagateFailure(initial);
            if (auto valid = type->validateBoxedImpl(initial.value(), ctx);
                valid.encounteredError())
                return valid;
        }
        m_properties.push_back(CProperty(CProperty::CCheckedDefinition{}, std::move(name),
                                         std::move(type), presentation, true));
        return std::monostate{};
    }
    template <class T>
    [[nodiscard]] CResult<std::monostate>
    tryAddRuntimeProperty(CName name, TypedType<T> type,
                          PropertyPresentation presentation = PropertyPresentation::NORMAL) {
        CCallStackDebugContext ctx;
        return addRuntimePropertyImpl(std::move(name), std::move(type), presentation, ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    template <class T>
    void addRuntimeProperty(CName name, TypedType<T> type,
                            PropertyPresentation presentation = PropertyPresentation::NORMAL) {
        CCallStackDebugContext ctx;
        requirePropertyBinding(
            addRuntimePropertyImpl(std::move(name), std::move(type), presentation, ctx, true));
    }
#endif

public:
    CClassInfo(CName name, const CClassInfo* parent_ptr)
        : CClassInfo(CDeferredParent{}, std::move(name)) {
        m_pParent = parent_ptr;
        m_name.validate();
    }
    // Descriptor identity is its address. The registry, inherited layouts and
    // runtime slots borrow descriptors; never copy or replace one in place.
    CClassInfo(const CClassInfo&) = delete;
    CClassInfo& operator=(const CClassInfo&) = delete;
    CClassInfo(CClassInfo&&) = delete;
    CClassInfo& operator=(CClassInfo&&) = delete;
    ~CClassInfo() override = default;
    static const CClassInfo& GetStaticClassInfo() {
        return detail::descriptor_class<CClassInfo>();
    }
    LO6RS_DECLARE_NATIVE_CAST(CClassInfo, CObject);
    const CClassInfo& GetClassInfo() const override {
        return GetStaticClassInfo();
    }
    /// Switch to inspection-only before publication if no writable bindings exist.
    [[nodiscard]] CResult<std::monostate> tryMarkInspectionOnly() {
        CCallStackDebugContext ctx;
        if (m_bPublished)
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "class definition already published"));
        if (m_factory ||
            std::any_of(m_properties.begin(), m_properties.end(),
                        [](const auto& property) { return !property.readOnly(); }) ||
            std::any_of(m_methods.begin(), m_methods.end(),
                        [](const auto& method) { return !method.isConst(); }))
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "inspection-only class cannot have writable bindings"));
        m_bInspectionOnly = true;
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void markInspectionOnly() {
        requirePropertyBinding(tryMarkInspectionOnly());
    }
#endif
    bool inspectionOnly() const noexcept {
        return m_bInspectionOnly;
    }
    std::shared_ptr<const CClassInfo> contextOwner() const noexcept {
        return m_pLocalOwner.lock();
    }
    /// Non-null for metadata owned by a normal static class accessor.
    ClassAccessor staticClassAccessor() const noexcept {
        return m_pStaticAccessor;
    }
    bool nativeDefinition() const noexcept {
        return m_pNativeObjectType != nullptr;
    }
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
    /// Append a unique metadata key without relying on a throwing constructor.
    [[nodiscard]] CResult<std::monostate> tryAddMetadata(std::string_view key, memory::any value) {
        CCallStackDebugContext ctx;
        if (m_bPublished)
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "class definition already published"));
        return detail::append_metadata_impl(m_metadata, key, std::move(value),
                                            m_name.m_programmatic, ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void addMetadata(std::string_view key, memory::any value) {
        requirePropertyBinding(tryAddMetadata(key, std::move(value)));
    }
#endif
    /// Attach metadata to an own property before publication.
    [[nodiscard]] CResult<std::monostate>
    tryAddPropertyMetadata(std::string_view property, std::string_view key, memory::any value) {
        CCallStackDebugContext ctx;
        if (m_bPublished)
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "class definition already published"));
        for (auto& p : m_properties)
            if (p.name().m_programmatic == property)
                return detail::append_metadata_impl(
                    p.m_metadata, key, std::move(value),
                    std::string(m_name.m_programmatic) + "::" + std::string(property), ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_METADATA_DEFINITION,
                               std::string(m_name.m_programmatic) + "::" + std::string(property) +
                                   " metadata: no declared property"));
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void addPropertyMetadata(std::string_view property, std::string_view key, memory::any value) {
        requirePropertyBinding(tryAddPropertyMetadata(property, key, std::move(value)));
    }
#endif
    const CName& name() const noexcept {
        return m_name;
    }
    /// Register the native C++ object identity independently of constructibility.
    /// Runtime-only descriptors inherit the nearest native exposure contract.
    template <class C> [[nodiscard]] CResult<std::monostate> trySetNativeObjectType() {
        CCallStackDebugContext ctx;
        if (auto valid = unpublishedImpl(ctx); valid.encounteredError())
            return valid;
        static_assert(std::derived_from<C, CObject>);
        static_assert(detail::DeclaredNativeCast<C>,
                      "declare the native class with LO6RS_DECLARE_NATIVE_CAST");
        m_pNativeObjectType = &ilcpl::native_type<C>();
        m_pBorrowNative = [](ilcpl::CObjectRegistry& registry, CObjectView view,
                             CCallStackDebugContext& context) -> CResult<ilcpl::CObjectHandle> {
            auto exposed = view.readImpl(context);
            if (exposed.encounteredError())
                return CResult<ilcpl::CObjectHandle>::propagateFailure(exposed);
            const auto* ptr = object_cast<const C>(exposed.value());
            if (!ptr)
                LO6RS_FAIL(context, CError(ErrorCode::INVALID_PROPERTY_STORAGE,
                                           "incompatible native object exposure"));
            registerNativeBases<C, C>(registry);
            return view.readOnly()
                       ? registry.borrowGuarded(*ptr, view.lifetimeToken())
                       : registry.borrowGuarded(const_cast<C&>(*ptr), view.lifetimeToken());
        };
        return std::monostate{};
    }
    template <class C> void setNativeObjectType() {
        requirePropertyBinding(trySetNativeObjectType<C>());
    }
    const ilcpl::CNativeType& nativeObjectType() const noexcept {
        for (auto class_ptr = this; class_ptr; class_ptr = class_ptr->parent())
            if (class_ptr->m_pNativeObjectType)
                return *class_ptr->m_pNativeObjectType;
        return ilcpl::native_type<CObject>();
    }
    [[nodiscard]] CResult<ilcpl::CObjectHandle>
    tryBorrowNativeObject(ilcpl::CObjectRegistry& registry, CObjectView view) const {
        CCallStackDebugContext ctx;
        auto exposed = view.readImpl(ctx);
        if (exposed.encounteredError())
            return CResult<ilcpl::CObjectHandle>::propagateFailure(exposed);
        if (&exposed.value()->GetClassInfo() != this)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE,
                                   "native object exposure requires its authoritative descriptor"));
        for (auto class_ptr = this; class_ptr; class_ptr = class_ptr->parent())
            if (class_ptr->m_pBorrowNative)
                return class_ptr->m_pBorrowNative(registry, view, ctx);
        return view.readOnly() ? registry.borrowGuarded(*exposed.value(), view.lifetimeToken())
                               : registry.borrowGuarded(const_cast<CObject&>(*exposed.value()),
                                                        view.lifetimeToken());
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    ilcpl::CObjectHandle borrowNativeObject(ilcpl::CObjectRegistry& registry,
                                            CObjectView view) const {
        (void)view.read(); // Preserve the legacy expired-view exception category.
        auto result = tryBorrowNativeObject(registry, view);
        if (result.encounteredError())
            throw std::invalid_argument(result.getError()->what());
        return detail::take_fresh_success(std::move(result));
    }
#endif
    template <class C> [[nodiscard]] CResult<std::monostate> trySetFactory() {
        CCallStackDebugContext ctx;
        if (auto valid = unpublishedImpl(ctx); valid.encounteredError())
            return valid;
        if (m_bInspectionOnly)
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "inspection-only class cannot have a factory"));
        if constexpr (std::derived_from<C, CObject>) {
            auto native = trySetNativeObjectType<C>();
            if (native.encounteredError())
                return native;
        }
        if constexpr (std::derived_from<C, CObject> && std::default_initializable<C> &&
                      !std::is_abstract_v<C>)
            m_factory = []() -> std::unique_ptr<CObject> { return std::make_unique<C>(); };
        return std::monostate{};
    }
    template <class C> void setFactory() {
        requirePropertyBinding(trySetFactory<C>());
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
        return bool(m_factory) && !m_bRecoveryOnly && !m_bInspectionOnly;
    }
    /// Construct and validate a candidate before attaching contextual ownership.
    CResult<std::unique_ptr<CObject>> createImpl(CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(
            ctx, {"construct object", {}, {}, std::string(name().m_programmatic)});
        if (!constructible())
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_OBJECT_FACTORY_RESULT,
                                   "class has no public default factory"));
        auto object_ptr = m_factory();
        if (!object_ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_OBJECT_FACTORY_RESULT,
                                   "factory returned an incompatible object: null"));
        const auto checked = validateFactoryResultImpl(*object_ptr, ctx);
        if (checked.encounteredError())
            return CResult<std::unique_ptr<CObject>>::propagateFailure(checked);
        return object_ptr;
    }
    // Independent reconstruction factories must satisfy the same descriptor
    // and runtime bridge contract as registered runtime factories.
    CResult<std::monostate> validateFactoryResultImpl(CObject& object,
                                                      CCallStackDebugContext& ctx) const {
        if (m_bInspectionOnly)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_OBJECT_FACTORY_RESULT,
                                   "inspection-only class cannot be reconstructed"));
        if (&object.GetClassInfo() != this)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_OBJECT_FACTORY_RESULT,
                                   "factory returned an incompatible object"));
        const auto valid = validateRuntimeInstanceImpl(object, ctx);
        if (valid.encounteredError())
            return valid;
        if (auto owner_ptr = m_pLocalOwner.lock())
            object.m_pContextClass = std::move(owner_ptr);
        return std::monostate{};
    }
    [[nodiscard]] CResult<std::unique_ptr<CObject>> tryCreate() const {
        CCallStackDebugContext ctx;
        return createImpl(ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    std::unique_ptr<CObject> create() const {
        auto result = tryCreate();
        if (result.encounteredError()) {
            if (result.getError()->code() == ErrorCode::INVALID_PROPERTY_STORAGE)
                throw std::invalid_argument(result.describeError());
            throw std::logic_error(result.describeError());
        }
        return detail::take_fresh_success(std::move(result));
    }
    /// @exceptionsonly
    void validateFactoryResult(CObject& object) const {
        CCallStackDebugContext ctx;
        const auto result = validateFactoryResultImpl(object, ctx);
        if (result.encounteredError()) {
            if (result.getError()->code() == ErrorCode::INVALID_PROPERTY_STORAGE)
                throw std::invalid_argument(result.describeError());
            throw std::logic_error(result.describeError());
        }
    }
#endif
    const CClassInfo* parent() const noexcept {
        return m_pParent;
    }
    bool isA(const CClassInfo& other) const noexcept {
        for (auto ptr = this; ptr; ptr = ptr->m_pParent)
            if (ptr == &other)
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
    /// Nonthrowing discovery: preserve base-to-derived lookup precedence.
    const CProperty* findProperty(std::string_view name) const noexcept {
        if (m_pParent)
            if (const auto* ptr = m_pParent->findProperty(name))
                return ptr;
        for (const auto& p : m_properties)
            if (p.name().m_programmatic == name)
                return &p;
        return nullptr;
    }
    CResult<const CProperty*> propertyImpl(std::string_view name,
                                           CCallStackDebugContext& ctx) const {
        if (const auto* ptr = findProperty(name))
            return ptr;
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::UNKNOWN_PROPERTY, "unknown property: " + std::string(name)));
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    const CProperty& property(std::string_view name) const {
        CCallStackDebugContext ctx;
        const auto result = propertyImpl(name, ctx);
        if (result.encounteredError())
            throw std::out_of_range(result.getError()->what());
        return *result.value();
    }
#endif
    const auto& ownMethods() const noexcept {
        return m_methods;
    }
    std::vector<const CMethod*> methods() const {
        auto v = m_pParent ? m_pParent->methods() : std::vector<const CMethod*>{};
        // A derived declaration hides the entire inherited name group, as
        // before overload support. Own overloads remain individually visible.
        for (auto& m : m_methods) {
            auto it = std::find_if(v.begin(), v.end(), [&](auto ptr) {
                return ptr->name().m_programmatic == m.name().m_programmatic;
            });
            if (it != v.end() && std::none_of(m_methods.begin(), m_methods.end(),
                                              [&](const CMethod& own) { return &own == *it; })) {
                const auto position = it - v.begin();
                std::erase_if(v, [&](auto ptr) {
                    return ptr->name().m_programmatic == m.name().m_programmatic;
                });
                v.insert(v.begin() + position, &m);
            } else
                v.push_back(&m);
        }
        return v;
    }
    /// All visible signatures under one programmatic method name.
    std::vector<const CMethod*> methodOverloads(std::string_view n) const {
        auto group = methods();
        std::erase_if(group, [&](auto ptr) { return ptr->name().m_programmatic != n; });
        return group;
    }
    /// Checked lookup requires an unambiguous single signature.
    CResult<const CMethod*> methodImpl(std::string_view n, CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(
            ctx, {"lookup method", {}, std::string(n), std::string(m_name.m_programmatic)});
        const auto group = methodOverloads(n);
        if (group.empty())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNKNOWN_METHOD, "unknown method"));
        if (group.size() != 1)
            LO6RS_FAIL(ctx, CError(ErrorCode::AMBIGUOUS_METHOD,
                                   "ambiguous method name; inspect methodOverloads"));
        return group.front();
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    const CMethod& method(std::string_view n) const {
        CCallStackDebugContext ctx;
        auto result = methodImpl(n, ctx);
        if (auto* error_ptr = result.getError()) {
            if (error_ptr->code() == ErrorCode::UNKNOWN_METHOD)
                throw std::out_of_range(error_ptr->what());
            throw std::invalid_argument(error_ptr->what());
        }
        return *result.value();
    }
#endif
    // Method descriptor addresses are stable once published; runtime bindings
    // refer to these exact descriptors rather than duplicating their signatures.
    [[nodiscard]] CResult<std::monostate> tryMarkRuntimeExtensible(std::string_view name,
                                                                   RuntimeOverride policy) {
        CCallStackDebugContext ctx;
        if (m_bPublished)
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "class definition already published"));
        if (policy != RuntimeOverride::REQUIRED && policy != RuntimeOverride::FALLBACK_ALLOWED)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RUNTIME_DEFINITION,
                                   "invalid RuntimeOverride policy"));
        if (methodOverloads(name).size() > 1)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RUNTIME_DEFINITION,
                                   "runtime override requires a unique method name"));
        for (auto& m : m_methods) {
            if (m.name().m_programmatic != name)
                continue;
            if (m.returnPassing() != Passing::VALUE)
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RUNTIME_DEFINITION,
                                       "runtime methods require value results"));
            for (const auto& p : m.parameters())
                if (p.m_passing != Passing::VALUE ||
                    (p.m_pType && p.m_pType->kind() == TypeKind::VOID_TYPE) ||
                    (!p.m_pType && !p.m_pNativeValue->m_pCopyBoxed))
                    LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RUNTIME_DEFINITION,
                                           "runtime methods require value parameters"));
            if (!m.semanticReturnType() && !m.nativeResult().m_pCopyBoxed)
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RUNTIME_DEFINITION,
                                       "native runtime result must be copyable or void"));
            m.m_bRuntimeExtensible = true;
            m.m_bRuntimeImplementationRequired = policy == RuntimeOverride::REQUIRED;
            return std::monostate{};
        }
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::UNKNOWN_METHOD, "no own method to mark runtime extensible"));
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void markRuntimeExtensible(std::string_view name, RuntimeOverride policy) {
        requirePropertyBinding(tryMarkRuntimeExtensible(name, policy));
    }
    // Preserve the original direct-registration API for existing consumers.
    /// @exceptionsonly
    void markRuntimeExtensible(std::string_view name, bool required_bool = false) {
        markRuntimeExtensible(name, required_bool ? RuntimeOverride::REQUIRED
                                                  : RuntimeOverride::FALLBACK_ALLOWED);
    }
#endif
    template <class Fn, class... D> void addMethod(CName n, Fn fn, D... d) {
        requireUnpublished();
        addMethodDescriptor(CMethod::create(std::move(n), fn, std::move(d)...));
    }
    template <class Fn, class... D> void addNativeMethod(CName n, Fn fn, D... d) {
        requireUnpublished();
        addMethodDescriptor(CMethod::createNative(std::move(n), fn, std::move(d)...));
    }
    // The generated method list uses the ordinary semantic registration by
    // default; an explicit marker selects the descriptor-free alternative.
    template <class Fn, class... D> void addGeneratedMethod(CName n, Fn fn, D... d) {
        addMethod(std::move(n), fn, std::move(d)...);
    }
    template <class Fn, class... D>
    void addGeneratedMethod(CName n, Fn fn, CNativeMethodSignature, D... d) {
        addNativeMethod(std::move(n), fn, std::move(d)...);
    }

public:
    /// Register a prepared method atomically; invalid overloads leave the class unchanged.
    [[nodiscard]] CResult<std::monostate> tryAddMethodDescriptor(CMethod method) {
        CCallStackDebugContext ctx;
        if (m_bPublished)
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "class definition already published"));
        if (m_bInspectionOnly && !method.isConst())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "inspection-only class requires const methods"));
        for (const auto& existing : m_methods) {
            if (existing.name().m_programmatic != method.name().m_programmatic)
                continue;
            if (existing.isRuntimeExtensible())
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RUNTIME_DEFINITION,
                                       "runtime override requires a unique method name"));
            if (existing.name().m_human != method.name().m_human)
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RUNTIME_DEFINITION,
                                       "overload group requires one display name"));
            const auto a = existing.nativeSignature().m_parameters;
            const auto b = method.nativeSignature().m_parameters;
            if (existing.isConst() == method.isConst() && a.size() == b.size() &&
                std::equal(a.begin(), a.end(), b.begin(), [](const auto& left, const auto& right) {
                    return left.m_pType->id() == right.m_pType->id();
                }))
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RUNTIME_DEFINITION,
                                       "duplicate method signature"));
        }
        m_methods.push_back(std::move(method));
        return std::monostate{};
    }

private:
    void addMethodDescriptor(CMethod method) {
        requirePropertyBinding(tryAddMethodDescriptor(std::move(method)));
    }

public:
    const auto& profiles() const noexcept {
        return m_profiles;
    }
    const CCompatibilityProfile* findProfile(std::string_view name) const noexcept {
        for (const auto& p : m_profiles)
            if (p.m_name.m_programmatic == name)
                return &p;
        return nullptr;
    }
    CResult<const CCompatibilityProfile*> profileImpl(std::string_view name,
                                                      CCallStackDebugContext& ctx) const {
        if (const auto* ptr = findProfile(name))
            return ptr;
        LO6RS_FAIL(
            ctx, CError(ErrorCode::UNKNOWN_COMPATIBILITY_PROFILE, "unknown compatibility profile"));
    }
    CResult<std::monostate> validateProfileImpl(const CCompatibilityProfile& profile,
                                                CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(ctx, {"validate compatibility profile",
                                                   {},
                                                   std::string(profile.m_name.m_programmatic),
                                                   std::string(m_name.m_programmatic)});
        const auto name = profile.m_name.validateImpl(ctx);
        if (name.encounteredError())
            return name;
        if (profile.m_serializedClassName) {
            const auto serialized_name = profile.m_serializedClassName->validateImpl(ctx);
            if (serialized_name.encounteredError())
                return serialized_name;
        }
        const auto& fields = profile.m_fields;
        if (profile.m_pTranslation &&
            (!profile.m_pTranslation->m_createSource || !profile.m_pTranslation->m_projectSource ||
             !profile.m_pTranslation->m_applySource || fields.empty()))
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_COMPATIBILITY_PROFILE,
                                   "incomplete class translation"));
        for (std::size_t i = 0; i < fields.size(); ++i) {
            auto& f = fields[i];
            if (profile.m_pTranslation &&
                (!f.m_property.empty() || !f.m_customWrite || !f.m_customStage || !f.m_pType))
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_COMPATIBILITY_PROFILE,
                                       "class translation requires source field adapters"));
            bool found = false;
            for (auto& p : m_properties)
                if (p.name().m_programmatic == std::string_view(f.m_property))
                    found = true;
            if ((!found && !(f.m_customWrite && f.m_customStage && f.m_pType)) || f.m_human.empty())
                LO6RS_FAIL(
                    ctx, CError(ErrorCode::INVALID_COMPATIBILITY_PROFILE, "invalid profile field"));
            // An incomplete custom adapter must never be selected by the writer.
            if (bool(f.m_customWrite) != bool(f.m_customStage) || (f.m_customWrite && !f.m_pType))
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_COMPATIBILITY_PROFILE,
                                       "incomplete profile field adapter"));
            for (std::size_t j = 0; j < i; ++j)
                if (fields[j].m_human == f.m_human ||
                    (!f.m_property.empty() && fields[j].m_property == f.m_property))
                    LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_COMPATIBILITY_PROFILE,
                                           "duplicate profile field"));
        }
        return std::monostate{};
    }
    CResult<std::monostate> addProfileImpl(CCompatibilityProfile profile,
                                           CCallStackDebugContext& ctx) {
        if (m_bPublished)
            LO6RS_FAIL(ctx, CError(ErrorCode::CLASS_DEFINITION_PUBLISHED,
                                   "class definition already published"));
        if (findProfile(profile.m_name.m_programmatic))
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_COMPATIBILITY_PROFILE, "duplicate profile"));
        const auto status = validateProfileImpl(profile, ctx);
        if (status.encounteredError())
            return status;
        m_profiles.push_back(std::move(profile));
        return std::monostate{};
    }
    [[nodiscard]] CResult<std::monostate> tryAddProfile(CCompatibilityProfile profile) {
        CCallStackDebugContext ctx;
        return addProfileImpl(std::move(profile), ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    const CCompatibilityProfile& profile(std::string_view name) const {
        CCallStackDebugContext ctx;
        const auto result = profileImpl(name, ctx);
        if (result.encounteredError())
            throw std::out_of_range(result.getError()->what());
        return *result.value();
    }
    /// @exceptionsonly
    void validateProfile(const CCompatibilityProfile& profile) const {
        CCallStackDebugContext ctx;
        const auto result = validateProfileImpl(profile, ctx);
        if (result.encounteredError())
            throw std::invalid_argument(result.getError()->what());
    }
    /// @exceptionsonly
    void addProfile(CName name, std::vector<CSerializedField> fields,
                    std::optional<CName> serialized_class_name = {}) {
        auto result =
            tryAddProfile({std::move(name), std::move(fields), std::move(serialized_class_name)});
        if (result.encounteredError()) {
            if (result.getError()->code() == ErrorCode::CLASS_DEFINITION_PUBLISHED)
                throw std::logic_error(result.getError()->what());
            throw std::invalid_argument(result.getError()->what());
        }
    }
#endif
    /// Read-only members belong to inspection-only metaclasses. Ordinary
    /// serializable classes retain their existing read/write field contract.
    template <class C, class T, class Getter>
    [[nodiscard]] CResult<std::monostate> tryAddReadOnlyProperty(CName name, TypedType<T> type_ptr,
                                                                 Getter getter) {
        CCallStackDebugContext ctx;
        if (auto valid = propertyDefinitionImpl(name, type_ptr, PropertyPresentation::NON_EDITABLE,
                                                true, ctx);
            valid.encounteredError())
            return valid;
        m_properties.push_back(CProperty::checkedReadOnly<C, T>(
            std::move(name), std::move(type_ptr), std::move(getter)));
        return std::monostate{};
    }
    template <class C, class T, class Getter>
    void addReadOnlyProperty(CName name, TypedType<T> type_ptr, Getter getter) {
        requirePropertyBinding(
            tryAddReadOnlyProperty<C, T>(std::move(name), std::move(type_ptr), std::move(getter)));
    }
    template <class C, class T>
    [[nodiscard]] CResult<std::monostate>
    tryAddProperty(CName n, T C::* member_ptr, TypedType<T> type,
                   PropertyPresentation presentation = PropertyPresentation::NORMAL) {
        static_assert(
            serialization::FullySerializable<T>,
            "serializable property must implement both directions of every configured format");
        static_assert(std::is_copy_constructible_v<T> &&
                          ((std::is_copy_assignable_v<T> && std::is_move_assignable_v<T>) ||
                           detail::CIsStructuredCollection<T>::value),
                      "serializable property must support copy snapshots and assignment");
        CCallStackDebugContext ctx;
        if (auto valid = propertyDefinitionImpl(n, type, presentation, false, ctx);
            valid.encounteredError())
            return valid;
        if (!member_ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null member pointer"));
        if (auto valid = collectionDefinitionImpl(type, ctx); valid.encounteredError())
            return valid;
        m_properties.push_back(CProperty(CProperty::CCheckedDefinition{}, std::move(n), member_ptr,
                                         std::move(type), presentation));
        return std::monostate{};
    }
    template <class C, class T>
    void addProperty(CName n, T C::* member_ptr, TypedType<T> type,
                     PropertyPresentation presentation = PropertyPresentation::NORMAL) {
        requirePropertyBinding(
            tryAddProperty(std::move(n), member_ptr, std::move(type), presentation));
    }

private:
    static void requirePropertyBinding(const CResult<std::monostate>& result) {
#if LO6RS_HAS_EXCEPTIONS
        if (const auto* error_ptr = result.getError()) {
            if (error_ptr->code() == ErrorCode::UNKNOWN_PROPERTY ||
                error_ptr->code() == ErrorCode::UNKNOWN_METHOD)
                throw std::out_of_range(error_ptr->what());
            if (error_ptr->code() == ErrorCode::UNSUPPORTED_PROPERTY_OPERATION)
                throw std::logic_error(error_ptr->what());
            throw std::invalid_argument(error_ptr->what());
        }
#else
        // Unchecked static registration has no recoverable failure contract.
        // Runtime builders should use the checked APIs instead.
        if (result.encounteredError())
            std::terminate();
#endif
    }

public:
    /// Select a same-native-storage codec for the ordinary reflected field.
    /// Renaming profiles retain this binding; custom adapters override it.
    /// The descriptor's physical validation and replacement guards still apply.
    [[nodiscard]] CResult<std::monostate> trySetPropertyFieldType(std::string_view name,
                                                                  TypePtr type_ptr) {
        CCallStackDebugContext ctx;
        if (m_bPublished)
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "class definition already published"));
        for (auto& property : m_properties) {
            if (property.name().m_programmatic != name)
                continue;
            if (!type_ptr || property.isRuntime() || property.readOnly() ||
                property.hasManagedSetter() || property.hasFieldType() ||
                type_ptr->nativeType() != property.type().nativeType())
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE,
                                       "invalid native property field type"));
            property.m_pFieldType = std::move(type_ptr);
            return std::monostate{};
        }
        LO6RS_FAIL(ctx, CError(ErrorCode::UNKNOWN_PROPERTY, "no own property for field type"));
    }
    void setPropertyFieldType(std::string_view name, TypePtr type_ptr) {
        requirePropertyBinding(trySetPropertyFieldType(name, std::move(type_ptr)));
    }
    /// Select a same-native-type value view for editors and the rich script adapter.
    /// Native reflection and serialization remain independently selected.
    [[nodiscard]] CResult<std::monostate> trySetPropertyInteractionType(std::string_view name,
                                                                        TypePtr type_ptr) {
        CCallStackDebugContext ctx;
        if (m_bPublished)
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "class definition already published"));
        for (auto& property : m_properties) {
            if (property.name().m_programmatic != name)
                continue;
            if (!type_ptr || property.isRuntime() || property.readOnly() ||
                property.hasManagedSetter() || property.m_pInteractionType ||
                type_ptr->nativeType() != property.type().nativeType())
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE,
                                       "invalid native property interaction type"));
            property.m_pInteractionType = std::move(type_ptr);
            return std::monostate{};
        }
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::UNKNOWN_PROPERTY, "no own property for interaction type"));
    }
    void setPropertyInteractionType(std::string_view name, TypePtr type_ptr) {
        requirePropertyBinding(trySetPropertyInteractionType(name, std::move(type_ptr)));
    }

private:
    template <class T>
    CResult<CProperty*> constraintTargetImpl(std::string_view name, bool has_callback,
                                             CCallStackDebugContext& ctx) {
        if (m_bPublished)
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "class definition already published"));
        for (auto& property : m_properties) {
            if (property.name().m_programmatic != name)
                continue;
            if (!has_callback || property.isRuntime() || property.readOnly() ||
                property.hasManagedSetter() || property.hasConstraint() ||
                property.type().nativeType() != ilcpl::type_id<T>())
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE,
                                       "invalid native property constraint"));
            return &property;
        }
        LO6RS_FAIL(ctx, CError(ErrorCode::UNKNOWN_PROPERTY, "no own property for constraint"));
    }

public:
    /// Attach one read-only, deterministic validation callback to an own native
    /// property before publication. Throw on rejection. This changes neither
    /// the reusable CType nor its physical schema or semantic default.
    /// Runtime, managed and read-only properties do not accept this policy.
    template <class T>
        requires std::same_as<T, std::remove_cvref_t<T>>
    void addPropertyConstraint(std::string_view name, std::function<void(const T&)> constraint) {
        CCallStackDebugContext ctx;
        auto target = constraintTargetImpl<T>(name, bool(constraint), ctx);
        if (target.encounteredError())
            requirePropertyBinding(CResult<std::monostate>::propagateFailure(target));
        auto& property = *target.value();
        property.m_constraint = [constraint = std::move(constraint)](const void* ptr) {
            constraint(*static_cast<const T*>(ptr));
        };
        property.m_pConstraintAddress = [](const memory::any& value) -> const void* {
            return std::addressof(memory::any_cast<const T&>(value));
        };
    }
    /// Result-native property-local constraint, using the active diagnostic context.
    template <class T, class Callback>
        requires std::same_as<T, std::remove_cvref_t<T>> &&
                 std::is_invocable_r_v<CType::OperationResult, const Callback&, const T&,
                                       CCallStackDebugContext&>
    [[nodiscard]] CResult<std::monostate> tryAddPropertyConstraint(std::string_view name,
                                                                   Callback callback) {
        CCallStackDebugContext ctx;
        std::function<CType::OperationResult(const T&, CCallStackDebugContext&)> constraint(
            std::move(callback));
        auto target = constraintTargetImpl<T>(name, bool(constraint), ctx);
        if (target.encounteredError())
            return CResult<std::monostate>::propagateFailure(target);
        auto& property = *target.value();
        property.m_resultConstraint =
            [constraint = std::move(constraint)](const void* ptr, CCallStackDebugContext& ctx) {
                return constraint(*static_cast<const T*>(ptr), ctx);
            };
        property.m_pConstraintAddress = [](const memory::any& value) -> const void* {
            return memory::any_cast<T>(&value);
        };
        return std::monostate{};
    }
    template <class T, class Callback>
        requires std::same_as<T, std::remove_cvref_t<T>> &&
                 std::is_invocable_r_v<CType::OperationResult, const Callback&, const T&,
                                       CCallStackDebugContext&>
    void addPropertyConstraint(std::string_view name, Callback callback) {
        requirePropertyBinding(tryAddPropertyConstraint<T>(name, std::move(callback)));
    }
    template <class C, class T, class Setter>
    [[nodiscard]] CResult<std::monostate>
    tryAddManagedProperty(CName n, T C::* member_ptr, TypedType<T> type, Setter setter,
                          PropertyPresentation presentation = PropertyPresentation::NORMAL) {
        static_assert(
            serialization::FullySerializable<T>,
            "serializable property must implement both directions of every configured format");
        static_assert(std::is_copy_constructible_v<T> &&
                          (std::is_invocable_v<Setter, C&, const T&> ||
                           std::is_invocable_r_v<CType::OperationResult, const Setter&, C&,
                                                 const T&, CCallStackDebugContext&>),
                      "managed property requires copy snapshots and a typed setter");
        CCallStackDebugContext ctx;
        if (auto valid = propertyDefinitionImpl(n, type, presentation, false, ctx);
            valid.encounteredError())
            return valid;
        if (!member_ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null member pointer"));
        CProperty property(CProperty::CCheckedDefinition{}, std::move(n), member_ptr,
                           std::move(type), presentation);
        property.template attachSetter<C, T>(std::move(setter));
        m_properties.push_back(std::move(property));
        return std::monostate{};
    }
    template <class C, class T, class Setter>
    void addManagedProperty(CName n, T C::* member_ptr, TypedType<T> type, Setter setter,
                            PropertyPresentation presentation = PropertyPresentation::NORMAL) {
        requirePropertyBinding(tryAddManagedProperty(std::move(n), member_ptr, std::move(type),
                                                     std::move(setter), presentation));
    }
};
/// Native metadata has one permanent identity. Publish the accessor's slot
/// before resolving even the parent, so a recursive query observes that identity.
/// Only identity is usable until the parent and the remaining definition are set.
class CNormalClassInfo final : public CClassInfo {
public:
    CNormalClassInfo(CNormalClassInfo** self_ptr, CName name, ClassAccessor parent,
                     ClassAccessor accessor)
        : CClassInfo(CDeferredParent{}, std::move(name)) {
        *self_ptr = this;
        auto clear_slot = [self_ptr](CNormalClassInfo*) noexcept { *self_ptr = nullptr; };
        std::unique_ptr<CNormalClassInfo, decltype(clear_slot)> rollback(this, clear_slot);
        // Parent lookup must not be performed in the base initializer or at the call site.
        m_pStaticAccessor = accessor;
        m_pParent = parent ? &parent() : nullptr;
        m_name.validate();
        (void)rollback.release();
    }
};
inline CClassReference::CClassReference(const CClassInfo* ptr) : m_value(ptr) {
    if (ptr) {
        if (auto accessor = ptr->staticClassAccessor())
            m_value = accessor;
        else if (auto owner_ptr = ptr->contextOwner())
            m_value = std::move(owner_ptr);
    }
}
namespace detail {
inline CType::OperationResult validate_dynamic_keys_impl(const CObject& object,
                                                         const CDynamicPropertyBag& next,
                                                         CCallStackDebugContext& ctx) {
    if (object.definitionObject())
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "read-only definition cannot have dynamic properties"));
    if (!next.empty() && !dynamic_property_schema())
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "dynamic property mode disabled"));
    for (const auto& entry : next.entries()) {
        CCallStackDebugContext::CFrame field_frame(
            ctx, {"validate dynamic property", {}, std::string(entry.m_key)});
        for (auto ptr : object.GetClassInfo().properties())
            if (ptr->name().m_programmatic == entry.m_key || ptr->name().m_human == entry.m_key)
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_METADATA_KEY,
                                       "dynamic property collides with declared property"));
        for (const auto& field : object.genericProperties())
            if (field.m_key == entry.m_key)
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_METADATA_KEY,
                                       "dynamic property collides with recovered property"));
    }
    return std::monostate{};
}
} // namespace detail
inline CResult<std::monostate> CObject::setDynamicPropertiesImpl(CDynamicPropertyBag next,
                                                                 CCallStackDebugContext& ctx) {
    CCallStackDebugContext::CFrame frame(ctx, {"publish dynamic properties"});
    auto keys = detail::validate_dynamic_keys_impl(*this, next, ctx);
    if (keys.encounteredError())
        return keys;
    for (const auto& entry : next.entries()) {
        CCallStackDebugContext::CFrame field_frame(
            ctx, {"validate dynamic property", {}, std::string(entry.m_key)});
        const auto address = entry.m_value.addressImpl(ctx);
        if (address.encounteredError())
            return CType::OperationResult::propagateFailure(address);
        const auto valid = entry.m_value.descriptor()->validateImpl(address.value(), ctx);
        if (valid.encounteredError())
            return valid;
    }
    auto staged_ptr =
        next.empty() ? nullptr : std::make_unique<CDynamicPropertyBag>(std::move(next));
    replaceDynamicData(std::move(staged_ptr));
    return std::monostate{};
}
inline void CObject::setDynamicProperties(CDynamicPropertyBag next) {
    CCallStackDebugContext ctx;
    detail::require_dynamic_status(detail::validate_dynamic_keys_impl(*this, next, ctx).getError());
    for (const auto& entry : next.entries()) {
        entry.m_value.type().validate(entry.m_value.address());
    }
    auto staged_ptr =
        next.empty() ? nullptr : std::make_unique<CDynamicPropertyBag>(std::move(next));
    replaceDynamicData(std::move(staged_ptr));
}

inline void visit_owned_resource_references(const CObject& obj,
                                            const ResourceReferenceVisitor& visit) {
    for (auto ptr : obj.GetClassInfo().properties())
        ptr->type().visitResourceReferences(ptr->address(obj), visit);
    for (const auto& entry : obj.dynamicProperties())
        entry.m_value.type().visitResourceReferences(entry.m_value.address(), visit);
}
} // namespace lo6rs
