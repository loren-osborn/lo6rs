/** @file
 * @brief Per-document codec dispatch, dictionary coordination and opaque recovery.
 */
#pragma once
#include <lo6rs/binary/class_dictionary.hpp>
#include <lo6rs/binary/digest_io.hpp>
#include <lo6rs/binary/schema_fingerprints.hpp>
#include <lo6rs/binary/string_section.hpp>
#include <lo6rs/binary/plan.hpp>

namespace lo6rs::serialization::binary_detail {
enum class SchemaReadMode { INSPECT_ONLY, RECONCILE_NATIVE };
/// Coordinates one read or write; owns dictionaries and borrows immutable codecs.
class CSession final : public CBinaryDocumentSession {
    const CBinaryConfiguration& m_configuration;
    const CSectionLayout& m_layout;
    StreamDirection m_direction;
    const CStreamIndexCodec& m_index;
    const CStreamIndexCodec& m_collection;
    const CStreamFieldCodec& m_framing;
    CStreamSectionStates m_extraStates;
    memory::Map<std::string, std::string, std::less<>> m_resourceSections;
    CStringDictionary m_strings;
    CStreamValueSession m_values;
    CClassDictionary m_classes;
    memory::UnorderedMap<CClassReference, std::optional<CBinaryTypeLayout>, CClassReferenceHash>
        m_inlineDescriptions;
    std::shared_ptr<const CRecoveryProvenance> m_pRecovery;
    bool m_bCapturedOpaque = false;
    std::optional<CDigestEvidence> m_stringDictionaryEvidence;

    CResult<std::monostate> installExternalStringsImpl(const CContext& c,
                                                       CCallStackDebugContext& ctx) {
        auto entries = m_configuration.m_externalStrings(c);
        if (!entries)
            LO6RS_FAIL(ctx, CError("external string dictionary unavailable"));
        return m_strings.installFixedImpl(*entries, c, ctx);
    }
    std::string encodeStringSection(const CContext& c) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(
            encode_string_section_impl(m_strings, m_configuration.m_pStringCountComponent.get(),
                                       m_configuration.m_pStringEntryComponent.get(),
                                       m_configuration.m_pStringDictionaryDigest.get(), c, ctx));
    }
    void decodeStringSection(const std::string& bytes, const CContext& c) {
        CCallStackDebugContext ctx;
        auto entries =
            m_configuration.m_externalStrings ? m_configuration.m_externalStrings(c) : std::nullopt;
        m_stringDictionaryEvidence = detail::legacy_result_value(decode_string_section_impl(
            m_strings, bytes, m_configuration.m_pStringCountComponent.get(),
            m_configuration.m_pStringEntryComponent.get(),
            m_configuration.m_pStringDictionaryDigest.get(), entries ? &*entries : nullptr, c,
            ctx));
    }

