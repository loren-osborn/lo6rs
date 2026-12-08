/** @file
 * @brief Composed Text/Wire profiles and common compiled document facade.
 */
#pragma once
#include <lo6rs/configured_binary.hpp>
#include <lo6rs/stream/mixed_object.hpp>
#include <variant>

namespace lo6rs::serialization {
// Existing structural grammars remain selectable while their individual
// framing operations are being extracted. The value layer is shared with
// configured Binary, not a replacement traversal.
enum class StreamGrammar { TEXT, WIRE };
/// Select an existing native grammar and compatible physical representation components.
struct CStreamConfiguration {
    StreamGrammar m_grammar;
    CStreamValueConfiguration m_values;
    std::shared_ptr<const CStreamCollectionCodec> m_pCollections;
    std::shared_ptr<const CStreamGraphEnvelopeCodec> m_pGraphEnvelope;
    std::optional<CTextSyntax> m_textSyntax;
    /// Opt-in bit-framed direct objects only; other document shapes reject this plan.
    std::optional<CStreamBitObjectConfiguration> m_bitObject{};
    static CStreamConfiguration native(StreamGrammar grammar) {
        switch (grammar) {
        case StreamGrammar::TEXT:
            return {
                grammar, CStreamValueConfiguration::text(), text_collection(), {}, CTextSyntax{}};
        case StreamGrammar::WIRE:
            return {grammar,
                    CStreamValueConfiguration::wire(),
                    counted_collection(varuint_index()),
                    table_graph_envelope(),
                    {}};
        }
        throw CError("invalid stream grammar");
    }
};
/// Reusable validated stream profile; every operation owns its synchronous value session.
class CCompiledStreamFormat {
    CStreamConfiguration m_configuration;
    CCompiledStreamValues m_values;
    const CFormat* m_pGrammar;
    bool m_bOpaqueCompatible{};
    static const CFormat& select(StreamGrammar grammar) {
        switch (grammar) {
        case StreamGrammar::TEXT:
            return format<CText>();
        case StreamGrammar::WIRE:
            return format<CWire>();
        }
        throw CError("invalid stream grammar");
    }
    // Each call owns the value services and its own copy of caller options.
    // The bound Context must never outlive the session it refers to.
    struct COperation {
        CStreamValueSession m_session;
        CContext m_context;

