/** @file
 * @brief Application-owned named serialization configurations.
 */
#pragma once
#include <lo6rs/configured_stream.hpp>
#include <map>

namespace lo6rs::serialization {
using DefaultSerializationTypes = CPreparedSerializationPlan::DefaultSerializationTypes;
/// Registry of immutable prepared plans in one unsigned int ID space.
/// Each instance starts with the standard modes. Configure before sharing;
/// concurrent registry mutation requires external synchronization.
class CSerializationRegistry {
public:
    using Plan = std::shared_ptr<const CPreparedSerializationPlan>;

private:
    std::map<unsigned int, Plan> m_modes;
    struct CClassOverride {
        Plan m_pPlan;
    };
    struct CClassReferenceLess {
        bool operator()(const CClassReference& left, const CClassReference& right) const {
            return std::less<const CClassInfo*>{}(left.get(), right.get());
        }
    };
    using ClassOverrides = std::map<CClassReference, CClassOverride, CClassReferenceLess>;
    std::map<unsigned int, ClassOverrides> m_classOverrides;

    void insertClassMode(unsigned int mode, const CClassInfo& cls, Plan plan_ptr) {
        auto class_ref = detail::retain_serialization_class(cls);
        if (!m_classOverrides[mode]
                 .emplace(std::move(class_ref), CClassOverride{std::move(plan_ptr)})
                 .second)
            throw CLegacyException("duplicate class serialization override");
    }
    CClassOverride& requireClassMode(unsigned int mode, const CClassInfo& cls) {
        (void)lookup(mode);
        auto modes = m_classOverrides.find(mode);
        if (modes != m_classOverrides.end()) {
            auto entry = modes->second.find(CClassReference(&cls));
            if (entry != modes->second.end())
                return entry->second;
        }
        throw CLegacyException("unknown class serialization override");
    }
    static Plan prepare(CDocumentConfiguration configuration) {
        return std::make_shared<const CPreparedSerializationPlan>(std::move(configuration));
    }

public:
    CSerializationRegistry() {
        registerMode(DefaultSerializationTypes::TEXT, CDocumentConfiguration::text());
        registerMode(DefaultSerializationTypes::BINARY, CDocumentConfiguration::binary());
        registerMode(DefaultSerializationTypes::WIRE, CDocumentConfiguration::wire());
    }
    // Ordinary application modes.
    /// Register a new ID; existing IDs (including reserved ones) reject.
    void registerMode(unsigned int mode, CDocumentConfiguration configuration) {
        if (m_modes.contains(mode))
            throw CLegacyException("duplicate serialization mode");
        m_modes.emplace(mode, prepare(std::move(configuration)));
    }
    /// Deliberately change an existing mapping, including a standard mode.
    /// A failed preparation leaves the old plan installed.
    void replaceMode(unsigned int mode, CDocumentConfiguration configuration) {
        const auto it = m_modes.find(mode);
        if (it == m_modes.end())
            throw CLegacyException("unknown serialization mode");
        it->second = prepare(std::move(configuration));
    }
    /// Return an owning snapshot, valid even after explicit replacement.
    Plan lookup(unsigned int mode) const {
        const auto it = m_modes.find(mode);
        if (it == m_modes.end())
            throw CLegacyException("unknown serialization mode");
        return it->second;
    }

