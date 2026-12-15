/** @file
 * @brief Class schema encoding, encounter IDs and native layout reconciliation.
 */
#pragma once
#include <lo6rs/binary/scalar_description.hpp>
#include <lo6rs/binary/configuration.hpp>
#include <lo6rs/binary/class_metadata_codec.hpp>
#include <lo6rs/binary/recovery.hpp>
#include <lo6rs/binary/io.hpp>
#include <lo6rs/binary/schema_fingerprints.hpp>
#include <lo6rs/binary/digest_io.hpp>
#include <lo6rs/serialization/field_selection.hpp>
#include <lo6rs/serialization/recovery_candidates.hpp>
#include <lo6rs/detail/bounded_stream.hpp>
#include <lo6rs/stream/dictionary.hpp>
#include <sstream>
#include <limits>

namespace lo6rs::serialization::binary_detail {
/// Document-local class dictionary. Stored schemas are evidence, not native factories.
class CClassDictionary {
    const CBinaryConfiguration& m_configuration;
    const CStreamIndexCodec& m_index;
    const CStreamFieldCodec& m_framing;
    const CStreamValueSession& m_values;
    memory::Vector<CBinaryClassLayout> m_classes;
    memory::Vector<CBinaryPropertyLayout> m_dynamicTypes;
    std::optional<CDigestEvidence> m_classDictionaryEvidence, m_dynamicVocabularyEvidence;
    memory::Map<std::string, CDigestEvidence> m_classDescriptionEvidence;
    memory::Map<std::string, CDigestEvidence> m_externalEvidence;
    CStreamDictionary<std::string> m_classIds;
    memory::UnorderedMap<CClassReference, std::size_t, CClassReferenceHash> m_registered;
    memory::UnorderedMap<CClassReference, memory::Vector<std::string>, CClassReferenceHash> m_plans;
    using RecoveryPlan = memory::Map<std::string, CBinaryRecoveredField>;
    memory::UnorderedMap<CClassReference, RecoveryPlan, CClassReferenceHash> m_recoveryPlans;
    std::stringbuf m_classBuffer;
    std::size_t m_classRemaining;
    detail::CLimitedOutput m_classLimit;
    std::ostream m_classOut;
    void putIndex(std::ostream& s, std::size_t n) const {
        m_index.write(s, n);
    }
    std::size_t getIndex(std::istream& s) const {
        return m_index.read(s);
    }

