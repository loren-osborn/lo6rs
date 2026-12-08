/** @file
 * @brief Compiled Binary profile and graph/tree/forest/direct reconstruction operations.
 */
#pragma once
#include <lo6rs/binary/document_transport.hpp>
#include <lo6rs/binary/session.hpp>
#include <lo6rs/graph.hpp>
#include <lo6rs/tree.hpp>
#include <lo6rs/stream/knowledge.hpp>

namespace lo6rs::serialization {
/// Immutable validated profile for composed Binary documents.
/// Each operation owns a fresh session. The legacy `format<Binary>()`
/// remains a separate packed representation; compiling this profile does
/// not change the native format inventory.
class CCompiledBinaryFormat {
    using DocumentMode = binary_detail::DocumentMode;
    CBinaryConfiguration m_configuration;
    CCompiledStreamValues m_values;
    binary_detail::CSectionLayout m_layout;
    std::shared_ptr<const CStreamIndexCodec> m_pIndex, m_pCollection;
    std::shared_ptr<const CStreamFieldCodec> m_pFraming;
    std::shared_ptr<const CStreamCollectionCodec> m_pPropertyCollections;
    std::shared_ptr<const CStreamBinaryHeaderCodec> m_pHeader;
    std::size_t m_headerSize{};
    binary_detail::CDocumentTransport transport() const noexcept {
        return {m_configuration, m_layout, *m_pHeader, m_headerSize};
    }
    // Own the format services and the Context which borrows them in one scope.
    // Member order destroys the Context before the session. Neither may move:
    // the session contains self-referential dictionary and stream services.
    struct COperation {
        binary_detail::CSession m_session;
        CContext m_context;