    // Exact-class overrides: independent of the ordinary mode map.
    /// Resolve an application override by exact descriptor identity, without
    /// constructing an object. Null means no override, not rejection.
    Plan lookupClassOverride(unsigned int mode, const CClassInfo& cls) const {
        (void)lookup(mode);
        const auto modes = m_classOverrides.find(mode);
        if (modes == m_classOverrides.end())
            return {};
        const auto entry = modes->second.find(CClassReference(&cls));
        return entry == modes->second.end() ? Plan{} : entry->second.m_pPlan;
    }
    // Choose the representation explicitly; none of these changes the class itself.
    /// Install an independent compiled document configuration for this class.
    void registerClassDocument(unsigned int mode, const CClassInfo& cls,
                               CDocumentConfiguration configuration) {
        if (lookupClassOverride(mode, cls))
            throw CLegacyException("duplicate class serialization override");
        insertClassMode(mode, cls, prepare(std::move(configuration)));
    }
    /// Install a direct structural body for its exact target class.
    void registerClassLayout(unsigned int mode, const CReflectedRecordLayout& layout) {
        const auto& cls = layout.targetClass();
        if (lookupClassOverride(mode, cls))
            throw CLegacyException("duplicate class serialization override");
        insertClassMode(mode, cls, std::make_shared<const CPreparedSerializationPlan>(layout));
    }
    /// Bypass the class's virtual policy using the current ordinary mode snapshot.
    /// Subsequent replacement of the ordinary mode does not change this override.
    void registerOrdinaryClassMode(unsigned int mode, const CClassInfo& cls) {
        insertClassMode(mode, cls, lookup(mode));
    }
    /// Replace an existing override with a new structural snapshot.
    void replaceClassLayout(unsigned int mode, const CReflectedRecordLayout& layout) {
        auto& entry = requireClassMode(mode, layout.targetClass());
        entry.m_pPlan = std::make_shared<const CPreparedSerializationPlan>(layout);
    }
    /// Replace an existing override with an independent whole-document plan.
    void replaceClassDocument(unsigned int mode, const CClassInfo& cls,
                              CDocumentConfiguration configuration) {
        auto& entry = requireClassMode(mode, cls);
        entry.m_pPlan = prepare(std::move(configuration));
    }
    /// Replace an existing override with the current ordinary mode snapshot.
    void replaceOrdinaryClassMode(unsigned int mode, const CClassInfo& cls) {
        auto& entry = requireClassMode(mode, cls);
        entry.m_pPlan = lookup(mode);
    }
    /// Restore normal virtual selection for this class and mode.
    void removeClassMode(unsigned int mode, const CClassInfo& cls) {
        (void)requireClassMode(mode, cls);
        auto modes = m_classOverrides.find(mode);
        modes->second.erase(CClassReference(&cls));
        if (modes->second.empty())
            m_classOverrides.erase(modes);
    }

    // Resolve and use prepared plans.
    /// Resolve an application override first, then the root object's virtual policy.
    /// A null selection rejects before any document I/O takes place.
    Plan select(const CObject& object, unsigned int mode) const {
        if (auto override_ptr = lookupClassOverride(mode, object.GetClassInfo()))
            return override_ptr;
        auto plan_ptr = object.selectSerialization(mode, *this, lookup(mode));
        if (!plan_ptr)
            throw CLegacyException("serialization mode rejected by object");
        return plan_ptr;
    }
    /// Freeze a structural class body for an enclosing layout, using the same
    /// application-before-class precedence. Supply a prototype independent of
    /// unread field values. Whole-document selections are not inline bodies.
    std::shared_ptr<const CReflectedRecordLayout> selectInlineLayout(const CObject& prototype,
                                                                     unsigned int mode) const {
        auto layout_ptr = select(prototype, mode)->inlineLayout();
        if (&layout_ptr->targetClass() != &prototype.GetClassInfo())
            throw CLegacyException("selected inline body class mismatch");
        return layout_ptr;
    }
    /// Opt into ordinary native Text document body selection. Owns an immutable
    /// registry snapshot; the same policy is required on the reader and writer.
    CContext textDocumentContext(unsigned int mode, const CContext& options = {}) const;
    /// Opt into length-delimited selected embedded bodies in eligible Binary or
    /// byte-oriented Wire documents. Both peers need the same policy.
    CContext binaryInlineContext(unsigned int mode, const CContext& options = {}) const;
};
namespace detail {
class CRegisteredTextClassBodies final : public CTextClassBodyDispatch {
    const CSerializationRegistry m_registry;
    const unsigned int m_mode;

    std::shared_ptr<const CReflectedRecordLayout> select(const CObject& object) const {
        auto plan_ptr = m_registry.select(object, m_mode);
        if (!plan_ptr->directOnly()) {
            if (plan_ptr != m_registry.lookup(m_mode))
                throw CLegacyException("selected document profile cannot replace a Text body");
            return {};
        }
        auto layout_ptr = plan_ptr->inlineLayout();
        if (!layout_ptr->textFramed() || &layout_ptr->targetClass() != &object.GetClassInfo())
            throw CLegacyException("selected class body must be an exact framed native Text layout");
        return layout_ptr;
    }
    static CContext bodyOptions(const CContext& c) {
        auto child = c;
        lo6rs::serialization::detail::context_execution(child).m_pTextClassBodies.reset();
        lo6rs::serialization::detail::context_execution(child).m_bStructuralTextDocumentBody = true;
        if (child.hasTraversalServices() || child.hasIdentityBindings()) {
            if (!lo6rs::serialization::detail::context_execution(child).m_observeStructuralEmbedded)
                throw CLegacyException("selected body requires a qualified embedded traversal observer");
            lo6rs::serialization::detail::context_execution(child).m_writeObjectEdge = {};
            lo6rs::serialization::detail::context_execution(child).m_readObjectEdge = {};
            lo6rs::serialization::detail::context_execution(child).m_readObjectValue = {};
            child.bindings().m_discoverObject = {};
            child.bindings().m_resolveObject = {};
            lo6rs::serialization::detail::context_execution(child).m_readGraphReference = {};
            lo6rs::serialization::detail::context_execution(child).m_writeOpaqueGraphReference = {};
            child.bindings().m_objectIds.clear();
            child.bindings().m_objects.clear();
            child.bindings().m_constObjects.clear();
        }
        return child;
    }

public:
    CRegisteredTextClassBodies(const CSerializationRegistry& registry, unsigned int mode)
        : m_registry(registry), m_mode(mode) {}
    bool write(std::ostream& out, const CObject& object, const CContext& c) const override {
        if (const auto layout_ptr = select(object)) {
            layout_ptr->writeTextPrefix(out, object, bodyOptions(c));
            return true;
        }
        return false;
    }
    bool read(std::istream& in, CObject& object, const CContext& c,
              const std::function<void()>& check_end,
              const std::function<void()>& finalize) const override {
        if (const auto layout_ptr = select(object)) {
            layout_ptr->readTextPrefix(in, object, bodyOptions(c), check_end, finalize);
            return true;
        }
        return false;
    }
};
/// Registry-owned immutable policy for definite native embedded values. The
/// prefix belongs to the enclosing inline representation, not the record plan.
class CRegisteredBinaryInlineBodies final : public CBinaryInlineBodyDispatch {
    const CSerializationRegistry m_registry;
    const unsigned int m_mode;
    const CFormat* const m_pGrammar;
    const bool m_bSchemaDescriptions;

