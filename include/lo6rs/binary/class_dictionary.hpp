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
    using Status = CResult<std::monostate>;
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
    using FieldLayouts = memory::Vector<CBinaryPropertyLayout>;
    CResult<FieldLayouts> describeFieldsImpl(const memory::Vector<detail::CBoundField>& selected,
                                             std::size_t inherited, const CContext& c,
                                             CCallStackDebugContext& ctx) const {
        using Result = CResult<FieldLayouts>;
        if (selected.size() > c.limits().m_maxCollection || inherited > selected.size())
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                                   "binary property count exceeded"));
        FieldLayouts result;
        for (std::size_t i = inherited; i < selected.size(); ++i) {
            const auto& field = selected[i];
            CCallStackDebugContext::CFrame frame(
                ctx, {"describe Binary property", {}, std::string(field.m_name)});
            auto type = describeImpl(field.type(), m_configuration, c, c.limits().m_maxDepth, ctx);
            if (type.encounteredError())
                return Result::propagateFailure(type);
            result.push_back(
                {std::string(field.m_name), ::lo6rs::detail::take_fresh_success(std::move(type))});
        }
        return result;
    }
    CResult<FieldLayouts> ownFieldsImpl(const CClassInfo& cls, const CContext& c,
                                        CCallStackDebugContext& ctx) const {
        auto selected = detail::fieldsImpl(cls, c, ctx);
        if (selected.encounteredError())
            return CResult<FieldLayouts>::propagateFailure(selected);
        std::size_t inherited = 0;
        if (cls.parent()) {
            const auto parent = detail::fieldsImpl(*cls.parent(), c, ctx);
            if (parent.encounteredError())
                return CResult<FieldLayouts>::propagateFailure(parent);
            inherited = parent.value().size();
        }
        return describeFieldsImpl(selected.value(), inherited, c, ctx);
    }
    // Build the exact selected native/translated property layout without
    // emitting a dictionary or invoking object property getters.
    CResult<std::string> nativeDescriptionImpl(const CClassInfo& cls, const CContext& c,
                                               CCallStackDebugContext& ctx) const {
        using Result = CResult<std::string>;
        memory::Vector<const CClassInfo*> ancestry;
        for (auto* current_ptr = &cls; current_ptr; current_ptr = current_ptr->parent()) {
            if (ancestry.size() >= c.limits().m_maxDepth)
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                                       "external class inheritance depth exceeded"));
            ancestry.push_back(current_ptr);
        }
        memory::Vector<CBinaryClassLayout> layouts;
        for (auto i = ancestry.rbegin(); i != ancestry.rend(); ++i) {
            const auto parent =
                layouts.empty() ? std::nullopt : std::optional<std::size_t>(layouts.size() - 1);
            const auto name = detail::graph_class_name_impl(**i, c, ctx);
            if (name.encounteredError())
                return Result::propagateFailure(name);
            auto fields = ownFieldsImpl(**i, c, ctx);
            if (fields.encounteredError())
                return Result::propagateFailure(fields);
            layouts.push_back({std::string(name.value()->m_programmatic), parent,
                               ::lo6rs::detail::take_fresh_success(std::move(fields))});
        }
        return canonical_class_description_impl(
            layouts, layouts.size() - 1, {c.limits().m_maxGraphBytes, c.limits().m_maxDepth}, ctx);
    }
    Status registerExternalClassImpl(const CClassInfo& cls, const CContext& c,
                                     CCallStackDebugContext& ctx) {
        const auto& algorithm = *m_configuration.m_pClassDescriptionDigest;
        const auto selected = detail::graph_class_name_impl(cls, c, ctx);
        if (selected.encounteredError())
            return Status::propagateFailure(selected);
        std::string name(selected.value()->m_programmatic);
        auto candidate = nativeDescriptionImpl(cls, c, ctx);
        if (candidate.encounteredError())
            return Status::propagateFailure(candidate);
        if (auto prior = m_externalEvidence.find(name); prior != m_externalEvidence.end()) {
            if (verify_digest(algorithm, prior->second, candidate.value()) !=
                DigestVerification::MATCH)
                LO6RS_FAIL(ctx, CError("inconsistent external class layout: " + name));
            return std::monostate{};
        }
        if (m_externalEvidence.size() >= c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("external class evidence count exceeded"));
        auto evidence = stream_detail::make_digest_evidence_impl(algorithm, candidate.value(), ctx);
        if (evidence.encounteredError())
            return Status::propagateFailure(evidence);
        m_externalEvidence.emplace(std::move(name),
                                   ::lo6rs::detail::take_fresh_success(std::move(evidence)));
        return std::monostate{};
    }
    Status verifyExternalClassImpl(const CClassInfo& cls, const CContext& c,
                                   CCallStackDebugContext& ctx) const {
        const auto selected = detail::graph_class_name_impl(cls, c, ctx);
        if (selected.encounteredError())
            return Status::propagateFailure(selected);
        const std::string name(selected.value()->m_programmatic);
        auto evidence = m_externalEvidence.find(name);
        if (evidence == m_externalEvidence.end())
            LO6RS_FAIL(ctx, CError("missing external class digest: " + name));
        auto candidate = nativeDescriptionImpl(cls, c, ctx);
        if (candidate.encounteredError())
            return Status::propagateFailure(candidate);
        if (verify_digest(*m_configuration.m_pClassDescriptionDigest, evidence->second,
                          candidate.value()) != DigestVerification::MATCH)
            LO6RS_FAIL(ctx, CError("external binary class digest mismatch: " + name));
        return std::monostate{};
    }
    static Status validateExternalTypeImpl(const CBinaryTypeLayout& t, const CContext& c,
                                           std::size_t depth, CCallStackDebugContext& ctx) {
        if (!depth || t.m_tag.empty() || t.m_tag.size() > c.limits().m_maxString ||
            t.m_settings.size() > c.limits().m_maxCollection ||
            t.m_children.size() > c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("invalid external class type description"));
        for (const auto& setting : t.m_settings)
            if (setting.size() > c.limits().m_maxString)
                LO6RS_FAIL(ctx, CError("external class type setting limit exceeded"));
        for (const auto& child : t.m_children)
            if (const auto status = validateExternalTypeImpl(child, c, depth - 1, ctx);
                status.encounteredError())
                return status;
        return std::monostate{};
    }
    Status installExternalClassesImpl(const CContext& c, bool dynamic_enabled_bool,
                                      CCallStackDebugContext& ctx) {
        // The provider is still an application callback with its existing contract.
        auto entries = m_configuration.m_externalClasses(c);
        if (!entries || entries->size() > c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("external class dictionary unavailable or excessive"));
        const auto canonical = canonical_class_dictionary_impl(
            *entries, {c.limits().m_maxGraphBytes, c.limits().m_maxDepth}, ctx);
        if (canonical.encounteredError())
            return Status::propagateFailure(canonical);
        m_classes = std::move(*entries);
        for (std::size_t i = 0; i < m_classes.size(); ++i) {
            const auto& cls = m_classes[i];
            if (cls.m_name.size() > c.limits().m_maxString ||
                cls.m_properties.size() > c.limits().m_maxCollection)
                LO6RS_FAIL(ctx, CError("external class dictionary entry limit exceeded"));
            const auto appended =
                m_classIds.appendImpl(cls.m_name, c.limits().m_maxCollection, ctx);
            if (appended.encounteredError())
                return Status::propagateFailure(appended);
            for (const auto& property : cls.m_properties) {
                if (property.m_name.size() > c.limits().m_maxString ||
                    (dynamic_enabled_bool && property.m_name == DYNAMIC_SECTION_NAME))
                    LO6RS_FAIL(ctx, CError("invalid external class property name"));
                const auto valid =
                    validateExternalTypeImpl(property.m_type, c, c.limits().m_maxDepth, ctx);
                if (valid.encounteredError())
                    return valid;
            }
            memory::Vector<const CBinaryPropertyLayout*> flattened;
            const auto valid = flattenImpl(i, flattened, c, c.limits().m_maxDepth, ctx);
            if (valid.encounteredError())
                return valid;
        }
        return std::monostate{};
    }
    void installExternalClasses(const CContext& c, bool dynamic_enabled_bool) {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(installExternalClassesImpl(c, dynamic_enabled_bool, ctx));
    }
    // Registration and emitted dictionary bytes belong to one private document
    // session. As with seedImpl, discard the session after any output failure.
    CResult<std::size_t> registerClassImpl(const CClassInfo& cls, const CContext& c,
                                           std::size_t depth,
                                           const CRecoveryProvenance* recovery_ptr,
                                           CCallStackDebugContext& ctx) {
        using Result = CResult<std::size_t>;
        if (!depth)
            LO6RS_FAIL(ctx, CError("binary class inheritance depth exceeded"));
        if (auto i = m_registered.find(CClassReference(&cls)); i != m_registered.end())
            return i->second;
        std::optional<std::size_t> parent;
        if (cls.parent()) {
            auto prior = registerClassImpl(*cls.parent(), c, depth - 1, recovery_ptr, ctx);
            if (prior.encounteredError())
                return prior;
            parent = prior.value();
        }
        const auto selected = detail::graph_class_name_impl(cls, c, ctx);
        if (selected.encounteredError())
            return Result::propagateFailure(selected);
        const std::string name(selected.value()->m_programmatic);
        if (auto existing = m_classIds.find(name);
            existing && recovery_ptr && *existing < recovery_ptr->m_classes.size()) {
            if (m_classes[*existing].m_parent != parent)
                LO6RS_FAIL(ctx, CError("retained binary class parent mismatch"));
            auto plan = readOrderImpl(cls, c, recovery_ptr, StreamDirection::WRITE, ctx);
            if (plan.encounteredError())
                return Result::propagateFailure(plan);
            m_registered.emplace(CClassReference(&cls), *existing);
            return *existing;
        }
        if (m_configuration.m_externalClasses) {
            const auto id = m_classIds.find(name);
            if (!id || m_classes[*id].m_parent != parent)
                LO6RS_FAIL(ctx, CError("external indexed class layout mismatch: " + name));
            auto fields = ownFieldsImpl(cls, c, ctx);
            if (fields.encounteredError())
                return Result::propagateFailure(fields);
            if (m_classes[*id].m_properties != fields.value())
                LO6RS_FAIL(ctx, CError("external indexed class layout mismatch: " + name));
            m_registered.emplace(CClassReference(&cls), *id);
            return *id;
        }
        if (name.empty() || m_classIds.find(name) || m_classes.size() >= c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("invalid or duplicate binary class name"));
        auto fields = ownFieldsImpl(cls, c, ctx);
        if (fields.encounteredError())
            return Result::propagateFailure(fields);
        const auto id = m_classes.size();
        const auto appended = m_classIds.appendImpl(name, c.limits().m_maxCollection, ctx);
        if (appended.encounteredError())
            return Result::propagateFailure(appended);
        m_classes.push_back({name, parent, ::lo6rs::detail::take_fresh_success(std::move(fields))});
        auto written = classMetadata().writeClassImpl(m_classOut, m_classes.back(), c, ctx);
        if (written.encounteredError())
            return Result::propagateFailure(written);
        m_registered.emplace(CClassReference(&cls), id);
        return id;
    }
    CResult<const CClassInfo*> knownClassImpl(std::string_view name, const CContext& c,
                                              CCallStackDebugContext& ctx) const {
        auto cls = detail::graph_class_impl(name, format<CBinary>(), c, ctx);
        if (cls.encounteredError())
            return cls;
        if (!cls.value())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNKNOWN_GRAPH_CLASS,
                                   "unknown binary class: " + std::string(name)));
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
    Status flattenImpl(std::size_t id, memory::Vector<const CBinaryPropertyLayout*>& fields,
                       memory::UnorderedSet<std::string_view>& names, const CContext& c,
                       std::size_t depth, CCallStackDebugContext& ctx) const {
        if (!depth)
            LO6RS_FAIL(ctx, CError("binary class inheritance depth exceeded"));
        if (id >= m_classes.size())
            LO6RS_FAIL(ctx, CError("binary class index out of range"));
        const auto& cls = m_classes[id];
        CCallStackDebugContext::CFrame frame(
            ctx, {"validate Binary class ancestry", {}, {}, cls.m_name});
        if (cls.m_parent) {
            if (*cls.m_parent >= id)
                LO6RS_FAIL(ctx, CError("invalid binary class parent"));
            const auto status = flattenImpl(*cls.m_parent, fields, names, c, depth - 1, ctx);
            if (status.encounteredError())
                return status;
        }
        for (auto& p : cls.m_properties) {
            if (fields.size() >= c.limits().m_maxCollection)
                LO6RS_FAIL(ctx, CError("binary class field count exceeded"));
            if (!names.insert(p.m_name).second)
                LO6RS_FAIL(ctx, CError("duplicate inherited binary property name"));
            fields.push_back(&p);
        }
        return std::monostate{};
    }
    Status flattenImpl(std::size_t id, memory::Vector<const CBinaryPropertyLayout*>& fields,
                       const CContext& c, std::size_t depth, CCallStackDebugContext& ctx) const {
        memory::UnorderedSet<std::string_view> names;
        return flattenImpl(id, fields, names, c, depth, ctx);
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
    /// Emit a class reference whose embedded dictionary registration (if any)
    /// has already succeeded. Validate a version before emitting its class name.
    Status writeClassReferenceImpl(std::ostream& out, std::string_view name, const CContext& c,
                                   CCallStackDebugContext& ctx) {
        CCallStackDebugContext::CFrame frame(
            ctx, {"write Binary class reference", {}, {}, std::string(name)});
        if (m_configuration.m_schemas == BinarySchemaSource::EMBEDDED) {
            if (name.empty())
                return m_index.writeImpl(out, 0, ctx);
            auto id = m_classIds.find(std::string(name));
            if (!id || *id >= m_classes.size())
                LO6RS_FAIL(ctx, CError("missing binary class definition: " + std::string(name)));
            return m_index.writeImpl(out, *id + 1, ctx);
        }
        std::optional<std::uint32_t> version;
        if (!name.empty() && m_configuration.m_schemas == BinarySchemaSource::VERSIONED_EXTERNAL) {
            auto expected = versionImpl(name, c, ctx);
            if (expected.encounteredError())
                return Status::propagateFailure(expected);
            version = expected.value();
        }
        auto status = m_values.writeStringImpl(out, name, c, ctx, StreamStringRole::CLASS_NAME);
        if (status.encounteredError())
            return status;
        if (version)
            return m_index.writeImpl(out, *version, ctx);
        return std::monostate{};
    }
    Status writeClassImpl(std::ostream& out, std::string_view name, const CContext& c,
                          const CRecoveryProvenance* recovery_ptr, CCallStackDebugContext& ctx) {
        if (m_configuration.m_schemas == BinarySchemaSource::EMBEDDED && !name.empty()) {
            const auto cls = knownClassImpl(name, c, ctx);
            if (cls.encounteredError())
                return Status::propagateFailure(cls);
            const auto registered =
                registerClassImpl(*cls.value(), c, c.limits().m_maxDepth, recovery_ptr, ctx);
            if (registered.encounteredError())
                return Status::propagateFailure(registered);
        }
        return writeClassReferenceImpl(out, name, c, ctx);
    }
    void writeClass(std::ostream& out, std::string_view name, const CContext& c,
                    const CRecoveryProvenance* recovery_ptr) {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(writeClassImpl(out, name, c, recovery_ptr, ctx));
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
                LO6RS_FAIL(ctx,
                           CError(ErrorCode::INVALID_GRAPH_ENVELOPE, "invalid binary class index"));
            return m_classes[id.value() - 1].m_name;
        }
        auto name = m_values.readStringImpl(in, c, ctx, StreamStringRole::CLASS_NAME);
        if (name.encounteredError())
            return name;
        if (!name.value().empty() &&
            m_configuration.m_schemas == BinarySchemaSource::VERSIONED_EXTERNAL) {
            auto stored = m_index.readImpl(in, ctx);
            if (stored.encounteredError())
                return Result::propagateFailure(stored);
            if (stored.value() > std::numeric_limits<std::uint32_t>::max())
                LO6RS_FAIL(ctx,
                           CError(ErrorCode::BINARY_VERSION_OUT_OF_RANGE,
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
    Status registerObjectImpl(const CClassInfo& cls, const CContext& c,
                              const CRecoveryProvenance* recovery_ptr,
                              CCallStackDebugContext& ctx) {
        if (m_configuration.m_schemas == BinarySchemaSource::EMBEDDED) {
            auto registered = registerClassImpl(cls, c, c.limits().m_maxDepth, recovery_ptr, ctx);
            if (registered.encounteredError())
                return Status::propagateFailure(registered);
        } else if (m_configuration.m_pClassDescriptionDigest)
            return registerExternalClassImpl(cls, c, ctx);
        return std::monostate{};
    }
    void registerObject(const CClassInfo& cls, const CContext& c,
                        const CRecoveryProvenance* recovery_ptr) {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(registerObjectImpl(cls, c, recovery_ptr, ctx));
    }
    const CBinaryRecoveredField* recoveredField(const CClassInfo& cls,
                                                std::string_view name) const {
        if (auto plan = m_recoveryPlans.find(CClassReference(&cls));
            plan != m_recoveryPlans.end()) {
            auto i = plan->second.find(std::string(name));
            if (i != plan->second.end())
                return &i->second;
        }
        return nullptr;
    }
    /// Resolve the complete selected ancestry before caching a native field plan.
    CResult<std::size_t> classIndexImpl(const CClassInfo& cls, const CContext& c,
                                        CCallStackDebugContext& ctx) const {
        using Result = CResult<std::size_t>;
        const auto selected = detail::graph_class_name_impl(cls, c, ctx);
        if (selected.encounteredError())
            return Result::propagateFailure(selected);
        const std::string name(selected.value()->m_programmatic);
        const auto found = m_classIds.find(name);
        if (!found || *found >= m_classes.size())
            LO6RS_FAIL(ctx, CError("missing binary class definition: " + name));
        auto id = *found;
        auto current_ptr = cls.parent();
        while (m_classes[id].m_parent && current_ptr) {
            const auto parent = *m_classes[id].m_parent;
            if (parent >= id)
                LO6RS_FAIL(ctx, CError("invalid binary class parent"));
            const auto expected = detail::graph_class_name_impl(*current_ptr, c, ctx);
            if (expected.encounteredError())
                return Result::propagateFailure(expected);
            if (m_classes[parent].m_name != std::string_view(expected.value()->m_programmatic))
                LO6RS_FAIL(ctx, CError("binary class parent mismatch"));
            id = parent;
            current_ptr = current_ptr->parent();
        }
        if (m_classes[id].m_parent || current_ptr)
            LO6RS_FAIL(ctx, CError("binary class inheritance mismatch"));
        return *found;
    }
    /// Cache a profile-specific native field plan only after full reconciliation.
    CResult<const memory::Vector<std::string>*>
    readOrderImpl(const CClassInfo& cls, const CContext& c, const CRecoveryProvenance* recovery_ptr,
                  StreamDirection direction, CCallStackDebugContext& ctx) {
        using Result = CResult<const memory::Vector<std::string>*>;
        const bool writing_recovery_bool = recovery_ptr && direction == StreamDirection::WRITE;
        if (m_configuration.m_schemas != BinarySchemaSource::EMBEDDED) {
            if (direction == StreamDirection::READ && m_configuration.m_pClassDescriptionDigest) {
                auto verified = verifyExternalClassImpl(cls, c, ctx);
                if (verified.encounteredError())
                    return Result::propagateFailure(verified);
            }
            return static_cast<const memory::Vector<std::string>*>(nullptr);
        }
        if (auto i = m_plans.find(CClassReference(&cls)); i != m_plans.end())
            return &i->second;
        const auto id = classIndexImpl(cls, c, ctx);
        if (id.encounteredError())
            return Result::propagateFailure(id);
        const auto& name = m_classes[id.value()].m_name;
        CCallStackDebugContext::CFrame frame(ctx, {"reconcile Binary schema", {}, {}, name});
        memory::Vector<const CBinaryPropertyLayout*> stored;
        auto flattened = flattenImpl(id.value(), stored, c, c.limits().m_maxDepth, ctx);
        if (flattened.encounteredError())
            return Result::propagateFailure(flattened);
        const auto selected = detail::fieldsImpl(cls, c, ctx);
        if (selected.encounteredError())
            return Result::propagateFailure(selected);
        const auto& native = selected.value();
        memory::Vector<std::string> order;
        memory::Vector<std::string_view> known_order;
        auto described = describeFieldsImpl(native, 0, c, ctx);
        if (described.encounteredError())
            return Result::propagateFailure(described);
        const auto& expected = described.value();
        bool has_profile = false;
        for (auto cls_ptr = &cls; cls_ptr; cls_ptr = cls_ptr->parent()) {
            const auto profile = c.selectedProfileImpl(*cls_ptr, ctx);
            if (profile.encounteredError())
                return Result::propagateFailure(profile);
            if (profile.value()) {
                has_profile = true;
                break;
            }
        }
        // Selected shims are definitions, not reconciliation candidates. Check
        // the complete named physical schema before considering any recovery.
        if (has_profile && (stored.size() != expected.size() ||
                            !std::equal(stored.begin(), stored.end(), expected.begin(),
                                        [](const auto* stored_ptr, const auto& field) {
                                            return *stored_ptr == field;
                                        })))
            LO6RS_FAIL(ctx, CError("selected binary class profile mismatch: " + name));
        bool type_mismatch_bool = false;
        RecoveryPlan recovery_plan;
        const bool typed_recovery_bool =
            recovery_ptr && !has_profile && (writing_recovery_bool || c.acceptsDiscoveredFields());
        for (auto ptr : stored) {
            auto i = std::find_if(native.begin(), native.end(),
                                  [&](auto& field) { return field.m_name == ptr->m_name; });
            if (i == native.end()) {
                if (m_configuration.m_evolution != BinarySchemaEvolution::COMPATIBLE ||
                    m_framing.skipping() != StreamFieldSkipping::SUPPORTED ||
                    (c.unknownFields() != UnknownFieldPolicy::IGNORE && !writing_recovery_bool &&
                     !(recovery_ptr && c.unknownFields() == UnknownFieldPolicy::PRESERVE)))
                    LO6RS_FAIL(ctx, CError("unrecognized binary property: " + ptr->m_name));
                if (recovery_ptr && recovery_ptr->m_kind == RecoveryDocumentKind::DIRECT_OBJECT &&
                    !direct_opaque_shape(ptr->m_type, c.limits().m_maxDepth))
                    LO6RS_FAIL(
                        ctx,
                        CError("opaque direct-object field may depend on external identities: " +
                               ptr->m_name));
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
                        LO6RS_FAIL(ctx, CError("property override candidate limit exceeded"));
                    for (const auto& type_ptr : alternatives) {
                        if (!detail::value_candidate(*type_ptr, c.limits().m_maxDepth))
                            LO6RS_FAIL(ctx, CError("property override candidate depth or value "
                                                   "contract exceeded"));
                        if (direct_opaque_shape(ptr->m_type, c.limits().m_maxDepth)) {
                            auto alternative = describeImpl(*type_ptr, m_configuration, c,
                                                            c.limits().m_maxDepth, ctx);
                            if (alternative.encounteredError())
                                return Result::propagateFailure(alternative);
                            if (alternative.value() == ptr->m_type)
                                recovery.m_types.push_back(type_ptr);
                        }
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
                    LO6RS_FAIL(ctx, CError("incompatible binary property type: " + ptr->m_name));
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
            LO6RS_FAIL(ctx, CError("exact binary property layout mismatch"));
        // Unknown fields and alternate types have already been checked against
        // the active recovery policy. Do not request approval a second time.
        // The permission ceiling is not the current mode; only the application
        // may request a transition. A one-shot approval does not change it.
        if (known_order_mismatch_bool && direction == StreamDirection::READ &&
            !c.allowsBinaryKnownFieldMismatch()) {
            if (!c.policy().m_authorizeBinarySchemaMismatch)
                LO6RS_FAIL(
                    ctx,
                    CError("binary class schema mismatch requires application authorization: " +
                           name));
            memory::Vector<CBinaryPropertyLayout> actual;
            actual.reserve(stored.size());
            for (const auto* property_ptr : stored)
                actual.push_back(*property_ptr);
            if (!c.policy().m_authorizeBinarySchemaMismatch({name, actual, expected}))
                LO6RS_FAIL(ctx,
                           CError("application rejected binary class schema mismatch: " + name));
        }
        m_recoveryPlans.emplace(CClassReference(&cls), std::move(recovery_plan));
        auto [i, inserted] = m_plans.emplace(CClassReference(&cls), std::move(order));
        (void)inserted;
        return &i->second;
    }
    const memory::Vector<std::string>* readOrder(const CClassInfo& cls, const CContext& c,
                                                 const CRecoveryProvenance* recovery_ptr,
                                                 StreamDirection direction) {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(readOrderImpl(cls, c, recovery_ptr, direction, ctx));
    }
    CResult<std::string> encodeClassesImpl(const CContext& c, CCallStackDebugContext& ctx) {
        using Result = CResult<std::string>;
        CCallStackDebugContext::CFrame frame(ctx, {"encode Binary class dictionary"});
        const auto metadata = classMetadata();
        std::stringbuf buffer;
        auto remaining = c.limits().m_maxGraphBytes;
        detail::CLimitedOutput bounded(&buffer, remaining);
        std::ostream out(&bounded);
        if (m_configuration.m_schemas != BinarySchemaSource::EMBEDDED) {
            if (const auto status = metadata.index().writeImpl(out, m_externalEvidence.size(), ctx);
                status.encounteredError())
                return Result::propagateFailure(status);
            for (const auto& [name, evidence] : m_externalEvidence) {
                if (const auto status =
                        metadata.writeStringImpl(out, name, c, StreamStringRole::CLASS_NAME, ctx);
                    status.encounteredError())
                    return Result::propagateFailure(status);
                if (const auto status = write_digest_record_impl(out, evidence, c, ctx);
                    status.encounteredError())
                    return Result::propagateFailure(status);
            }
            if (!out)
                LO6RS_FAIL(ctx, CError("binary external class evidence byte limit exceeded"));
            return std::move(buffer).str();
        }
        if (!m_configuration.m_externalClasses) {
            if (const auto status = metadata.index().writeImpl(out, m_classes.size(), ctx);
                status.encounteredError())
                return Result::propagateFailure(status);
            if (const auto status =
                    detail::write_bytes_impl(out, std::move(m_classBuffer).str(), ctx);
                status.encounteredError())
                return Result::propagateFailure(status);
        }
        auto schema_ptr = dynamic_property_schema();
        auto types = schema_ptr ? schema_ptr->types() : std::span<const CDynamicPropertyType>{};
        if (types.size() > c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("binary dynamic type count exceeded"));
        if (const auto status = metadata.index().writeImpl(out, types.size(), ctx);
            status.encounteredError())
            return Result::propagateFailure(status);
        memory::Vector<CBinaryPropertyLayout> vocabulary;
        for (auto& t : types) {
            if (const auto status =
                    metadata.writeStringImpl(out, t.m_tag, c, StreamStringRole::SCHEMA, ctx);
                status.encounteredError())
                return Result::propagateFailure(status);
            auto described =
                describeImpl(*t.m_pType, m_configuration, c, c.limits().m_maxDepth, ctx);
            if (described.encounteredError())
                return Result::propagateFailure(described);
            auto type = ::lo6rs::detail::take_fresh_success(std::move(described));
            if (const auto status =
                    metadata.writeTypeImpl(out, type, c, c.limits().m_maxDepth, ctx);
                status.encounteredError())
                return Result::propagateFailure(status);
            if (m_configuration.m_pDynamicVocabularyDigest)
                vocabulary.push_back({std::string(t.m_tag), std::move(type)});
        }
        const CSchemaFingerprintLimits limits{c.limits().m_maxGraphBytes, c.limits().m_maxDepth};
        const auto write_evidence = [&](const CStreamDigest& digest,
                                        const Result& candidate) -> Status {
            if (candidate.encounteredError())
                return Status::propagateFailure(candidate);
            return write_digest_evidence_impl(out, digest, candidate.value(), c, ctx);
        };
        if (const auto& digest_ptr = m_configuration.m_pClassDictionaryDigest) {
            const auto status = write_evidence(
                *digest_ptr, canonical_class_dictionary_impl(m_classes, limits, ctx));
            if (status.encounteredError())
                return Result::propagateFailure(status);
        }
        if (const auto& digest_ptr = m_configuration.m_pClassDescriptionDigest)
            for (std::size_t i = 0; i < m_classes.size(); ++i) {
                const auto status = write_evidence(
                    *digest_ptr, canonical_class_description_impl(m_classes, i, limits, ctx));
                if (status.encounteredError())
                    return Result::propagateFailure(status);
            }
        if (const auto& digest_ptr = m_configuration.m_pDynamicVocabularyDigest) {
            const auto status = write_evidence(
                *digest_ptr, canonical_dynamic_vocabulary_impl(vocabulary, limits, ctx));
            if (status.encounteredError())
                return Result::propagateFailure(status);
        }
        if (!out)
            LO6RS_FAIL(ctx, CError("binary class dictionary byte limit exceeded"));
        return std::move(buffer).str();
    }
    std::string encodeClasses(const CContext& c) {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(encodeClassesImpl(c, ctx));
    }
    // A failed decode invalidates the private document session, as before.
    // No native object or application class is published by this operation.
    Status decodeClassesImpl(std::string_view bytes, const CContext& c, bool dynamic_enabled_bool,
                             CCallStackDebugContext& ctx) {
        CCallStackDebugContext::CFrame frame(ctx, {"decode Binary class dictionary"});
        if (bytes.size() > c.limits().m_maxGraphBytes)
            LO6RS_FAIL(ctx, CError("binary class dictionary byte limit exceeded"));
        const auto metadata = classMetadata();
        std::istringstream in{std::string(bytes)};
        const auto n = m_configuration.m_externalClasses
                           ? CResult<std::size_t>(std::size_t{0})
                           : read_dictionary_count_impl(in, metadata.index(), c, ctx);
        if (n.encounteredError())
            return Status::propagateFailure(n);
        if (m_configuration.m_schemas != BinarySchemaSource::EMBEDDED) {
            if (n.value() && !m_configuration.m_pClassDescriptionDigest)
                LO6RS_FAIL(ctx, CError("missing external class digest algorithm"));
            for (std::size_t i = 0; i < n.value(); ++i) {
                auto name = metadata.readStringImpl(in, c, StreamStringRole::CLASS_NAME, ctx);
                if (name.encounteredError())
                    return Status::propagateFailure(name);
                if (name.value().empty() || m_externalEvidence.contains(name.value()))
                    LO6RS_FAIL(ctx, CError("empty or duplicate external class evidence identity"));
                auto evidence =
                    read_digest_record_impl(in, *m_configuration.m_pClassDescriptionDigest, c, ctx);
                if (evidence.encounteredError())
                    return Status::propagateFailure(evidence);
                m_externalEvidence.emplace(
                    ::lo6rs::detail::take_fresh_success(std::move(name)),
                    ::lo6rs::detail::take_fresh_success(std::move(evidence)));
            }
            return require_end_impl(in, ctx);
        }
        if (m_configuration.m_externalClasses) {
            const auto status = installExternalClassesImpl(c, dynamic_enabled_bool, ctx);
            if (status.encounteredError())
                return status;
        }
        for (std::size_t i = 0; i < n.value(); ++i) {
            auto cls = metadata.readClassImpl(
                in, i, c,
                dynamic_enabled_bool ? std::string_view(DYNAMIC_SECTION_NAME) : std::string_view{},
                ctx);
            if (cls.encounteredError())
                return Status::propagateFailure(cls);
            const auto appended =
                m_classIds.appendImpl(cls.value().m_name, c.limits().m_maxCollection, ctx);
            if (appended.encounteredError())
                return Status::propagateFailure(appended);
            m_classes.push_back(::lo6rs::detail::take_fresh_success(std::move(cls)));
            memory::Vector<const CBinaryPropertyLayout*> flattened;
            const auto valid = flattenImpl(i, flattened, c, c.limits().m_maxDepth, ctx);
            if (valid.encounteredError())
                return valid;
        }
        const auto types = read_dictionary_count_impl(in, metadata.index(), c, ctx);
        if (types.encounteredError())
            return Status::propagateFailure(types);
        memory::UnorderedSet<std::string> tags;
        for (std::size_t i = 0; i < types.value(); ++i) {
            auto tag = metadata.readStringImpl(in, c, StreamStringRole::SCHEMA, ctx);
            if (tag.encounteredError())
                return Status::propagateFailure(tag);
            if (tag.value().empty() || !tags.insert(tag.value()).second)
                LO6RS_FAIL(ctx, CError("invalid binary dynamic type tag"));
            auto type = metadata.readTypeImpl(in, c, c.limits().m_maxDepth, ctx);
            if (type.encounteredError())
                return Status::propagateFailure(type);
            m_dynamicTypes.push_back({::lo6rs::detail::take_fresh_success(std::move(tag)),
                                      ::lo6rs::detail::take_fresh_success(std::move(type))});
        }
        if (!dynamic_enabled_bool && !m_dynamicTypes.empty())
            LO6RS_FAIL(ctx, CError("unexpected binary dynamic vocabulary"));
        const CSchemaFingerprintLimits limits{c.limits().m_maxGraphBytes, c.limits().m_maxDepth};
        const auto read_evidence =
            [&](const CStreamDigest& digest,
                const CResult<std::string>& candidate) -> CResult<CDigestEvidence> {
            if (candidate.encounteredError())
                return CResult<CDigestEvidence>::propagateFailure(candidate);
            return read_verified_digest_impl(in, digest, candidate.value(), c, ctx);
        };
        if (const auto& digest_ptr = m_configuration.m_pClassDictionaryDigest) {
            auto evidence =
                read_evidence(*digest_ptr, canonical_class_dictionary_impl(m_classes, limits, ctx));
            if (evidence.encounteredError())
                return Status::propagateFailure(evidence);
            m_classDictionaryEvidence = ::lo6rs::detail::take_fresh_success(std::move(evidence));
        }
        if (const auto& digest_ptr = m_configuration.m_pClassDescriptionDigest)
            for (std::size_t i = 0; i < m_classes.size(); ++i) {
                auto evidence = read_evidence(
                    *digest_ptr, canonical_class_description_impl(m_classes, i, limits, ctx));
                if (evidence.encounteredError())
                    return Status::propagateFailure(evidence);
                m_classDescriptionEvidence.emplace(
                    m_classes[i].m_name, ::lo6rs::detail::take_fresh_success(std::move(evidence)));
            }
        if (const auto& digest_ptr = m_configuration.m_pDynamicVocabularyDigest) {
            auto evidence = read_evidence(
                *digest_ptr, canonical_dynamic_vocabulary_impl(m_dynamicTypes, limits, ctx));
            if (evidence.encounteredError())
                return Status::propagateFailure(evidence);
            m_dynamicVocabularyEvidence = ::lo6rs::detail::take_fresh_success(std::move(evidence));
        }
        return require_end_impl(in, ctx);
    }
    void decodeClasses(std::string_view bytes, const CContext& c, bool dynamic_enabled_bool) {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(decodeClassesImpl(bytes, c, dynamic_enabled_bool, ctx));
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
    Status validateDynamicTypesImpl(const CContext& c, CCallStackDebugContext& ctx) const {
        auto schema_ptr = dynamic_property_schema();
        for (const auto& t : m_dynamicTypes) {
            auto native_ptr = schema_ptr ? schema_ptr->find(t.m_name) : nullptr;
            if (!native_ptr)
                LO6RS_FAIL(ctx, CError("incompatible binary dynamic property type: " + t.m_name));
            auto description =
                describeImpl(*native_ptr->m_pType, m_configuration, c, c.limits().m_maxDepth, ctx);
            if (description.encounteredError())
                return Status::propagateFailure(description);
            if (t.m_type != description.value())
                LO6RS_FAIL(ctx, CError("incompatible binary dynamic property type: " + t.m_name));
        }
        if (m_configuration.m_evolution == BinarySchemaEvolution::EXACT && schema_ptr &&
            schema_ptr->types().size() != m_dynamicTypes.size())
            LO6RS_FAIL(ctx, CError("exact binary dynamic type vocabulary mismatch"));
        return std::monostate{};
    }
    void validateDynamicTypes(const CContext& c) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(validateDynamicTypesImpl(c, ctx));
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
    /// Replay original IDs into a fresh document session. As with decodeClassesImpl,
    /// discard the session on failure because the output codec may have emitted a prefix.
    Status seedImpl(const CRecoveryProvenance& recovery, const CContext& c,
                    CCallStackDebugContext& ctx) {
        if (recovery.m_classes.size() > c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("retained binary class count exceeded"));
        for (const auto& cls : recovery.m_classes)
            if (cls.m_properties.size() > c.limits().m_maxCollection)
                LO6RS_FAIL(ctx, CError("retained binary field count exceeded"));
        for (const auto& cls : recovery.m_classes) {
            const auto id = m_classIds.appendImpl(cls.m_name, c.limits().m_maxCollection, ctx);
            if (id.encounteredError())
                return Status::propagateFailure(id);
            m_classes.push_back(cls);
            memory::Vector<const CBinaryPropertyLayout*> fields;
            const auto valid =
                flattenImpl(m_classes.size() - 1, fields, c, c.limits().m_maxDepth, ctx);
            if (valid.encounteredError())
                return valid;
            const auto written = classMetadata().writeClassImpl(m_classOut, cls, c, ctx);
            if (written.encounteredError())
                return written;
        }
        return std::monostate{};
    }
    void seed(const CRecoveryProvenance& recovery, const CContext& c) {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(seedImpl(recovery, c, ctx));
    }
};
} // namespace lo6rs::serialization::binary_detail