        static void validate(const CCompiledStreamFormat& format, const CContext& options,
                             bool mixed) {
            if (format.m_configuration.m_bitObject.has_value() != mixed)
                throw CError("mixed stream plan requires a bit-framed direct object");
            if (options.hasRepresentationServices())
                throw CError("nested configured stream session");
            // Never reinterpret opaque values under unqualified encodings.
            if (!format.m_bOpaqueCompatible && options.requestsUnknownRecovery())
                throw CError("configured stream opaque recovery is not supported yet");
        }
        static CContext bind(const CCompiledStreamFormat& format, const CContext& options,
                             const CStreamValueSession& session, bool mixed = false) {
            validate(format, options, mixed);
            CContext context = options;
            context.m_pStreamValues = &session;
            context.m_pStreamCollections = format.m_configuration.m_pCollections.get();
            context.m_pStreamGraphEnvelope = format.m_configuration.m_pGraphEnvelope.get();
            context.m_pStreamTextSyntax = format.m_configuration.m_textSyntax
                                              ? &*format.m_configuration.m_textSyntax
                                              : nullptr;
            return context;
        }
        COperation(const CCompiledStreamFormat& format, const CContext& options)
            : m_session(format.m_values, {},
                        format.m_bOpaqueCompatible ? StreamOpaquePolicy::PRESERVE_COMPATIBLE
                                                   : StreamOpaquePolicy::REJECT),
              m_context(bind(format, options, m_session)) {}
        COperation(const COperation&) = delete;
        COperation& operator=(const COperation&) = delete;
    };

public:
    explicit CCompiledStreamFormat(CStreamConfiguration configuration)
        : m_configuration(std::move(configuration)),
          m_values(m_configuration.m_values,
                   m_configuration.m_grammar == StreamGrammar::TEXT ? StreamDocumentKind::TEXT
                                                                    : StreamDocumentKind::BINARY,
                   StreamPoolAvailability::ABSENT),
          m_pGrammar(&select(m_configuration.m_grammar)) {
        detail::check_format(*m_pGrammar);
        if (m_configuration.m_bitObject) {
            if (m_configuration.m_grammar != StreamGrammar::WIRE ||
                m_configuration.m_values.m_pBooleans)
                throw CError("mixed direct objects require Wire and no byte Boolean binding");
            (void)m_configuration.m_bitObject->frame();
        }
        if (m_configuration.m_textSyntax) {
            if (m_configuration.m_grammar != StreamGrammar::TEXT)
                throw CError("text syntax requires the Text grammar");
            m_configuration.m_textSyntax->validate();
            if (!m_configuration.m_pCollections)
                m_configuration.m_pCollections = text_collection();
        }
        if (m_configuration.m_pGraphEnvelope) {
            if (m_pGrammar->m_pInlineGraph)
                throw CError("graph envelope conflicts with inline discovery grammar");
            require_stream_representation(m_configuration.m_pGraphEnvelope->representation(),
                                          StreamDocumentKind::BINARY);
        }
        if (m_configuration.m_pCollections) {
            if (m_configuration.m_grammar == StreamGrammar::TEXT &&
                m_configuration.m_pCollections != text_collection() &&
                m_configuration.m_pCollections != text_collection(TextCollectionLayout::COMPACT))
                throw CError(
                    "collection framing is not compatible with the text discovery grammar");
            const auto kind = m_configuration.m_grammar == StreamGrammar::TEXT
                                  ? StreamDocumentKind::TEXT
                                  : StreamDocumentKind::BINARY;
            require_stream_representation(m_configuration.m_pCollections->representation(), kind);
            require_stream_boundary(m_configuration.m_pCollections->boundaryContract(),
                                    StreamBoundaryContext::CONSECUTIVE_VALUES);
        }
        for (std::size_t i = 0; i < 5; ++i)
            if (!m_values.dependencies(static_cast<StreamStringRole>(i)).empty())
                throw CError("legacy stream grammar has no custom section services");
        // Structural roles are still owned by the existing grammar. Do not
        // advertise overrides that would only affect some of their occurrences.
        for (std::size_t i = 1; i < m_configuration.m_values.m_roles.size(); ++i)
            if (m_configuration.m_values.m_roles[i])
                throw CError("structural string roles require the composed Binary grammar");
        // Only a proven native encoding may share opaque Text provenance.
        m_bOpaqueCompatible =
            m_configuration.m_grammar == StreamGrammar::TEXT &&
            (!m_configuration.m_textSyntax || m_configuration.m_textSyntax->nativeGrammar()) &&
            m_configuration.m_values.m_pStrings == quoted_string() &&
            m_configuration.m_values.m_pIntegers == decimal_integer() &&
            !m_configuration.m_values.m_pFloatingBits && !m_configuration.m_values.m_pBooleans &&
            (!m_configuration.m_values.m_roles[0] ||
             m_configuration.m_values.m_roles[0] == quoted_string());
    }
    const CStreamConfiguration& configuration() const noexcept {
        return m_configuration;
    }
    void writeGraph(std::ostream& out, const CObject& root, const CContext& c = {}) const {
        COperation operation(*this, c);
        serialization::write_graph(out, root, *m_pGrammar, operation.m_context);
    }
    void writeGraph(std::ostream& out, const CObjectGraph& root, const CContext& c = {}) const {
        COperation operation(*this, c);
        serialization::write_graph(out, root, *m_pGrammar, operation.m_context);
    }
    CObjectGraph readGraph(std::istream& in, const CContext& c = {}) const {
        detail::CAssetReadScope scope(c);
        COperation operation(*this, scope.options());
        auto result = serialization::read_graph(in, *m_pGrammar, operation.m_context);
        scope.commit();
        return result;
    }
    std::shared_ptr<CObject>
    readTree(std::istream& in, const CContext& c = {},
             const CClassInfo& expected = CObject::staticClassInfo()) const {
        detail::CAssetReadScope scope(c);
        COperation operation(*this, scope.options());
        auto result_ptr = serialization::read_tree(in, *m_pGrammar, operation.m_context, expected);
        scope.commit();
        return result_ptr;
    }
    memory::Vector<std::shared_ptr<CObject>>
    readTreeSection(std::istream& in, std::size_t size, const CContext& c = {},
                    const CClassInfo& expected = CObject::staticClassInfo()) const {
        detail::CAssetReadScope scope(c);
        COperation operation(*this, scope.options());
        auto result =
            serialization::read_tree_section(in, size, *m_pGrammar, operation.m_context, expected);
        scope.commit();
        return result;
    }
    CObjectGraph readGraphStrict(std::istream& in, const CContext& c = {}) const {
        COperation operation(*this, c);
        return serialization::read_graph_strict(in, *m_pGrammar, operation.m_context);
    }
    template <class... Bases>
    CObjectGraph readGraphPermissive(std::istream& in, const CContext& c = {}) const {
        COperation operation(*this, detail::permissive_read_options<Bases...>(c));
        return serialization::read_graph(in, *m_pGrammar, operation.m_context);
    }
    void writeTree(std::ostream& out, const CObject& root, const CContext& c = {}) const {
        COperation operation(*this, c);
        serialization::write_tree(out, root, *m_pGrammar, operation.m_context);
    }
    std::shared_ptr<CObject>
    readTreeStrict(std::istream& in, const CContext& c = {},
                   const CClassInfo& expected = CObject::staticClassInfo()) const {
        COperation operation(*this, c);
        return serialization::read_tree_strict(in, *m_pGrammar, operation.m_context, expected);
    }
    template <class... Bases>
    std::shared_ptr<CObject>
    readTreePermissive(std::istream& in, const CContext& c = {},
                       const CClassInfo& expected = CObject::staticClassInfo()) const {
        COperation operation(*this, detail::permissive_read_options<Bases...>(c));
        return serialization::read_tree(in, *m_pGrammar, operation.m_context, expected);
    }
    std::string encodeTreeSection(std::span<const CObject* const> roots,
                                  const CContext& c = {}) const {
        COperation operation(*this, c);
        return serialization::encode_tree_section(roots, *m_pGrammar, operation.m_context);
    }
    memory::Vector<std::shared_ptr<CObject>>
    readTreeSectionStrict(std::istream& in, std::size_t size, const CContext& c = {},
                          const CClassInfo& expected = CObject::staticClassInfo()) const {
        COperation operation(*this, detail::strict_read_options(c));
        return serialization::read_tree_section(in, size, *m_pGrammar, operation.m_context,
                                                expected);
    }
    template <class... Bases>
    memory::Vector<std::shared_ptr<CObject>>
    readTreeSectionPermissive(std::istream& in, std::size_t size, const CContext& c = {},
                              const CClassInfo& expected = CObject::staticClassInfo()) const {
        COperation operation(*this, detail::permissive_read_options<Bases...>(c));
        return serialization::read_tree_section(in, size, *m_pGrammar, operation.m_context,
                                                expected);
    }