        // A prepared direct-read copy can be moved in after the session has
        // observed it. Other operations retain the original options/copy split.
        template <class Options>
        COperation(const CCompiledBinaryFormat& format, StreamDirection direction,
                   Options&& options, DocumentMode mode,
                   std::shared_ptr<const COpaqueStreamProvenance> provenance_ptr = {})
            : m_session(format.m_configuration, format.m_values, format.m_layout, *format.m_pIndex,
                        *format.m_pCollection, *format.m_pFraming, direction, options),
              m_context(std::forward<Options>(options)) {
            // Recovery seeding sees the original options, not bound services.
            if (direction == StreamDirection::WRITE)
                m_session.seedRecovery(std::move(provenance_ptr), m_context, recoveryKind(mode));
            m_context.m_pBinaryDocument = &m_session;
            m_context.m_pStreamValues = &m_session.values();
            m_context.m_pStreamCollections = format.m_pPropertyCollections.get();
            m_context.m_pStreamGraphEnvelope = format.m_configuration.m_pGraphEnvelope.get();
        }
        COperation(const COperation&) = delete;
        COperation& operator=(const COperation&) = delete;
    };
    void requireRecoveryProfile(const CContext& c) const {
        if (c.unknownFields() == UnknownFieldPolicy::PRESERVE &&
            !binary_detail::supports_recovery(m_configuration, c))
            throw CError(
                "configured binary recovery requires the default framed dictionary profile");
    }
    static void fresh(const CContext& c) {
        if (c.hasRepresentationServices())
            throw CError("nested configured binary document session");
    }
    static binary_detail::RecoveryDocumentKind recoveryKind(DocumentMode mode) {
        using Kind = binary_detail::RecoveryDocumentKind;
        switch (mode) {
        case DocumentMode::GRAPH:
            return Kind::GRAPH;
        case DocumentMode::DIRECT_OBJECT:
            return Kind::DIRECT_OBJECT;
        case DocumentMode::TREE:
        case DocumentMode::FOREST:
            return Kind::TREE;
        }
        throw CError("invalid document mode");
    }
    static std::shared_ptr<const COpaqueStreamProvenance> rootProvenance(const CObject& root) {
        return root.genericData() ? root.genericData()->m_pStreamProvenance : nullptr;
    }
    static std::shared_ptr<const COpaqueStreamProvenance>
    forestProvenance(std::span<const CObject* const> roots) {
        std::shared_ptr<const COpaqueStreamProvenance> state_ptr;
        for (auto* root_ptr : roots) {
            if (!root_ptr)
                throw CError("null tree section root");
            auto current_ptr = rootProvenance(*root_ptr);
            if (current_ptr && state_ptr && current_ptr != state_ptr)
                throw CError("mixed binary recovery provenance");
            if (current_ptr)
                state_ptr = std::move(current_ptr);
        }
        return state_ptr;
    }
    struct CPreparedSections {
        memory::Vector<std::string> m_sections;
        std::size_t m_maxBytes;
        std::uint32_t m_flags;
    };
    template <class Write>
    CPreparedSections
    prepareDocument(const CContext& options, DocumentMode mode, Write write,
                    std::shared_ptr<const COpaqueStreamProvenance> provenance_ptr = {}) const {
        fresh(options);
        if (mode != DocumentMode::DIRECT_OBJECT)
            detail::graph_context(options);
        if (provenance_ptr && mode == DocumentMode::DIRECT_OBJECT)
            detail::graph_context(options);
        COperation operation(*this, StreamDirection::WRITE, options, mode,
                             std::move(provenance_ptr));
        auto& [session, c] = operation;
        std::stringbuf buffer;
        auto remaining = c.m_maxGraphBytes;
        detail::CLimitedOutput bounded(&buffer, remaining);
        std::ostream payload(&bounded);
        write(payload, c);
        if (!payload)
            throw CError("configured binary object byte budget exceeded");
        return {
            session.encodeSections(std::move(buffer).str(), c), c.m_maxGraphBytes,
            binary_detail::flags(m_configuration, mode, c, dynamic_property_schema() != nullptr)};
    }
    template <class Write>
    void writeDocument(std::ostream& out, const CContext& options, DocumentMode mode, Write write,
                       std::shared_ptr<const COpaqueStreamProvenance> provenance_ptr = {}) const {
        auto prepared = prepareDocument(options, mode, std::move(write), std::move(provenance_ptr));
        transport().write(out, prepared.m_sections, prepared.m_maxBytes, prepared.m_flags);
    }
    struct CParsed {
        std::string m_objects;
        CBinaryDocumentInfo m_info;
    };
    CParsed parseDocument(std::istream& in, binary_detail::CSession& session, const CContext& c,
                          std::optional<DocumentMode> mode) const {
        const auto expected_flags =
            binary_detail::flags(m_configuration, mode.value_or(DocumentMode::TREE), c,
                                 dynamic_property_schema() != nullptr);
        auto parsed = transport().read(in, c.m_maxGraphBytes, mode, expected_flags);
        const bool inspect_bool = !mode;
        session.decodeSections(
            parsed.m_sections, c,
            bool(parsed.m_header.m_flags & binary_detail::DYNAMIC_VOCABULARY_FLAG),
            inspect_bool ? binary_detail::SchemaReadMode::INSPECT_ONLY
                         : binary_detail::SchemaReadMode::RECONCILE_NATIVE);
        CBinaryDocumentInfo info;
        if (inspect_bool)
            info = session.info();
        const auto& offsets = parsed.m_header.m_offsets;
        std::copy_n(offsets.begin(), 3, info.m_sectionOffsets.begin());
        if (inspect_bool)
            for (std::size_t i = 3; i < offsets.size(); ++i)
                info.m_extraSectionOffsets.emplace(m_layout.m_extraNames[i - 3], offsets[i]);
        info.m_size = parsed.m_header.m_total;
        return {std::move(parsed.m_sections[2]), std::move(info)};
    }

public:
    /// Validate component boundaries, dependencies and the selected physical layout.
    explicit CCompiledBinaryFormat(CBinaryConfiguration f)
        : m_configuration(std::move(f)),
          m_values(binary_detail::value_configuration(m_configuration), StreamDocumentKind::BINARY,
                   m_configuration.usesStringDictionary() ? StreamPoolAvailability::AVAILABLE
                                                          : StreamPoolAvailability::ABSENT),
          m_layout(binary_detail::section_layout(m_configuration, m_values)),
          m_pIndex(m_configuration.m_pIndexComponent
                       ? m_configuration.m_pIndexComponent
                       : binary_detail::index_component(m_configuration.m_indices)),
          m_pCollection(m_configuration.m_pCountComponent
                            ? m_configuration.m_pCountComponent
                            : binary_detail::index_component(m_configuration.m_collectionCounts)),
          m_pFraming(m_configuration.m_pFieldComponent ? m_configuration.m_pFieldComponent
                     : m_configuration.m_framing == BinaryFieldFraming::POSITIONAL
                         ? positional_field()
                         : length_framed_field(m_pIndex)),
          m_pPropertyCollections(m_configuration.m_pCollectionComponent
                                     ? m_configuration.m_pCollectionComponent
                                     : counted_collection(m_pCollection)),
          m_pHeader(m_configuration.m_pHeaderComponent ? m_configuration.m_pHeaderComponent
                                                       : default_binary_header()) {
        binary_detail::validate(m_configuration);
        require_stream_representation(m_pHeader->representation(), StreamDocumentKind::BINARY);
        if (!m_configuration.m_magic.empty()) {
            m_headerSize = m_pHeader->extent(m_configuration.m_extraSections.size());
            if (!m_headerSize)
                throw CError("sectioned binary header requires a nonzero extent");
        }
        require_stream_representation(m_pIndex->representation(), StreamDocumentKind::BINARY);
        require_stream_representation(m_pCollection->representation(), StreamDocumentKind::BINARY);
        require_stream_representation(m_pFraming->representation(), StreamDocumentKind::BINARY);
        require_stream_representation(m_pPropertyCollections->representation(),
                                      StreamDocumentKind::BINARY);
        require_stream_boundary(m_pPropertyCollections->boundaryContract(),
                                StreamBoundaryContext::CONSECUTIVE_VALUES);
        require_stream_index_boundary(m_pIndex->boundaryContract());
        require_stream_index_boundary(m_pCollection->boundaryContract());
        require_stream_boundary(m_pFraming->boundaryContract(),
                                StreamBoundaryContext::PAYLOAD_FRAME);
        if (m_pFraming->skipping() != StreamFieldSkipping::SUPPORTED &&
            m_pFraming->skipping() != StreamFieldSkipping::UNSUPPORTED)
            throw CError("invalid field skipping capability");
        if (m_pFraming->skipping() == StreamFieldSkipping::SUPPORTED &&
            m_pFraming->boundaryContract().m_kind == StreamBoundaryKind::DELEGATED)
            throw CError("delegated field cannot advertise independent skipping");
        if (m_configuration.m_extraSections.empty() &&
            m_values.needsPool() != m_configuration.usesStringDictionary())
            throw CError("binary string section does not match component dependencies");
        if (m_configuration.m_pGraphEnvelope)
            require_stream_representation(m_configuration.m_pGraphEnvelope->representation(),
                                          StreamDocumentKind::BINARY);
        detail::check_format(format<CBinary>());
    }
    /** Structural knowledge contract of this prepared Binary configuration.
     * Assumes the reader already knows the physical format and has access to
     * the document. Facts are scoped to this document/session; this does not
     * inspect the bytes, resolve actual class identities, or guarantee native
     * reconstruction. Custom section states may declare knowledge contracts;
     * otherwise they remain opaque prerequisites.
     */
    CKnowledgePlan readerKnowledge() const {
        const auto exact = [](KnowledgeKind kind, std::string scope) {
            return CKnowledgeFact{{kind, std::move(scope)}, KnowledgeFidelity::EXACT};
        };
        const auto schema = exact(KnowledgeKind::CLASS_SCHEMA, "document classes");
        const auto keys = exact(KnowledgeKind::ORDERED_KEYS, "document classes");
        std::vector<CKnowledgeStep> steps;
        for (const auto index : m_layout.m_plan.readOrder()) {
            const auto& section = m_layout.m_plan.sections()[index];
            CKnowledgeStep step;
            step.m_id = section.m_name;
            for (const auto& dependency : section.m_readDependencies)
                step.m_requires.push_back(exact(KnowledgeKind::SECTION_STATE, dependency));
            step.m_provides.push_back(exact(KnowledgeKind::SECTION_STATE, section.m_name));
            if (section.m_name == "strings") {
                const auto strings = exact(KnowledgeKind::STRING_DICTIONARY, "document strings");
                if (m_configuration.m_externalStrings) {
                    step.m_requires.push_back(strings);
                    step.m_verifies.push_back(strings.m_key);
                } else
                    step.m_provides.push_back(strings);
            } else if (section.m_name == "classes") {
                if (m_configuration.m_schemas == BinarySchemaSource::EMBEDDED) {
                    if (m_configuration.m_externalClasses)
                        step.m_requires.push_back(schema);
                    else
                        step.m_provides.push_back(schema);
                    step.m_provides.push_back(keys);
                    const auto vocabulary =
                        exact(KnowledgeKind::DYNAMIC_VOCABULARY, "document dynamic types");
                    step.m_provides.push_back(vocabulary);
                    if (m_configuration.m_pDynamicVocabularyDigest)
                        step.m_verifies.push_back(vocabulary.m_key);
                    if (m_configuration.m_pClassDictionaryDigest)
                        step.m_verifies.push_back(schema.m_key);
                    if (m_configuration.m_pClassDescriptionDigest)
                        step.m_verifies.push_back(
                            {KnowledgeKind::CLASS_SCHEMA, "individual document classes"});
                } else {
                    step.m_identifies.push_back(
                        {KnowledgeKind::CLASS_SCHEMA, "individual document classes"});
                }
            } else if (section.m_name == "objects") {
                // Actual reconstruction starts after all section states have
                // been decoded, including unrelated custom sections.
                for (const auto& prerequisite : m_layout.m_plan.sections()) {
                    if (prerequisite.m_name != "objects" &&
                        std::find(section.m_readDependencies.begin(),
                                  section.m_readDependencies.end(),
                                  prerequisite.m_name) == section.m_readDependencies.end())
                        step.m_requires.push_back(
                            exact(KnowledgeKind::SECTION_STATE, prerequisite.m_name));
                }
                step.m_requires.push_back(schema);
                // External class descriptions contain the ordered property layout.
                if (m_configuration.m_schemas != BinarySchemaSource::EMBEDDED)
                    step.m_provides.push_back(keys);
                else
                    step.m_requires.push_back(keys);
                // A version comparison checks only the version token, not the
                // content of the class description.
                if (m_configuration.m_schemas == BinarySchemaSource::VERSIONED_EXTERNAL)
                    step.m_verifies.push_back({KnowledgeKind::CLASS_VERSION, "document classes"});
                if (m_configuration.m_schemas != BinarySchemaSource::EMBEDDED &&
                    m_configuration.m_pClassDescriptionDigest)
                    step.m_verifies.push_back(
                        {KnowledgeKind::CLASS_SCHEMA, "individual document classes"});
            }
            const auto slot = m_layout.m_slots[index];
            if (slot >= 3) {
                const auto knowledge = m_configuration.m_extraSections[slot - 3]->readerKnowledge();
                step.m_requires.insert(step.m_requires.end(), knowledge.m_requires.begin(),
                                       knowledge.m_requires.end());
                step.m_provides.insert(step.m_provides.end(), knowledge.m_provides.begin(),
                                       knowledge.m_provides.end());
                step.m_identifies = knowledge.m_identifies;
                step.m_verifies = knowledge.m_verifies;
            }
            steps.push_back(std::move(step));
        }
        return CKnowledgePlan(std::move(steps));
    }
    const CBinaryConfiguration& configuration() const noexcept {
        return m_configuration;
    }
    void writeGraph(std::ostream& out, const CObject& root, const CContext& c = {}) const {
        writeDocument(out, c, DocumentMode::GRAPH, [&](auto& body, auto& options) {
            serialization::write_graph(body, root, format<CBinary>(), options);
        });
    }
    void writeGraph(std::ostream& out, const CObjectGraph& graph, const CContext& c = {}) const {
        writeDocument(
            out, c, DocumentMode::GRAPH,
            [&](auto& body, auto& options) {
                serialization::write_graph(body, graph, format<CBinary>(), options);
            },
            graph.m_pStreamProvenance);
    }
    /// Stage one graph traversal into independently owned header and named sections.
    /// Bare profiles have no physical section directory and are not supported here.
    CBinarySectionBuffers encodeGraphSections(const CObject& root, const CContext& c = {}) const {
        if (m_configuration.m_magic.empty())
            throw CError("sectioned binary profile required");
        auto prepared = prepareDocument(c, DocumentMode::GRAPH, [&](auto& body, auto& options) {
            serialization::write_graph(body, root, format<CBinary>(), options);
        });
        return transport().stage(std::move(prepared.m_sections), prepared.m_maxBytes,
                                 prepared.m_flags);
    }
    /// Stage an owning graph, retaining its normal opaque recovery constraints.
    CBinarySectionBuffers encodeGraphSections(const CObjectGraph& graph,
                                              const CContext& c = {}) const {
        if (m_configuration.m_magic.empty())
            throw CError("sectioned binary profile required");
        auto prepared = prepareDocument(
            c, DocumentMode::GRAPH,
            [&](auto& body, auto& options) {
                serialization::write_graph(body, graph, format<CBinary>(), options);
            },
            graph.m_pStreamProvenance);
        return transport().stage(std::move(prepared.m_sections), prepared.m_maxBytes,
                                 prepared.m_flags);
    }
    /// Stage a tree into independent physical buffers with ordinary recovery provenance.
    CBinarySectionBuffers encodeTreeSections(const CObject& root, const CContext& c = {}) const {
        if (m_configuration.m_magic.empty())
            throw CError("sectioned binary profile required");
        auto prepared = prepareDocument(
            c, DocumentMode::TREE,
            [&](auto& body, auto& options) {
                serialization::write_tree(body, root, format<CBinary>(), options);
            },
            rootProvenance(root));
        return transport().stage(std::move(prepared.m_sections), prepared.m_maxBytes,
                                 prepared.m_flags);
    }
    /// Stage a forest (including an empty forest) with shared dictionaries.
    CBinarySectionBuffers encodeForestSections(std::span<const CObject* const> roots,
                                               const CContext& c = {}) const {
        if (m_configuration.m_magic.empty())
            throw CError("sectioned binary profile required");
        auto prepared = prepareDocument(
            c, DocumentMode::FOREST,
            [&](auto& body, auto& options) {
                detail::literal(
                    body, serialization::encode_tree_section(roots, format<CBinary>(), options));
            },
            forestProvenance(roots));
        return transport().stage(std::move(prepared.m_sections), prepared.m_maxBytes,
                                 prepared.m_flags);
    }
    /// Stage an authoritative native object with its class identity.
    CBinarySectionBuffers encodeObjectSections(const CObject& object,
                                               const CContext& c = {}) const {
        if (m_configuration.m_magic.empty())
            throw CError("sectioned binary profile required");
        auto prepared = prepareDocument(
            c, DocumentMode::DIRECT_OBJECT,
            [&](auto& body, auto& options) {
                options.m_pBinaryDocument->writeClass(
                    body, binary_detail::class_name(object.classInfo(), options), options);
                serialization::write_object(body, object, format<CBinary>(), options);
            },
            rootProvenance(object));
        return transport().stage(std::move(prepared.m_sections), prepared.m_maxBytes,
                                 prepared.m_flags);
    }
    /// Reassemble independent physical buffers into the original document bytes.
    /// This validates the header directory and extents, not native content.
    std::string joinSections(const CBinarySectionBuffers& buffers, const CContext& c = {}) const {
        return transport().join(buffers, c.m_maxGraphBytes);
    }
    /// Validate a host-supplied header and retrieve each bounded named section.
    /// The callback owns physical routing and must respect the requested allocation bound.
    /// This operation validates extents, not semantic data or representation flags.
    CBinarySectionBuffers loadSections(std::string header, const BinarySectionSource& source,
                                       const CContext& c = {}) const {
        return transport().load(std::move(header), source, c.m_maxGraphBytes);
    }
    /// Publish a validated physical snapshot using a trusted host transaction.
    /// No destinations are touched until the complete physical inventory is valid.
    void publishSections(const CBinarySectionBuffers& buffers,
                         CBinarySectionDestination& destination, const CContext& c = {}) const {
        transport().publish(buffers, destination, c.m_maxGraphBytes);
    }
    /// Reconstruct through the ordinary graph reader after validating physical extents.
    /// The application chooses how to retrieve each named buffer; no path is opened.
    CObjectGraph readGraphSections(const CBinarySectionBuffers& buffers,
                                   const CContext& c = {}) const {
        auto buffer = transport().input(buffers, c.m_maxGraphBytes);
        std::istream in(&buffer);
        return readGraph(in, c);
    }
    /// Read independent tree buffers using ordinary tree reconstruction.
    std::shared_ptr<CObject>
    readTreeSections(const CBinarySectionBuffers& buffers, const CContext& c = {},
                     const CClassInfo& expected = CObject::staticClassInfo()) const {
        auto buffer = transport().input(buffers, c.m_maxGraphBytes);
        std::istream in(&buffer);
        return readTree(in, c, expected);
    }
    /// Read independent forest buffers, using the exact total extent.
    memory::Vector<std::shared_ptr<CObject>>
    readForestSections(const CBinarySectionBuffers& buffers, const CContext& c = {},
                       const CClassInfo& expected = CObject::staticClassInfo()) const {
        auto buffer = transport().input(buffers, c.m_maxGraphBytes);
        std::istream in(&buffer);
        return readTreeSection(in, buffer.size(), c, expected);
    }
    /// Read independent direct-object buffers with ordinary destination rollback.
    void readObjectSections(const CBinarySectionBuffers& buffers, CObject& object,
                            const CContext& c = {}) const {
        auto buffer = transport().input(buffers, c.m_maxGraphBytes);
        std::istream in(&buffer);
        readObject(in, buffer.size(), object, c);
    }
    /// Reconstruct an owning graph with the supplied unknown-field policy.
    /// Preserved opaque graph identities are retained by the returned graph.
    CObjectGraph readGraph(std::istream& in, const CContext& input_options = {}) const {
        detail::CAssetReadScope asset_scope(input_options);
        const auto& options = asset_scope.options();
        fresh(options);
        detail::graph_context(options);
        COperation operation(*this, StreamDirection::READ, options, DocumentMode::GRAPH);
        auto& [session, c] = operation;
        requireRecoveryProfile(c);
        const auto plan = detail::graph_plan(format<CBinary>(), c);
        if (m_configuration.m_magic.empty()) {
            auto result = detail::read_graph_with_plan(in, format<CBinary>(), c, plan);
            asset_scope.commit();
            return result;
        }
        auto document = parseDocument(in, session, c, DocumentMode::GRAPH);
        if (c.unknownFields() == UnknownFieldPolicy::PRESERVE)
            session.prepareRecovery(c, binary_detail::RecoveryDocumentKind::GRAPH);
        std::istringstream body(std::move(document.m_objects));
        auto result = detail::read_graph_with_plan(body, format<CBinary>(), c, plan);
        binary_detail::require_end(body);
        result.m_pStreamProvenance = session.capturedProvenance();
        asset_scope.commit();
        return result;
    }
    CObjectGraph readGraphStrict(std::istream& in, const CContext& options = {}) const {
        return readGraph(in, detail::strict_read_options(options));
    }
    /// Encode an owning tree, rejecting graph sharing through the tree engine.
    void writeTree(std::ostream& out, const CObject& root, const CContext& c = {}) const {
        writeDocument(
            out, c, DocumentMode::TREE,
            [&](auto& body, auto& options) {
                serialization::write_tree(body, root, format<CBinary>(), options);
            },
            root.genericData() ? root.genericData()->m_pStreamProvenance : nullptr);
    }
    std::shared_ptr<CObject>
    readTree(std::istream& in, const CContext& input_options = {},
             const CClassInfo& expected = CObject::staticClassInfo()) const {
        detail::CAssetReadScope asset_scope(input_options);
        const auto& options = asset_scope.options();
        fresh(options);
        detail::graph_context(options);
        COperation operation(*this, StreamDirection::READ, options, DocumentMode::TREE);
        auto& [session, c] = operation;
        requireRecoveryProfile(c);
        if (m_configuration.m_magic.empty()) {
            auto result_ptr = serialization::read_tree(in, format<CBinary>(), c, expected);
            asset_scope.commit();
            return result_ptr;
        }
        auto document = parseDocument(in, session, c, DocumentMode::TREE);
        if (c.unknownFields() == UnknownFieldPolicy::PRESERVE)
            session.prepareRecovery(c, binary_detail::RecoveryDocumentKind::TREE);
        std::istringstream body(std::move(document.m_objects));
        auto result_ptr = serialization::read_tree(body, format<CBinary>(), c, expected);
        binary_detail::require_end(body);
        session.attachRootProvenance(*result_ptr);
        asset_scope.commit();
        return result_ptr;
    }
    std::shared_ptr<CObject>
    readTreeStrict(std::istream& in, const CContext& options = {},
                   const CClassInfo& expected = CObject::staticClassInfo()) const {
        return readTree(in, detail::strict_read_options(options), expected);
    }
    /// Encode a forest as one document with shared dictionaries. Empty forests are valid.
    std::string encodeTreeSection(std::span<const CObject* const> roots,
                                  const CContext& c = {}) const {
        std::ostringstream out;
        writeDocument(
            out, c, DocumentMode::FOREST,
            [&](auto& body, auto& options) {
                detail::literal(
                    body, serialization::encode_tree_section(roots, format<CBinary>(), options));
            },
            forestProvenance(roots));
        return std::move(out).str();
    }
    memory::Vector<std::shared_ptr<CObject>>
    readTreeSection(std::istream& in, std::size_t size, const CContext& input_options = {},
                    const CClassInfo& expected = CObject::staticClassInfo()) const {
        detail::CAssetReadScope asset_scope(input_options);
        const auto& options = asset_scope.options();
        fresh(options);
        detail::graph_context(options);
        if (size > options.m_maxGraphBytes)
            throw CError("tree section byte limit exceeded");
        COperation operation(*this, StreamDirection::READ, options, DocumentMode::FOREST);
        auto& [session, c] = operation;
        requireRecoveryProfile(c);
        if (m_configuration.m_magic.empty()) {
            auto roots = serialization::read_tree_section(in, size, format<CBinary>(), c, expected);
            asset_scope.commit();
            return roots;
        }
        detail::CLimitedInput limited(in.rdbuf(), size);
        std::istream bounded(&limited);
        auto document = parseDocument(bounded, session, c, DocumentMode::FOREST);
        if (limited.remaining())
            throw CError("configured binary section extent mismatch");
        if (c.unknownFields() == UnknownFieldPolicy::PRESERVE)
            session.prepareRecovery(c, binary_detail::RecoveryDocumentKind::TREE);
        auto body_size = document.m_objects.size();
        std::istringstream body(std::move(document.m_objects));
        auto roots =
            serialization::read_tree_section(body, body_size, format<CBinary>(), c, expected);
        for (auto& root : roots)
            session.attachRootProvenance(*root);
        asset_scope.commit();
        return roots;
    }
    memory::Vector<std::shared_ptr<CObject>>
    readTreeSectionStrict(std::istream& in, std::size_t size, const CContext& options = {},
                          const CClassInfo& expected = CObject::staticClassInfo()) const {
        return readTreeSection(in, size, detail::strict_read_options(options), expected);
    }
    /// Encode a direct native object body; external identity bindings are caller-owned.
    std::string encodeObject(const CObject& object, const CContext& c = {}) const {
        std::ostringstream out;
        writeDocument(
            out, c, DocumentMode::DIRECT_OBJECT,
            [&](auto& body, auto& options) {
                if (!m_configuration.m_magic.empty())
                    options.m_pBinaryDocument->writeClass(
                        body, binary_detail::class_name(object.classInfo(), options), options);
                serialization::write_object(body, object, format<CBinary>(), options);
            },
            rootProvenance(object));
        return std::move(out).str();
    }
    /// Restore an authoritative destination from exactly size bytes.
    /// Malformed bodies or failed assignments must not publish partial object changes.
    void readObject(std::istream& in, std::size_t size, CObject& object,
                    const CContext& input_options = {}) const {
        detail::CAssetReadScope asset_scope(input_options);
        const auto& options = asset_scope.options();
        fresh(options);
        if (size > options.m_maxGraphBytes)
            throw CError("object byte limit exceeded");
        if (object.classInfo().recoveryOnly() ||
            (object.genericData() && object.genericData()->m_unknownClassName))
            throw CError(
                "configured binary direct reconstruction requires an authoritative object class");
        CContext prepared = options;
        if (prepared.unknownFields() == UnknownFieldPolicy::PRESERVE) {
            detail::graph_context(prepared);
            requireRecoveryProfile(prepared);
        }
        COperation operation(*this, StreamDirection::READ, std::move(prepared),
                             DocumentMode::DIRECT_OBJECT);
        auto& [session, c] = operation;
        detail::CLimitedInput limited(in.rdbuf(), size);
        std::istream bounded(&limited);
        if (m_configuration.m_magic.empty()) {
            detail::read_object_checked(bounded, object, format<CBinary>(), c, [&] {
                if (limited.remaining())
                    throw CError("direct object extent mismatch");
            });
            asset_scope.commit();
            return;
        }
        auto document = parseDocument(bounded, session, c, DocumentMode::DIRECT_OBJECT);
        if (limited.remaining())
            throw CError("configured binary object extent mismatch");
        if (c.unknownFields() == UnknownFieldPolicy::PRESERVE)
            session.prepareRecovery(c, binary_detail::RecoveryDocumentKind::DIRECT_OBJECT);
        std::istringstream body(std::move(document.m_objects));
        if (session.readClass(body, c) != binary_detail::class_name(object.classInfo(), c))
            throw CError("direct binary object class mismatch");
        detail::read_object_checked(
            body, object, format<CBinary>(), c, [&] { binary_detail::require_end(body); },
            [&] { session.attachRootProvenance(object); });
        asset_scope.commit();
    }
    void readObjectStrict(std::istream& in, std::size_t size, CObject& object,
                          const CContext& options = {}) const {
        readObject(in, size, object, detail::strict_read_options(options));
    }
    /// Read section metadata and dictionaries without constructing native objects.
    /// Consumes one sectioned document; bare packed documents have no header to inspect.
    CBinaryDocumentInfo inspect(std::istream& in, const CContext& c = {}) const {
        fresh(c);
        binary_detail::CSession session(m_configuration, m_values, m_layout, *m_pIndex,
                                        *m_pCollection, *m_pFraming, StreamDirection::READ, c);
        return parseDocument(in, session, c, std::nullopt).m_info;
    }
};
inline const CCompiledBinaryFormat& default_binary_format() {
    static const CCompiledBinaryFormat value(CBinaryConfiguration::dictionary());
    return value;
}
} // namespace lo6rs::serialization