    std::shared_ptr<const CReflectedRecordLayout> select(const CObject& object) const {
        auto plan_ptr = m_registry.select(object, m_mode);
        if (!plan_ptr->directOnly()) {
            if (plan_ptr != m_registry.lookup(m_mode))
                throw CLegacyException("selected document profile cannot replace an embedded binary body");
            return {};
        }
        auto layout_ptr = plan_ptr->inlineLayout();
        if (layout_ptr->textFramed() || &layout_ptr->targetClass() != &object.GetClassInfo())
            throw CLegacyException("selected embedded body requires an exact non-Text record layout");
        return layout_ptr;
    }
    static std::optional<CBinaryTypeLayout>
    describeLayout(const std::shared_ptr<const CReflectedRecordLayout>& layout_ptr) {
        if (!layout_ptr)
            return {};
        auto description = layout_ptr->binaryDescription();
        if (!description)
            throw CLegacyException("selected embedded record lacks a stable physical Binary description");
        return description;
    }
    void verifySelection(const CObject& object,
                         const std::shared_ptr<const CReflectedRecordLayout>& layout_ptr,
                         const CContext& c) const {
        if (!m_bSchemaDescriptions)
            return;
        if (!lo6rs::serialization::detail::context_execution(c).m_pBinaryDocument)
            throw CLegacyException("dictionary embedded selection requires a document session");
        if (describeLayout(layout_ptr) !=
            lo6rs::serialization::detail::context_execution(c)
                .m_pBinaryDocument->inlineClassDescription(object.GetClassInfo(), c))
            throw CLegacyException("embedded selection differs from the class schema prototype");
    }
    static CContext bodyOptions(const CContext& c) {
        auto child = c;
        lo6rs::serialization::detail::context_execution(child).m_pBinaryInlineBodies.reset();
        // The selected record cannot carry reference identities. Keep only
        // the traversal observer, including for nested structural records.
        if (child.hasTraversalServices() || child.hasIdentityBindings()) {
            if (!lo6rs::serialization::detail::context_execution(child).m_observeStructuralEmbedded)
                throw CLegacyException("selected body requires a qualified embedded traversal observer");
            lo6rs::serialization::detail::context_execution(child).m_writeObjectEdge = {};
            lo6rs::serialization::detail::context_execution(child).m_readObjectEdge = {};
            lo6rs::serialization::detail::context_execution(child).m_readObjectValue = {};
            child.bindings().m_discoverObject = {};
            child.bindings().m_resolveObject = {};
            lo6rs::serialization::detail::context_execution(child).m_readGraphReference = {};
            lo6rs::serialization::detail::context_execution(child).m_writeOpaqueGraphReference = {};
            child.bindings().m_objectIds.clear();
            child.bindings().m_objects.clear();
            child.bindings().m_constObjects.clear();
        }
        // The selected record owns its explicit field codecs. The surrounding
        // operation retains its configured services for ordinary fields.
        lo6rs::serialization::detail::context_execution(child).m_pBinaryDocument = nullptr;
        lo6rs::serialization::detail::context_execution(child).m_pStreamValues = nullptr;
        lo6rs::serialization::detail::context_execution(child).m_pStreamCollections = nullptr;
        lo6rs::serialization::detail::context_execution(child).m_pStreamGraphEnvelope = nullptr;
        lo6rs::serialization::detail::context_execution(child).m_pStreamTextSyntax = nullptr;
        child.limits().m_maxGraphBytes =
            std::min(c.limits().m_maxGraphBytes, c.limits().m_maxBlobBytes);
        return child;
    }

public:
    CRegisteredBinaryInlineBodies(const CSerializationRegistry& registry, unsigned int mode,
                                  const CFormat& grammar, bool schema_descriptions_bool)
        : m_registry(registry), m_mode(mode), m_pGrammar(&grammar),
          m_bSchemaDescriptions(schema_descriptions_bool) {}
    const CFormat& grammar() const noexcept override {
        return *m_pGrammar;
    }
    bool usesSchemaDescriptions() const noexcept override {
        return m_bSchemaDescriptions;
    }
    std::optional<CBinaryTypeLayout> describeClass(const CClassInfo& cls) const override {
        if (!m_bSchemaDescriptions)
            throw CLegacyException("embedded class schema unavailable in this context");
        if (const auto override_ptr = m_registry.lookupClassOverride(m_mode, cls)) {
            if (override_ptr == m_registry.lookup(m_mode))
                return {};
            if (!override_ptr->directOnly())
                throw CLegacyException("selected document profile cannot replace an embedded binary body");
            return describeLayout(override_ptr->inlineLayout());
        }
        if (!cls.constructible())
            throw CLegacyException(
                "dictionary embedded selection requires a class prototype or exact override");
        return describeLayout(select(*cls.create()));
    }
    bool write(std::ostream& out, const CObject& object, const CContext& c) const override {
        const auto layout_ptr = select(object);
        verifySelection(object, layout_ptr, c);
        if (!layout_ptr)
            return false;
        if (lo6rs::serialization::detail::context_execution(c).m_observeStructuralEmbedded)
            lo6rs::serialization::detail::context_execution(c).m_observeStructuralEmbedded(object,
                                                                                           c);
        const auto bytes = layout_ptr->encodeObject(object, bodyOptions(c));
        if (m_pGrammar == &format<CBinary>())
            CBinary::sequenceBeginWrite(out, bytes.size());
        else
            CWire::sequenceBeginWrite(out, bytes.size());
        detail::literal(out, bytes);
        return true;
    }
    bool read(std::istream& in, CObject& object, const CContext& c) const override {
        const auto layout_ptr = select(object);
        verifySelection(object, layout_ptr, c);
        if (!layout_ptr)
            return false;
        if (lo6rs::serialization::detail::context_execution(c).m_observeStructuralEmbedded)
            lo6rs::serialization::detail::context_execution(c).m_observeStructuralEmbedded(object,
                                                                                           c);
        const auto size = m_pGrammar == &format<CBinary>() ? CBinary::sequenceBeginRead(in)
                                                           : CWire::sequenceBeginRead(in);
        layout_ptr->readObject(in, size, object, bodyOptions(c));
        return true;
    }
};
} // namespace detail
inline CContext CSerializationRegistry::binaryInlineContext(unsigned int mode,
                                                            const CContext& options) const {
    const auto plan_ptr = lookup(mode);
    const auto* grammar_ptr = plan_ptr->binaryInlineGrammar();
    if (!grammar_ptr ||
        lo6rs::serialization::detail::context_execution(options).m_pBinaryInlineBodies ||
        options.hasRepresentationServices() || options.hasTraversalServices() ||
        options.hasIdentityBindings() ||
        lo6rs::serialization::detail::context_execution(options).m_observeStructuralEmbedded)
        throw CLegacyException("binary inline selection requires a fresh eligible Binary or byte-oriented "
                     "Wire context");
    auto c = options;
    lo6rs::serialization::detail::context_execution(c).m_pBinaryInlineBodies =
        std::make_shared<const detail::CRegisteredBinaryInlineBodies>(
            *this, mode, *grammar_ptr, plan_ptr->dictionaryInlineBodies());
    detail::require_binary_inline_options(c);
    return c;
}
inline CContext CSerializationRegistry::textDocumentContext(unsigned int mode,
                                                            const CContext& options) const {
    if (!lookup(mode)->nativeTextClassBodies() ||
        lo6rs::serialization::detail::context_execution(options).m_pTextClassBodies ||
        lo6rs::serialization::detail::context_execution(options).m_pBinaryInlineBodies ||
        options.hasTraversalServices() ||
        lo6rs::serialization::detail::context_execution(options).m_observeStructuralEmbedded)
        throw CLegacyException("Text class selection requires a fresh native Text document context");
    auto c = options;
    lo6rs::serialization::detail::context_execution(c).m_pTextClassBodies =
        std::make_shared<const detail::CRegisteredTextClassBodies>(*this, mode);
    detail::require_text_body_options(c);
    return c;
}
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