    void writeString(std::ostream& out, std::string_view value, const CContext& c,
                     StreamStringRole role) {
        m_values.writeString(out, value, c, role);
    }
    std::string readString(std::istream& in, const CContext& c, StreamStringRole role) {
        return m_values.readString(in, c, role);
    }
    CClassMetadataCodec classMetadata() const noexcept {
        return {m_index, m_values, m_configuration.m_pClassIndexComponent.get(),
                m_configuration.m_pClassStringComponent.get()};
    }
    memory::Vector<CBinaryPropertyLayout> ownFields(const CClassInfo& cls, const CContext& c) {
        auto selected = detail::fields(cls, c);
        auto inherited = cls.parent() ? detail::fields(*cls.parent(), c).size() : 0;
        if (selected.size() > c.limits().m_maxCollection)
            throw CLegacyException("binary property count exceeded");
        memory::Vector<CBinaryPropertyLayout> result;
        for (std::size_t i = inherited; i < selected.size(); ++i) {
            auto& field = selected[i];
            auto& type = field.type();
            result.push_back({std::string(field.m_name),
                              describe(type, m_configuration, c, c.limits().m_maxDepth)});
        }
        return result;
    }
    // Build the exact selected native/translated property layout without
    // emitting a dictionary or invoking object property getters.
    std::string nativeDescription(const CClassInfo& cls, const CContext& c) {
        memory::Vector<const CClassInfo*> ancestry;
        for (auto* current_ptr = &cls; current_ptr; current_ptr = current_ptr->parent()) {
            if (ancestry.size() >= c.limits().m_maxDepth)
                throw CLegacyException("external class inheritance depth exceeded");
            ancestry.push_back(current_ptr);
        }
        memory::Vector<CBinaryClassLayout> layouts;
        for (auto i = ancestry.rbegin(); i != ancestry.rend(); ++i) {
            const auto parent =
                layouts.empty() ? std::nullopt : std::optional<std::size_t>(layouts.size() - 1);
            layouts.push_back({class_name(**i, c), parent, ownFields(**i, c)});
        }
        return canonical_class_description(layouts, layouts.size() - 1,
                                           {c.limits().m_maxGraphBytes, c.limits().m_maxDepth});
    }
    void registerExternalClass(const CClassInfo& cls, const CContext& c) {
        const auto& algorithm = *m_configuration.m_pClassDescriptionDigest;
        auto name = class_name(cls, c);
        auto candidate = nativeDescription(cls, c);
        if (auto prior = m_externalEvidence.find(name); prior != m_externalEvidence.end()) {
            if (verify_digest(algorithm, prior->second, candidate) != DigestVerification::MATCH)
                throw CLegacyException("inconsistent external class layout: " + name);
            return;
        }
        if (m_externalEvidence.size() >= c.limits().m_maxCollection)
            throw CLegacyException("external class evidence count exceeded");
        m_externalEvidence.emplace(std::move(name), make_digest_evidence(algorithm, candidate));
    }
    void verifyExternalClass(const CClassInfo& cls, const CContext& c) {
        const auto name = class_name(cls, c);
        auto evidence = m_externalEvidence.find(name);
        if (evidence == m_externalEvidence.end())
            throw CLegacyException("missing external class digest: " + name);
        if (verify_digest(*m_configuration.m_pClassDescriptionDigest, evidence->second,
                          nativeDescription(cls, c)) != DigestVerification::MATCH)
            throw CLegacyException("external binary class digest mismatch: " + name);
    }
    static void validateExternalType(const CBinaryTypeLayout& t, const CContext& c,
                                     std::size_t depth) {
        if (!depth || t.m_tag.empty() || t.m_tag.size() > c.limits().m_maxString ||
            t.m_settings.size() > c.limits().m_maxCollection ||
            t.m_children.size() > c.limits().m_maxCollection)
            throw CLegacyException("invalid external class type description");
        for (const auto& setting : t.m_settings)
            if (setting.size() > c.limits().m_maxString)
                throw CLegacyException("external class type setting limit exceeded");
        for (const auto& child : t.m_children)
            validateExternalType(child, c, depth - 1);
    }
    void installExternalClasses(const CContext& c, bool dynamic_enabled_bool) {
        auto entries = m_configuration.m_externalClasses(c);
        if (!entries || entries->size() > c.limits().m_maxCollection)
            throw CLegacyException("external class dictionary unavailable or excessive");
        // Validate identity, parent order, inherited field uniqueness and canonical byte budget.
        (void)canonical_class_dictionary(*entries,
                                         {c.limits().m_maxGraphBytes, c.limits().m_maxDepth});
        m_classes = std::move(*entries);
        for (std::size_t i = 0; i < m_classes.size(); ++i) {
            const auto& cls = m_classes[i];
            if (cls.m_name.size() > c.limits().m_maxString ||
                cls.m_properties.size() > c.limits().m_maxCollection)
                throw CLegacyException("external class dictionary entry limit exceeded");
            (void)m_classIds.append(cls.m_name, c.limits().m_maxCollection);
            for (const auto& property : cls.m_properties) {
                if (property.m_name.size() > c.limits().m_maxString ||
                    (dynamic_enabled_bool && property.m_name == DYNAMIC_SECTION_NAME))
                    throw CLegacyException("invalid external class property name");
                validateExternalType(property.m_type, c, c.limits().m_maxDepth);
            }
            memory::Vector<const CBinaryPropertyLayout*> flattened;
            flatten(i, flattened, c, c.limits().m_maxDepth);
        }
    }
    void emitClass(const CBinaryClassLayout& entry, const CContext& c) {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(classMetadata().writeClassImpl(m_classOut, entry, c, ctx));
    }
    std::size_t registerClass(const CClassInfo& cls, const CContext& c, std::size_t depth,
                              const CRecoveryProvenance* recovery_ptr) {
        if (!depth)
            throw CLegacyException("binary class inheritance depth exceeded");
        if (auto i = m_registered.find(CClassReference(&cls)); i != m_registered.end())
            return i->second;
        std::optional<std::size_t> parent;
        if (cls.parent())
            parent = registerClass(*cls.parent(), c, depth - 1, recovery_ptr);
        auto name = class_name(cls, c);
        if (auto existing = m_classIds.find(name);
            existing && recovery_ptr && *existing < recovery_ptr->m_classes.size()) {
            if (m_classes[*existing].m_parent != parent)
                throw CLegacyException("retained binary class parent mismatch");
            (void)readOrder(cls, c, recovery_ptr, StreamDirection::WRITE);
            m_registered.emplace(CClassReference(&cls), *existing);
            return *existing;
        }
        if (m_configuration.m_externalClasses) {
            const auto id = m_classIds.find(name);
            if (!id || m_classes[*id].m_parent != parent ||
                m_classes[*id].m_properties != ownFields(cls, c))
                throw CLegacyException("external indexed class layout mismatch: " + name);
            m_registered.emplace(CClassReference(&cls), *id);
            return *id;
        }
        if (name.empty() || m_classIds.find(name) || m_classes.size() >= c.limits().m_maxCollection)
            throw CLegacyException("invalid or duplicate binary class name");
        auto id = m_classes.size();
        m_classes.push_back({name, parent, ownFields(cls, c)});
        (void)m_classIds.append(name, c.limits().m_maxCollection);
        m_registered.emplace(CClassReference(&cls), id);
        emitClass(m_classes.back(), c);
        return id;
    }
    CResult<const CClassInfo*> knownClassImpl(std::string_view name, const CContext& c,
                                            CCallStackDebugContext& ctx) const {
        auto cls = detail::graph_class_impl(name, format<CBinary>(), c, ctx);
        if (cls.encounteredError())
            return cls;
        if (!cls.value())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNKNOWN_GRAPH_CLASS, "unknown binary class: " + std::string(name)));
        return cls;
    }
    CResult<std::uint32_t> versionImpl(std::string_view name, const CContext& c,
                                       CCallStackDebugContext& ctx) const {
        if (m_configuration.m_classVersion) {
            auto cls = knownClassImpl(name, c, ctx);
            if (cls.encounteredError())
                return CResult<std::uint32_t>::propagateFailure(cls);
            return m_configuration.m_classVersion(*cls.value());
        }
        auto i = m_configuration.m_classVersions.find(std::string(name));
        if (i == m_configuration.m_classVersions.end())
            LO6RS_FAIL(ctx, CError("missing external binary class version: " + std::string(name)));
        return i->second;
    }
    std::uint32_t version(std::string_view name, const CContext& c) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(versionImpl(name, c, ctx));
    }
    const CClassInfo& knownClass(std::string_view name, const CContext& c) const {
        CCallStackDebugContext ctx;
        return *detail::legacy_result_value(knownClassImpl(name, c, ctx));
    }
    void flattenImpl(std::size_t id, memory::Vector<const CBinaryPropertyLayout*>& fields,
                     memory::UnorderedSet<std::string_view>& names, const CContext& c,
                     std::size_t depth) const {
        if (!depth)
            throw CLegacyException("binary class inheritance depth exceeded");
        auto& cls = m_classes.at(id);
        if (cls.m_parent)
            flattenImpl(*cls.m_parent, fields, names, c, depth - 1);
        for (auto& p : cls.m_properties) {
            if (fields.size() >= c.limits().m_maxCollection)
                throw CLegacyException("binary class field count exceeded");
            if (!names.insert(p.m_name).second)
                throw CLegacyException("duplicate inherited binary property name");
            fields.push_back(&p);
        }
    }
    void flatten(std::size_t id, memory::Vector<const CBinaryPropertyLayout*>& fields,
                 const CContext& c, std::size_t depth) const {
        memory::UnorderedSet<std::string_view> names;
        flattenImpl(id, fields, names, c, depth);
    }