    std::string encodeObject(const CObject& object, const CContext& c = {}) const {
        if (const auto& mixed = m_configuration.m_bitObject) {
            return stream_detail::stage_mixed_object(*mixed, c, [&](CStreamBitWriter& writer) {
                stream_detail::CMixedObjectOutput buffer(writer, mixed->m_alignment);
                std::ostream out(&buffer);
                stream_detail::CMixedObjectValues session(m_values, mixed->m_booleans, out, writer);
                auto options = COperation::bind(*this, c, session, true);
                serialization::write_object(out, object, *m_pGrammar, options);
                if (!out)
                    throw CError("mixed object write failed");
            });
        }
        COperation operation(*this, c);
        const auto& options = operation.m_context;
        std::stringbuf buffer;
        auto remaining = options.m_maxGraphBytes;
        detail::CLimitedOutput bounded(&buffer, remaining);
        std::ostream out(&bounded);
        serialization::write_object(out, object, *m_pGrammar, options);
        if (!out)
            throw CError("object write failed or byte budget exceeded");
        return std::move(buffer).str();
    }

private:
    void readObjectBounded(std::istream& in, std::size_t size, CObject& object,
                           const CContext& c) const {
        if (size > c.m_maxGraphBytes)
            throw CError("object byte limit exceeded");
        if (const auto& mixed = m_configuration.m_bitObject) {
            COperation::validate(*this, c, true);
            detail::CLimitedInput limited(in.rdbuf(), size);
            std::istream bounded(&limited);
            auto frame_limits = c;
            frame_limits.m_maxGraphBytes = size;
            mixed->frame().read(bounded, frame_limits, [&](CBitReader& reader) {
                stream_detail::CMixedObjectInput buffer(reader, mixed->m_alignment);
                std::istream input(&buffer);
                stream_detail::CMixedObjectValues session(m_values, mixed->m_booleans, input,
                                                          reader);
                auto options = COperation::bind(*this, c, session, true);
                detail::read_object_checked(input, object, *m_pGrammar, options, [&] {
                    if (!input || reader.remaining() || limited.remaining())
                        throw CError("mixed direct object extent mismatch");
                });
            });
            return;
        }
        COperation operation(*this, c);
        const auto& options = operation.m_context;
        detail::CLimitedInput limited(in.rdbuf(), size);
        std::istream bounded(&limited);
        detail::read_object_checked(bounded, object, *m_pGrammar, options, [&] {
            if (limited.remaining())
                throw CError("direct object extent mismatch");
        });
    }

public:
    void readObject(std::istream& in, std::size_t size, CObject& object,
                    const CContext& c = {}) const {
        detail::CAssetReadScope scope(c);
        readObjectBounded(in, size, object, scope.options());
        scope.commit();
    }
    void readObjectStrict(std::istream& in, std::size_t size, CObject& object,
                          const CContext& c = {}) const {
        if (object.classInfo().recoveryOnly() ||
            (object.genericData() && object.genericData()->m_unknownClassName))
            throw CError("strict reconstruction requires an authoritative object class");
        readObjectBounded(in, size, object, detail::strict_read_options(c));
    }
    template <class... Bases>
    void readObjectPermissive(std::istream& in, std::size_t size, CObject& object,
                              const CContext& c = {}) const {
        readObjectBounded(in, size, object, detail::permissive_read_options<Bases...>(c));
    }
};
/// One public document-level configuration and execution interface. Profiles
/// retain their own physical grammar and compatibility identity.
struct CDocumentConfiguration {
    std::variant<CStreamConfiguration, CBinaryConfiguration> m_profile;
    static CDocumentConfiguration text() {
        return {CStreamConfiguration::native(StreamGrammar::TEXT)};
    }
    static CDocumentConfiguration binary() {
        return {CBinaryConfiguration::dictionary()};
    }
    /// Explicit selection of the versioned self-describing Binary candidate.
    static CDocumentConfiguration selfDescribingBinary() {
        return {CBinaryConfiguration::selfDescribing()};
    }
    static CDocumentConfiguration wire() {
        return {CStreamConfiguration::native(StreamGrammar::WIRE)};
    }
    static CDocumentConfiguration packed() {
        return {CBinaryConfiguration::packed()};
    }
};
/// Dispatch a common document API to its selected compiled physical profile.
/// Does not change the native configured format inventory or infer a grammar from input.
class CCompiledDocumentFormat {
    using Plan = std::variant<CCompiledStreamFormat, CCompiledBinaryFormat>;
    Plan m_plan;
    static Plan compile(CDocumentConfiguration c) {
        return std::visit(
            [](auto&& profile) -> Plan {
                using P = std::remove_cvref_t<decltype(profile)>;
                if constexpr (std::same_as<P, CStreamConfiguration>)
                    return Plan(std::in_place_type<CCompiledStreamFormat>, std::move(profile));
                else
                    return Plan(std::in_place_type<CCompiledBinaryFormat>, std::move(profile));
            },
            std::move(c.m_profile));
    }

public:
    /// Reserved application-facing mode IDs, not physical format identifiers.
    enum DefaultSerializationTypes : unsigned int { TEXT = 0, BINARY = 1, WIRE = 2 };
    explicit CCompiledDocumentFormat(CDocumentConfiguration c) : m_plan(compile(std::move(c))) {}
    CDocumentConfiguration configuration() const {
        return std::visit(
            [](const auto& p) -> CDocumentConfiguration { return {p.configuration()}; }, m_plan);
    }
    /// Structural reader-knowledge analysis; legacy Text/Wire are not modeled yet.
    std::optional<CKnowledgePlan> readerKnowledge() const {
        if (const auto* binary_ptr = std::get_if<CCompiledBinaryFormat>(&m_plan))
            return binary_ptr->readerKnowledge();
        return std::nullopt;
    }
    void writeGraph(std::ostream& out, const CObject& root, const CContext& c = {}) const {
        std::visit([&](const auto& p) { p.writeGraph(out, root, c); }, m_plan);
    }
    void writeGraph(std::ostream& out, const CObjectGraph& graph, const CContext& c = {}) const {
        std::visit([&](const auto& p) { p.writeGraph(out, graph, c); }, m_plan);
    }
    CObjectGraph readGraph(std::istream& in, const CContext& c = {}) const {
        return std::visit([&](const auto& p) { return p.readGraph(in, c); }, m_plan);
    }
    std::shared_ptr<CObject>
    readTree(std::istream& in, const CContext& c = {},
             const CClassInfo& expected = CObject::staticClassInfo()) const {
        return std::visit([&](const auto& p) { return p.readTree(in, c, expected); }, m_plan);
    }
    memory::Vector<std::shared_ptr<CObject>>
    readTreeSection(std::istream& in, std::size_t size, const CContext& c = {},
                    const CClassInfo& expected = CObject::staticClassInfo()) const {
        return std::visit([&](const auto& p) { return p.readTreeSection(in, size, c, expected); },
                          m_plan);
    }
    void readObject(std::istream& in, std::size_t size, CObject& object,
                    const CContext& c = {}) const {
        std::visit([&](const auto& p) { p.readObject(in, size, object, c); }, m_plan);
    }
    CObjectGraph readGraphStrict(std::istream& in, const CContext& c = {}) const {
        return std::visit([&](const auto& p) { return p.readGraphStrict(in, c); }, m_plan);
    }
    void writeTree(std::ostream& out, const CObject& root, const CContext& c = {}) const {
        std::visit([&](const auto& p) { p.writeTree(out, root, c); }, m_plan);
    }
    std::shared_ptr<CObject>
    readTreeStrict(std::istream& in, const CContext& c = {},
                   const CClassInfo& expected = CObject::staticClassInfo()) const {
        return std::visit([&](const auto& p) { return p.readTreeStrict(in, c, expected); }, m_plan);
    }
    template <class... Bases>
    CObjectGraph readGraphPermissive(std::istream& in, const CContext& c = {}) const {
        if (auto plan_ptr = std::get_if<CCompiledStreamFormat>(&m_plan))
            return plan_ptr->template readGraphPermissive<Bases...>(in, c);
        return std::get<CCompiledBinaryFormat>(m_plan).readGraph(
            in, detail::permissive_read_options<Bases...>(c));
    }
    template <class... Bases>
    std::shared_ptr<CObject>
    readTreePermissive(std::istream& in, const CContext& c = {},
                       const CClassInfo& expected = CObject::staticClassInfo()) const {
        if (auto plan_ptr = std::get_if<CCompiledStreamFormat>(&m_plan))
            return plan_ptr->template readTreePermissive<Bases...>(in, c, expected);
        return std::get<CCompiledBinaryFormat>(m_plan).readTree(
            in, detail::permissive_read_options<Bases...>(c), expected);
    }
    std::string encodeTreeSection(std::span<const CObject* const> roots,
                                  const CContext& c = {}) const {
        return std::visit([&](const auto& p) { return p.encodeTreeSection(roots, c); }, m_plan);
    }
    memory::Vector<std::shared_ptr<CObject>>
    readTreeSectionStrict(std::istream& in, std::size_t size, const CContext& c = {},
                          const CClassInfo& expected = CObject::staticClassInfo()) const {
        return std::visit(
            [&](const auto& p) { return p.readTreeSectionStrict(in, size, c, expected); }, m_plan);
    }
    template <class... Bases>
    memory::Vector<std::shared_ptr<CObject>>
    readTreeSectionPermissive(std::istream& in, std::size_t size, const CContext& c = {},
                              const CClassInfo& expected = CObject::staticClassInfo()) const {
        if (auto plan_ptr = std::get_if<CCompiledStreamFormat>(&m_plan))
            return plan_ptr->template readTreeSectionPermissive<Bases...>(in, size, c, expected);
        return std::get<CCompiledBinaryFormat>(m_plan).readTreeSection(
            in, size, detail::permissive_read_options<Bases...>(c), expected);
    }