    const CRecoveryProvenance* writingRecovery() const noexcept {
        return m_direction == StreamDirection::WRITE ? m_pRecovery.get() : nullptr;
    }

public:
    CSession(const CBinaryConfiguration& f, const CCompiledStreamValues& plan,
             const CSectionLayout& layout, const CStreamIndexCodec& index,
             const CStreamIndexCodec& collection, const CStreamFieldCodec& framing,
             StreamDirection direction, const CContext& limits)
        : m_configuration(f), m_layout(layout), m_direction(direction), m_index(index),
          m_collection(collection), m_framing(framing), m_strings(f.m_stringOffsets, index),
          m_values(plan,
                   {f.usesStringDictionary() ? &m_strings : nullptr, &m_index, &m_extraStates}),
          m_classes(f, index, framing, m_values, limits) {
        if (direction == StreamDirection::WRITE) {
            if (f.m_externalStrings) {
                CCallStackDebugContext ctx;
                (void)detail::legacy_result_value(installExternalStringsImpl(limits, ctx));
            }
            m_classes.prepareExternalWrite(limits);
        }
        for (std::size_t i = 0; i < f.m_extraSections.size(); ++i) {
            m_extraStates.add(layout.m_extraNames[i],
                              f.m_extraSections[i]->create(direction, limits));
            const auto catalog = f.m_extraSections[i]->indexedResourceCatalog();
            if (!catalog.empty() &&
                !m_resourceSections.emplace(catalog, layout.m_extraNames[i]).second)
                throw CLegacyException("duplicate indexed resource catalog");
        }
    }
    std::string encodeExtra(std::string_view name, const CContext& c) {
        std::stringbuf buffer;
        auto remaining = c.limits().m_maxGraphBytes;
        detail::CLimitedOutput limited(&buffer, remaining);
        std::ostream out(&limited);
        m_extraStates.at(name).write(out, c, m_values.services());
        if (!out)
            throw CLegacyException("invalid custom stream section");
        return std::move(buffer).str();
    }
    void decodeExtra(std::string_view name, const std::string& bytes, const CContext& c) {
        std::istringstream in(bytes);
        m_extraStates.at(name).read(in, c, m_values.services());
        require_end(in);
    }
    const CStreamValueSession& values() const noexcept {
        return m_values;
    }
    BinaryIntegerEncoding integerEncoding() const noexcept override {
        return m_configuration.m_integers;
    }
    bool requiresDocumentEnd() const noexcept override {
        return !m_configuration.m_magic.empty();
    }
    CResult<std::monostate> writeCountImpl(std::ostream& out, std::size_t n,
                                           CCallStackDebugContext& context) override {
        CCallStackDebugContext::CFrame frame(context,
                                             {"configured Binary collection count output"});
        return m_collection.writeImpl(out, n, context);
    }
    CResult<std::size_t> readCountImpl(std::istream& in, CCallStackDebugContext& context) override {
        CCallStackDebugContext::CFrame frame(context, {"configured Binary collection count"});
        return m_collection.readImpl(in, context);
    }
    CResult<std::monostate> writeReferenceImpl(std::ostream& out, std::string_view id,
                                               const CContext& c,
                                               CCallStackDebugContext& context) override {
        CCallStackDebugContext::CFrame frame(context, {"write Binary object identity"});
        if (m_configuration.m_references == BinaryReferenceEncoding::NUMERIC ||
            c.identityEncoding() == ObjectIdentityEncoding::ADDRESS32) {
            const auto n = detail::parse_address_identity_impl(id, context);
            if (n.encounteredError())
                return CResult<std::monostate>::propagateFailure(n);
            if (m_configuration.m_references == BinaryReferenceEncoding::NUMERIC)
                return m_index.writeImpl(out, n.value(), context);
            return CCodec<std::uint32_t, CBinary>::writeImpl(out, n.value(), c, context);
        }
        return writeStringImpl(out, id, c, context);
    }
    CResult<std::string> readReferenceImpl(std::istream& in, const CContext& c,
                                           CCallStackDebugContext& context) override {
        CCallStackDebugContext::CFrame frame(context, {"read Binary object identity"});
        if (m_configuration.m_references == BinaryReferenceEncoding::NUMERIC) {
            const auto n = m_index.readImpl(in, context);
            if (n.encounteredError())
                return CResult<std::string>::propagateFailure(n);
            return n.value() ? std::to_string(n.value()) : std::string{};
        }
        if (c.identityEncoding() == ObjectIdentityEncoding::ADDRESS32) {
            const auto n = CCodec<std::uint32_t, CBinary>::readImpl(in, c, context);
            if (n.encounteredError())
                return CResult<std::string>::propagateFailure(n);
            return n.value() ? std::to_string(n.value()) : std::string{};
        }
        return readStringImpl(in, c, context);
    }
    CResult<std::monostate>
    writeStringImpl(std::ostream& out, std::string_view value, const CContext& c,
                    CCallStackDebugContext& context,
                    StreamStringRole role = StreamStringRole::VALUE) override {
        return m_values.writeStringImpl(out, value, c, context, role);
    }
    CResult<std::string> readStringImpl(std::istream& in, const CContext& c,
                                        CCallStackDebugContext& context,
                                        StreamStringRole role = StreamStringRole::VALUE) override {
        return m_values.readStringImpl(in, c, context, role);
    }
    bool supportsResultResourceNames() const noexcept override {
        return true;
    }
    CResult<std::monostate> writeResourceNameImpl(std::ostream& out, std::string_view catalog,
                                                  std::string_view name, const CContext& c,
                                                  CCallStackDebugContext& ctx) override {
        CCallStackDebugContext::CFrame frame(
            ctx, {"write Binary resource identity", {}, std::string(catalog)});
        auto found = m_resourceSections.find(catalog);
        if (found == m_resourceSections.end())
            return writeStringImpl(out, name, c, ctx, StreamStringRole::RESOURCE_NAME);
        if (name.size() > c.limits().m_maxString)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::STRING_LIMIT_EXCEEDED, "resource name limit exceeded"));
        const auto state = m_extraStates.atImpl(found->second, ctx);
        if (state.encounteredError())
            return CResult<std::monostate>::propagateFailure(state);
        const auto code = state.value()->resourceCodeImpl(name, ctx);
        if (code.encounteredError())
            return CResult<std::monostate>::propagateFailure(code);
        const auto status = m_index.writeImpl(out, code.value(), ctx);
        if (status.encounteredError())
            return status;
        if (!out)
            LO6RS_FAIL(ctx, CError(ErrorCode::OUTPUT_FAILURE, "resource index write failed"));
        return std::monostate{};
    }
    CResult<std::string> readResourceNameImpl(std::istream& in, std::string_view catalog,
                                              const CContext& c,
                                              CCallStackDebugContext& ctx) override {
        CCallStackDebugContext::CFrame frame(
            ctx, {"read Binary resource identity", {}, std::string(catalog)});
        auto found = m_resourceSections.find(catalog);
        if (found == m_resourceSections.end())
            return readStringImpl(in, c, ctx, StreamStringRole::RESOURCE_NAME);
        const auto state = m_extraStates.atImpl(found->second, ctx);
        if (state.encounteredError())
            return CResult<std::string>::propagateFailure(state);
        const auto code = m_index.readImpl(in, ctx);
        if (code.encounteredError())
            return CResult<std::string>::propagateFailure(code);
        if (!in)
            LO6RS_FAIL(ctx, CError(ErrorCode::INPUT_FAILURE, "resource index read failed"));
        auto name = state.value()->resourceNameImpl(code.value(), ctx);
        if (name.encounteredError())
            return name;
        if (name.value().size() > c.limits().m_maxString)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::STRING_LIMIT_EXCEEDED, "resource name limit exceeded"));
        return name;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void writeResourceName(std::ostream& out, std::string_view catalog, std::string_view name,
                           const CContext& c) override {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(writeResourceNameImpl(out, catalog, name, c, ctx));
    }
    /// @exceptionsonly
    std::string readResourceName(std::istream& in, std::string_view catalog,
                                 const CContext& c) override {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(readResourceNameImpl(in, catalog, c, ctx));
    }