public:
    CClassDictionary(const CBinaryConfiguration& f, const CStreamIndexCodec& index,
                     const CStreamFieldCodec& framing, const CStreamValueSession& values,
                     const CContext& limits)
        : m_configuration(f), m_index(index), m_framing(framing), m_values(values),
          m_classRemaining(limits.limits().m_maxGraphBytes),
          m_classLimit(&m_classBuffer, m_classRemaining), m_classOut(&m_classLimit) {}
    /// Select and validate a writer's fixed class mapping before object traversal.
    void prepareExternalWrite(const CContext& c) {
        if (m_configuration.m_externalClasses)
            installExternalClasses(c, dynamic_property_schema() != nullptr);
    }
    void writeClass(std::ostream& out, std::string_view name, const CContext& c,
                    const CRecoveryProvenance* recovery_ptr) {
        if (m_configuration.m_schemas == BinarySchemaSource::EMBEDDED) {
            putIndex(out, name.empty() ? 0
                                       : registerClass(knownClass(name, c), c,
                                                       c.limits().m_maxDepth, recovery_ptr) +
                                             1);
        } else {
            writeString(out, name, c, StreamStringRole::CLASS_NAME);
            if (!name.empty() &&
                m_configuration.m_schemas == BinarySchemaSource::VERSIONED_EXTERNAL)
                putIndex(out, version(name, c));
        }
    }
    CResult<std::string> readClassImpl(std::istream& in, const CContext& c,
                                       CCallStackDebugContext& ctx) {
        using Result = CResult<std::string>;
        CCallStackDebugContext::CFrame frame(ctx, {"read Binary class reference"});
        if (m_configuration.m_schemas == BinarySchemaSource::EMBEDDED) {
            auto id = m_index.readImpl(in, ctx);
            if (id.encounteredError())
                return Result::propagateFailure(id);
            if (!id.value())
                return std::string{};
            if (id.value() > m_classes.size())
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_GRAPH_ENVELOPE, "invalid binary class index"));
            return m_classes[id.value() - 1].m_name;
        }
        auto name = m_values.readStringImpl(in, c, ctx, StreamStringRole::CLASS_NAME);
        if (name.encounteredError())
            return name;
        if (!name.value().empty() && m_configuration.m_schemas == BinarySchemaSource::VERSIONED_EXTERNAL) {
            auto stored = m_index.readImpl(in, ctx);
            if (stored.encounteredError())
                return Result::propagateFailure(stored);
            if (stored.value() > std::numeric_limits<std::uint32_t>::max())
                LO6RS_FAIL(ctx, CError(ErrorCode::BINARY_VERSION_OUT_OF_RANGE,
                             "external binary class version out of range: " + name.value()));
            const auto expected = versionImpl(name.value(), c, ctx);
            if (expected.encounteredError())
                return Result::propagateFailure(expected);
            const auto authorized = detail::authorize_binary_version_impl(
                {name.value(), static_cast<std::uint32_t>(stored.value()), expected.value()},
                c.policy().m_authorizeBinaryVersionMismatch, ctx);
            if (authorized.encounteredError())
                return Result::propagateFailure(authorized);
        }
        return name;
    }
    void registerObject(const CClassInfo& cls, const CContext& c,
                        const CRecoveryProvenance* recovery_ptr) {
        if (m_configuration.m_schemas == BinarySchemaSource::EMBEDDED)
            (void)registerClass(cls, c, c.limits().m_maxDepth, recovery_ptr);
        else if (m_configuration.m_pClassDescriptionDigest)
            registerExternalClass(cls, c);
    }
    const CBinaryRecoveredField* recoveredField(const CClassInfo& cls,
                                                std::string_view name) const {
        if (auto plan = m_recoveryPlans.find(CClassReference(&cls)); plan != m_recoveryPlans.end()) {
            auto i = plan->second.find(std::string(name));
            if (i != plan->second.end())
                return &i->second;
        }
        return nullptr;
    }
    /// Cache a profile-specific native field plan only after full reconciliation.
    const memory::Vector<std::string>* readOrder(const CClassInfo& cls, const CContext& c,
                                                 const CRecoveryProvenance* recovery_ptr,
                                                 StreamDirection direction) {
        const bool writing_recovery_bool = recovery_ptr && direction == StreamDirection::WRITE;
        if (m_configuration.m_schemas != BinarySchemaSource::EMBEDDED) {
            if (direction == StreamDirection::READ && m_configuration.m_pClassDescriptionDigest)
                verifyExternalClass(cls, c);
            return nullptr;
        }
        if (auto i = m_plans.find(CClassReference(&cls)); i != m_plans.end())
            return &i->second;
        auto name = class_name(cls, c);
        auto found = m_classIds.find(name);
        if (!found)
            throw CLegacyException("missing binary class definition: " + name);
        auto id = *found;
        // Compare inheritance before accepting an otherwise matching flat layout.
        auto parent = m_classes[id].m_parent;
        auto current_ptr = cls.parent();
        while (parent && current_ptr) {
            if (m_classes[*parent].m_name != class_name(*current_ptr, c))
                throw CLegacyException("binary class parent mismatch");
            parent = m_classes[*parent].m_parent;
            current_ptr = current_ptr->parent();
        }
        if (parent || current_ptr)
            throw CLegacyException("binary class inheritance mismatch");
        memory::Vector<const CBinaryPropertyLayout*> stored;
        flatten(id, stored, c, c.limits().m_maxDepth);
        auto native = detail::fields(cls, c);
        memory::Vector<std::string> order;
        memory::Vector<std::string_view> known_order;
        memory::Vector<CBinaryPropertyLayout> expected;
        if (native.size() > c.limits().m_maxCollection)
            throw CLegacyException("binary native property count exceeded");
        expected.reserve(native.size());
        for (const auto& field : native)
            expected.push_back({std::string(field.m_name),
                                describe(field.type(), m_configuration, c, c.limits().m_maxDepth)});
        // Selected shims are definitions, not reconciliation candidates. Check
        // the complete named physical schema before considering any recovery.
        if (detail::has_selected_profile(cls, c) &&
            (stored.size() != expected.size() ||
             !std::equal(
                 stored.begin(), stored.end(), expected.begin(),
                 [](const auto* stored_ptr, const auto& field) { return *stored_ptr == field; })))
            throw CLegacyException("selected binary class profile mismatch: " + name);
        bool type_mismatch_bool = false;
        RecoveryPlan recovery_plan;
        const bool typed_recovery_bool = recovery_ptr && !detail::has_selected_profile(cls, c) &&
                                         (writing_recovery_bool || c.acceptsDiscoveredFields());
        for (auto ptr : stored) {
            auto i = std::find_if(native.begin(), native.end(),
                                  [&](auto& field) { return field.m_name == ptr->m_name; });
            if (i == native.end()) {
                if (m_configuration.m_evolution != BinarySchemaEvolution::COMPATIBLE ||
                    m_framing.skipping() != StreamFieldSkipping::SUPPORTED ||
                    (c.unknownFields() != UnknownFieldPolicy::IGNORE && !writing_recovery_bool &&
                     !(recovery_ptr && c.unknownFields() == UnknownFieldPolicy::PRESERVE)))
                    throw CLegacyException("unrecognized binary property: " + ptr->m_name);
                if (recovery_ptr && recovery_ptr->m_kind == RecoveryDocumentKind::DIRECT_OBJECT &&
                    !direct_opaque_shape(ptr->m_type, c.limits().m_maxDepth))
                    throw CLegacyException("opaque direct-object field may depend on external identities: " +
                                 ptr->m_name);
                if (typed_recovery_bool)
                    if (auto type_ptr = scalar_descriptor(ptr->m_type))
                        recovery_plan.emplace(ptr->m_name,
                                              CBinaryRecoveredField{{std::move(type_ptr)}, true});
            } else {
                known_order.push_back(i->m_name);
                const auto& native_layout =
                    expected[static_cast<std::size_t>(i - native.begin())].m_type;
                const bool different_bool = ptr->m_type != native_layout;
                type_mismatch_bool = type_mismatch_bool || different_bool;
                CBinaryRecoveredField recovery{{}, different_bool};
                if (typed_recovery_bool && i->m_pProperty && !i->m_pAdapter &&
                    !i->m_pProperty->hasFieldType()) {
                    // A compound value is not inferred from the schema alone.
                    // Only consumer-approved descriptors with this exact
                    // physical layout may be tried against its bounded payload.
                    auto alternatives = c.propertyOverrideTypes(cls, *i->m_pProperty);
                    if (alternatives.size() > c.limits().m_maxCollection)
                        throw CLegacyException("property override candidate limit exceeded");
                    for (const auto& type_ptr : alternatives) {
                        if (!detail::value_candidate(*type_ptr, c.limits().m_maxDepth))
                            throw CLegacyException(
                                "property override candidate depth or value contract exceeded");
                        if (direct_opaque_shape(ptr->m_type, c.limits().m_maxDepth) &&
                            describe(*type_ptr, m_configuration, c, c.limits().m_maxDepth) ==
                                ptr->m_type)
                            recovery.m_types.push_back(type_ptr);
                    }
                    if (scalar_descriptor(native_layout))
                        if (auto source_ptr = scalar_descriptor(ptr->m_type))
                            if (std::none_of(recovery.m_types.begin(), recovery.m_types.end(),
                                             [&](const auto& prior_ptr) {
                                                 return prior_ptr->equals(*source_ptr);
                                             }))
                                recovery.m_types.push_back(std::move(source_ptr));
                }
                if (different_bool && recovery.m_types.empty())
                    throw CLegacyException("incompatible binary property type: " + ptr->m_name);
                if (!recovery.m_types.empty())
                    recovery_plan.emplace(ptr->m_name, std::move(recovery));
            }
            order.push_back(ptr->m_name);
        }
        const bool known_order_mismatch_bool =
            native.size() != known_order.size() ||
            !std::equal(
                native.begin(), native.end(), known_order.begin(),
                [](const auto& field, auto field_name) { return field.m_name == field_name; });
        const bool mismatch_bool =
            known_order_mismatch_bool || type_mismatch_bool || stored.size() != known_order.size();
        if (mismatch_bool && m_configuration.m_evolution == BinarySchemaEvolution::EXACT)
            throw CLegacyException("exact binary property layout mismatch");
        // Unknown fields and alternate types have already been checked against
        // the active recovery policy. Do not request approval a second time.
        // The permission ceiling is not the current mode; only the application
        // may request a transition. A one-shot approval does not change it.
        if (known_order_mismatch_bool && direction == StreamDirection::READ &&
            !c.allowsBinaryKnownFieldMismatch()) {
            if (!c.policy().m_authorizeBinarySchemaMismatch)
                throw CLegacyException("binary class schema mismatch requires application authorization: " +
                             name);
            memory::Vector<CBinaryPropertyLayout> actual;
            actual.reserve(stored.size());
            for (const auto* property_ptr : stored)
                actual.push_back(*property_ptr);
            if (!c.policy().m_authorizeBinarySchemaMismatch({name, actual, expected}))
                throw CLegacyException("application rejected binary class schema mismatch: " + name);
        }
        m_recoveryPlans.emplace(CClassReference(&cls), std::move(recovery_plan));
        auto [i, inserted] = m_plans.emplace(CClassReference(&cls), std::move(order));
        (void)inserted;
        return &i->second;
    }
    std::string encodeClasses(const CContext& c) {
        const auto metadata = classMetadata();
        std::stringbuf buffer;
        auto remaining = c.limits().m_maxGraphBytes;
        detail::CLimitedOutput bounded(&buffer, remaining);
        std::ostream out(&bounded);
        if (m_configuration.m_schemas != BinarySchemaSource::EMBEDDED) {
            metadata.index().write(out, m_externalEvidence.size());
            for (const auto& [name, evidence] : m_externalEvidence) {
                metadata.writeString(out, name, c, StreamStringRole::CLASS_NAME);
                write_digest_record(out, evidence, c);
            }
            if (!out)
                throw CLegacyException("binary external class evidence byte limit exceeded");
            return std::move(buffer).str();
        }
        if (!m_configuration.m_externalClasses) {
            metadata.index().write(out, m_classes.size());
            detail::literal(out, std::move(m_classBuffer).str());
        }
        auto schema_ptr = dynamic_property_schema();
        auto types = schema_ptr ? schema_ptr->types() : std::span<const CDynamicPropertyType>{};
        if (types.size() > c.limits().m_maxCollection)
            throw CLegacyException("binary dynamic type count exceeded");
        metadata.index().write(out, types.size());
        memory::Vector<CBinaryPropertyLayout> vocabulary;
        for (auto& t : types) {
            metadata.writeString(out, t.m_tag, c, StreamStringRole::SCHEMA);
            auto type = describe(*t.m_pType, m_configuration, c, c.limits().m_maxDepth);
            metadata.writeType(out, type, c, c.limits().m_maxDepth);
            if (m_configuration.m_pDynamicVocabularyDigest)
                vocabulary.push_back({std::string(t.m_tag), std::move(type)});
        }
        if (const auto& digest_ptr = m_configuration.m_pClassDictionaryDigest)
            write_digest_evidence(out, *digest_ptr,
                                  canonical_class_dictionary(m_classes, {c.limits().m_maxGraphBytes,
                                                                         c.limits().m_maxDepth}),
                                  c);
        if (const auto& digest_ptr = m_configuration.m_pClassDescriptionDigest)
            for (std::size_t i = 0; i < m_classes.size(); ++i)
                write_digest_evidence(
                    out, *digest_ptr,
                    canonical_class_description(
                        m_classes, i, {c.limits().m_maxGraphBytes, c.limits().m_maxDepth}),
                    c);
        if (const auto& digest_ptr = m_configuration.m_pDynamicVocabularyDigest)
            write_digest_evidence(
                out, *digest_ptr,
                canonical_dynamic_vocabulary(vocabulary,
                                             {c.limits().m_maxGraphBytes, c.limits().m_maxDepth}),
                c);
        if (!out)
            throw CLegacyException("binary class dictionary byte limit exceeded");
        return std::move(buffer).str();
    }
    void decodeClasses(std::string_view bytes, const CContext& c, bool dynamic_enabled_bool) {
        const auto metadata = classMetadata();
        std::istringstream in{std::string(bytes)};
        const auto n =
            m_configuration.m_externalClasses ? 0 : read_dictionary_count(in, metadata.index(), c);
        if (m_configuration.m_schemas != BinarySchemaSource::EMBEDDED) {
            for (std::size_t i = 0; i < n; ++i) {
                auto name = metadata.readString(in, c, StreamStringRole::CLASS_NAME);
                if (name.empty() || m_externalEvidence.contains(name))
                    throw CLegacyException("empty or duplicate external class evidence identity");
                m_externalEvidence.emplace(
                    std::move(name),
                    read_digest_record(in, *m_configuration.m_pClassDescriptionDigest, c));
            }
            require_end(in);
            return;
        }
        if (m_configuration.m_externalClasses)
            installExternalClasses(c, dynamic_enabled_bool);
        CCallStackDebugContext ctx;
        for (std::size_t i = 0; i < n; ++i) {
            auto cls = detail::legacy_result_value(metadata.readClassImpl(in, i, c,
                dynamic_enabled_bool ? std::string_view(DYNAMIC_SECTION_NAME) : std::string_view{}, ctx));
            (void)m_classIds.append(cls.m_name, c.limits().m_maxCollection);
            m_classes.push_back(std::move(cls));
            memory::Vector<const CBinaryPropertyLayout*> flattened;
            flatten(i, flattened, c, c.limits().m_maxDepth);
        }
        auto types = read_dictionary_count(in, metadata.index(), c);
        memory::UnorderedSet<std::string> tags;
        for (std::size_t i = 0; i < types; ++i) {
            auto tag = metadata.readString(in, c, StreamStringRole::SCHEMA);
            if (tag.empty() || !tags.insert(tag).second)
                throw CLegacyException("invalid binary dynamic type tag");
            m_dynamicTypes.push_back(
                {std::move(tag), metadata.readType(in, c, c.limits().m_maxDepth)});
        }
        if (!dynamic_enabled_bool && !m_dynamicTypes.empty())
            throw CLegacyException("unexpected binary dynamic vocabulary");
        if (const auto& digest_ptr = m_configuration.m_pClassDictionaryDigest)
            m_classDictionaryEvidence = read_verified_digest(
                in, *digest_ptr,
                canonical_class_dictionary(m_classes,
                                           {c.limits().m_maxGraphBytes, c.limits().m_maxDepth}),
                c);
        if (const auto& digest_ptr = m_configuration.m_pClassDescriptionDigest)
            for (std::size_t i = 0; i < m_classes.size(); ++i)
                m_classDescriptionEvidence.emplace(
                    m_classes[i].m_name,
                    read_verified_digest(
                        in, *digest_ptr,
                        canonical_class_description(
                            m_classes, i, {c.limits().m_maxGraphBytes, c.limits().m_maxDepth}),
                        c));
        if (const auto& digest_ptr = m_configuration.m_pDynamicVocabularyDigest)
            m_dynamicVocabularyEvidence = read_verified_digest(
                in, *digest_ptr,
                canonical_dynamic_vocabulary(m_dynamicTypes,
                                             {c.limits().m_maxGraphBytes, c.limits().m_maxDepth}),
                c);
        require_end(in);
    }
    const auto& dynamicVocabularyEvidence() const noexcept {
        return m_dynamicVocabularyEvidence;
    }
    const auto& classDictionaryEvidence() const noexcept {
        return m_classDictionaryEvidence;
    }
    const auto& classDescriptionEvidence() const noexcept {
        return m_classDescriptionEvidence;
    }
    const auto& externalEvidence() const noexcept {
        return m_externalEvidence;
    }
    void validateDynamicTypes(const CContext& c) const {
        auto schema_ptr = dynamic_property_schema();
        for (auto& t : m_dynamicTypes) {
            auto native_ptr = schema_ptr ? schema_ptr->find(t.m_name) : nullptr;
            if (!native_ptr || t.m_type != describe(*native_ptr->m_pType, m_configuration, c,
                                                    c.limits().m_maxDepth))
                throw CLegacyException("incompatible binary dynamic property type: " + t.m_name);
        }
        if (m_configuration.m_evolution == BinarySchemaEvolution::EXACT && schema_ptr &&
            schema_ptr->types().size() != m_dynamicTypes.size())
            throw CLegacyException("exact binary dynamic type vocabulary mismatch");
    }
    const auto& classes() const noexcept {
        return m_classes;
    }
    const auto& dynamicTypes() const noexcept {
        return m_dynamicTypes;
    }
    bool retained(const std::string& name, const CRecoveryProvenance& recovery) const {
        auto id = m_classIds.find(name);
        return id && *id < recovery.m_classes.size();
    }
    /// Replay original class IDs in order before discovering any new classes.
    void seed(const CRecoveryProvenance& recovery, const CContext& c) {
        if (recovery.m_classes.size() > c.limits().m_maxCollection)
            throw CLegacyException("retained binary class count exceeded");
        for (const auto& cls : recovery.m_classes) {
            (void)m_classIds.append(cls.m_name, c.limits().m_maxCollection);
            m_classes.push_back(cls);
            if (cls.m_properties.size() > c.limits().m_maxCollection)
                throw CLegacyException("retained binary field count exceeded");
            memory::Vector<const CBinaryPropertyLayout*> fields;
            flatten(m_classes.size() - 1, fields, c, c.limits().m_maxDepth);
            emitClass(m_classes.back(), c);
        }
    }
};
} // namespace lo6rs::serialization::binary_detail