    std::string encodeObject(const CObject& object, const CContext& c = {}) const {
        return std::visit([&](const auto& p) { return p.encodeObject(object, c); }, m_plan);
    }
    void readObjectStrict(std::istream& in, std::size_t size, CObject& object,
                          const CContext& c = {}) const {
        std::visit([&](const auto& p) { p.readObjectStrict(in, size, object, c); }, m_plan);
    }
    template <class... Bases>
    void readObjectPermissive(std::istream& in, std::size_t size, CObject& object,
                              const CContext& c = {}) const {
        if (auto plan_ptr = std::get_if<CCompiledStreamFormat>(&m_plan))
            return plan_ptr->template readObjectPermissive<Bases...>(in, size, object, c);
        std::get<CCompiledBinaryFormat>(m_plan).readObject(
            in, size, object, detail::permissive_read_options<Bases...>(c));
    }
};
inline const CCompiledDocumentFormat& default_stream_text() {
    static const CCompiledDocumentFormat p(CDocumentConfiguration::text());
    return p;
}
inline const CCompiledDocumentFormat& default_stream_binary() {
    static const CCompiledDocumentFormat p(CDocumentConfiguration::binary());
    return p;
}
inline const CCompiledDocumentFormat& default_stream_wire() {
    static const CCompiledDocumentFormat p(CDocumentConfiguration::wire());
    return p;
}
} // namespace lo6rs::serialization