#endif
    void writeClass(std::ostream& out, std::string_view name, const CContext& c) override {
        m_classes.writeClass(out, name, c, writingRecovery());
    }
    CResult<std::string> readClassImpl(std::istream& in, const CContext& c,
                                       CCallStackDebugContext& ctx) override {
        return m_classes.readClassImpl(in, c, ctx);
    }
    CResult<const std::optional<CBinaryTypeLayout>*>
    inlineClassDescriptionImpl(const CClassInfo& cls, const CContext& c,
                               CCallStackDebugContext& ctx) override {
        using Result = CResult<const std::optional<CBinaryTypeLayout>*>;
        if (!detail::context_execution(c).m_pBinaryInlineBodies ||
            !detail::context_execution(c).m_pBinaryInlineBodies->usesSchemaDescriptions())
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                                   "no dictionary embedded selection policy"));
        // Authorize before invoking the trusted application prototype.
        if (detail::context_execution(c).m_observeStructuralEmbedded) {
            auto known =
                detail::graph_class_impl(cls.name().m_programmatic, format<CBinary>(), c, ctx);
            if (known.encounteredError())
                return Result::propagateFailure(known);
            if (!c.classVisible(cls) || cls.recoveryOnly() || known.value() != &cls ||
                (c.policy().m_allowGraphClass && !c.policy().m_allowGraphClass(cls)))
                LO6RS_FAIL(ctx, CError(ErrorCode::REJECTED_GRAPH_CLASS,
                                       "unregistered or rejected embedded schema class"));
        }
        if (auto entry = m_inlineDescriptions.find(CClassReference(&cls));
            entry != m_inlineDescriptions.end())
            return &entry->second;
        if (m_inlineDescriptions.size() >= c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                                   "embedded class schema count exceeded"));
        auto description = detail::context_execution(c).m_pBinaryInlineBodies->describeClass(cls);
        return &m_inlineDescriptions.emplace(CClassReference(&cls), std::move(description))
                    .first->second;
    }
    const std::optional<CBinaryTypeLayout>& inlineClassDescription(const CClassInfo& cls,
                                                                   const CContext& c) override {
        CCallStackDebugContext ctx;
        return *detail::legacy_result_value(inlineClassDescriptionImpl(cls, c, ctx));
    }
    CResult<std::monostate> registerObjectImpl(const CClassInfo& cls, const CContext& c,
                                               CCallStackDebugContext& ctx) override {
        return m_classes.registerObjectImpl(cls, c, writingRecovery(), ctx);
    }
    void registerObject(const CClassInfo& cls, const CContext& c) override {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(registerObjectImpl(cls, c, ctx));
    }
    CResult<const memory::Vector<std::string>*>
    readOrderImpl(const CClassInfo& cls, const CContext& c, CCallStackDebugContext& ctx) override {
        return m_classes.readOrderImpl(cls, c, m_pRecovery.get(), m_direction, ctx);
    }
    const memory::Vector<std::string>* readOrder(const CClassInfo& cls,
                                                 const CContext& c) override {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(readOrderImpl(cls, c, ctx));
    }
    void prepareRecovery(const CContext& c, RecoveryDocumentKind kind) {
        if (!supports_recovery(m_configuration, c))
            throw CLegacyException(
                "configured binary recovery requires the default framed dictionary profile");
        auto state_ptr = memory::make_shared<CRecoveryProvenance>();
        state_ptr->m_strings = m_strings.snapshot();
        state_ptr->m_classes = m_classes.classes();
        state_ptr->m_bLegacyResourceNames = c.policy().m_bLegacyResourceNameDomain;
        state_ptr->m_kind = kind;
        m_pRecovery = std::move(state_ptr);
    }
    void seedRecovery(std::shared_ptr<const COpaqueStreamProvenance> state_ptr, const CContext& c,
                      RecoveryDocumentKind kind) {
        if (!state_ptr)
            return;
        const auto* recovery_ptr = state_ptr->binaryRecovery();
        m_pRecovery = recovery_ptr
                          ? std::shared_ptr<const CRecoveryProvenance>(state_ptr, recovery_ptr)
                          : nullptr;
        if (!m_pRecovery || !supports_recovery(m_configuration, c) || m_pRecovery->m_kind != kind ||
            m_pRecovery->m_bLegacyResourceNames != c.policy().m_bLegacyResourceNameDomain)
            throw CLegacyException("incompatible binary recovery provenance");
        for (const auto& str : m_pRecovery->m_strings)
            (void)m_strings.internString(str, c);
        m_classes.seed(*m_pRecovery, c);
    }
    std::shared_ptr<const COpaqueStreamProvenance> opaqueProvenance() const override {
        return m_pRecovery;
    }
    std::string_view opaqueFormatId() const noexcept override {
        return "LO6B:1";
    }
    std::shared_ptr<const COpaqueStreamProvenance> capturedProvenance() const noexcept {
        return m_bCapturedOpaque ? m_pRecovery : nullptr;
    }
    bool acceptsOpaque(const CGenericData& data) const noexcept override {
        return writingRecovery() && data.m_pStreamProvenance == m_pRecovery &&
               data.m_format == opaqueFormatId() && !data.m_unknownClassName &&
               data.m_bGraphIdentityContext == (m_pRecovery->m_kind == RecoveryDocumentKind::GRAPH);
    }
    const CBinaryRecoveredField* recoveredField(const CClassInfo& cls,
                                                std::string_view name) const override {
        return m_classes.recoveredField(cls, name);
    }
    CResult<std::monostate> noteTypedRecoveryImpl(CCallStackDebugContext& context) override {
        if (!m_pRecovery || writingRecovery())
            LO6RS_FAIL(context, CError("typed binary recovery unavailable"));
        m_bCapturedOpaque = true;
        return std::monostate{};
    }
    CGenericValue captureOpaque(std::istream& in, const CContext& c) override {
        if (!m_pRecovery || writingRecovery())
            throw CLegacyException("binary opaque capture unavailable");
        CGenericValue value;
        value.m_kind = CGenericValue::Kind::FRAGMENT;
        readPayload(in, c, [&](std::istream& source) {
            for (auto ch = source.rdbuf()->sbumpc(); ch != EOF; ch = source.rdbuf()->sbumpc()) {
                if (value.m_spelling.size() >= c.limits().m_maxGraphBytes)
                    throw CLegacyException("opaque binary field byte limit exceeded");
                value.m_spelling.push_back(static_cast<char>(ch));
            }
        });
        m_bCapturedOpaque = true;
        return value;
    }
    CResult<const memory::Vector<std::string>*>
    writeOrderImpl(const CObject& object, const CContext& c, CCallStackDebugContext& ctx) override {
        using Result = CResult<const memory::Vector<std::string>*>;
        if (!writingRecovery())
            return static_cast<const memory::Vector<std::string>*>(nullptr);
        auto name = detail::graph_class_name_impl(object.GetClassInfo(), c, ctx);
        if (name.encounteredError())
            return Result::propagateFailure(name);
        if (!m_classes.retained(std::string(name.value()->m_programmatic), *m_pRecovery))
            return static_cast<const memory::Vector<std::string>*>(nullptr);
        return readOrderImpl(object.GetClassInfo(), c, ctx);
    }
    const memory::Vector<std::string>* writeOrder(const CObject& object,
                                                  const CContext& c) override {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(writeOrderImpl(object, c, ctx));
    }
    void attachRootProvenance(CObject& root) const {
        if (!m_bCapturedOpaque || root.genericData())
            return;
        auto data_ptr = std::make_unique<CGenericData>();
        data_ptr->m_format = opaqueFormatId();
        data_ptr->m_pStreamProvenance = m_pRecovery;
        root.replaceGenericData(std::move(data_ptr));
    }
    CResult<std::monostate> writePayloadImpl(std::ostream& out, const CContext& c,
                                             const PayloadWriter& value,
                                             CCallStackDebugContext& ctx) override {
        return stream_detail::write_framed_value_impl(m_framing, out, c, value, ctx);
    }
    void writePayload(std::ostream& out, const CContext& c,
                      const std::function<void(std::ostream&)>& value) override {
        stream_detail::write_framed_value(m_framing, out, c, value);
    }
    void readPayload(std::istream& in, const CContext& c,
                     const std::function<void(std::istream&)>& value) override {
        stream_detail::read_framed_value(m_framing, in, c, value);
    }
    void skipPayload(std::istream& in, const CContext& c) override {
        if (m_framing.skipping() != StreamFieldSkipping::SUPPORTED)
            throw CLegacyException("cannot skip unframed binary field");
        m_framing.skip(in, c);
        if (!in)
            throw CLegacyException("field codec failed to skip a value");
    }
    /// Finalize producers before their dependencies; never revisit native objects.
    memory::Vector<std::string> encodeSections(std::string objects, const CContext& c) {
        memory::Vector<std::string> sections(3 + m_configuration.m_extraSections.size());
        sections[2] = std::move(objects);
        if (m_configuration.m_magic.empty())
            return sections;
        for (auto i : m_layout.m_plan.finalizationOrder()) {
            auto slot = m_layout.m_slots[i];
            switch (slot) {
            case 2:
                break; // staged by the single traversal
            case 1:
                sections[1] = m_classes.encodeClasses(c);
                break;
            case 0:
                sections[0] = encodeStringSection(c);
                break;
            default:
                sections[slot] = encodeExtra(m_layout.m_extraNames[slot - 3], c);
                break;
            }
        }
        return sections;
    }
    /// Populate section services in dependency order before object reconstruction.
    void decodeSections(const memory::Vector<std::string>& sections, const CContext& c,
                        bool dynamic_enabled_bool, SchemaReadMode mode) {
        for (auto i : m_layout.m_plan.readOrder()) {
            auto slot = m_layout.m_slots[i];
            switch (slot) {
            case 0:
                decodeStringSection(sections[0], c);
                break;
            case 1:
                m_classes.decodeClasses(sections[1], c, dynamic_enabled_bool);
                if (mode == SchemaReadMode::RECONCILE_NATIVE &&
                    m_configuration.m_schemas == BinarySchemaSource::EMBEDDED)
                    m_classes.validateDynamicTypes(c);
                break;
            case 2:
                break; // reconstruction after schema preparation
            default:
                decodeExtra(m_layout.m_extraNames[slot - 3], sections[slot], c);
                break;
            }
        }
    }
    CBinaryDocumentInfo info() const {
        CBinaryDocumentInfo result;
        result.m_strings = m_strings.snapshot();
        result.m_stringDictionaryEvidence = m_stringDictionaryEvidence;
        result.m_classes = m_classes.classes();
        result.m_classDictionaryEvidence = m_classes.classDictionaryEvidence();
        result.m_dynamicVocabularyEvidence = m_classes.dynamicVocabularyEvidence();
        result.m_classDescriptionEvidence = m_classes.classDescriptionEvidence();
        result.m_unverifiedClassDescriptionEvidence = m_classes.externalEvidence();
        result.m_dynamicTypes = m_classes.dynamicTypes();
        return result;
    }
};
} // namespace lo6rs::serialization::binary_detail
