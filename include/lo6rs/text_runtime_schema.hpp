/** @file
 * @brief Versioned Text document envelope with an explicit portable runtime schema.
 */
#pragma once
#include <lo6rs/configured_stream.hpp>
#include <lo6rs/detail/text_class_layouts.hpp>
#include <lo6rs/detail/text_runtime_declarations.hpp>
#include <lo6rs/schema_definitions.hpp>
#include <lo6rs/serialization/asset_context.hpp>
#include <lo6rs/stream/indented_fields.hpp>
#include <algorithm>
#include <iterator>

namespace lo6rs::serialization {
/** Class layout coverage is independent of physical revision and reconstruction
 * permission. Supplementary evidence checks used known layouts when present;
 * it does not require a complete inventory or disable host-authorized recovery.
 */
enum class TextClassLayoutPolicy { EXACT, SUPPLEMENTARY };
/// Portable declaration installation timing, independent of physical framing.
enum class TextRuntimeDeclarationPolicy { EAGER, ON_DEMAND };
/// Optional writer metadata selection for the tagged revision only.
/// Independent of reader coverage, mismatch and reconstruction policies.
enum class TextSchemaEmission { ALL, DECLARATIONS_ONLY, LAYOUTS_ONLY, NONE };
/** Parsed leading schema evidence, without object construction or native
 * binding selection. An absent optional is distinct from a present empty
 * section; neither implies that required reader knowledge is available.
 */
struct CTextSchemaMetadata {
    std::optional<schema::CSchemaDocument> m_runtimeDeclarations;
    std::optional<memory::Vector<CBinaryClassLayout>> m_classLayouts;
};
/** A fixed Text bootstrap envelope for a document and its runtime declarations.
 * Native classes, schema type codecs, and authorized native bases still come
 * from the host. The envelope does not automatically install native classes,
 * change the selected physical plan, or claim to describe every native type.
 * Revision 1 uses decimal byte extents; the opt-in revision 2 uses line
 * indentation and explicit dedented terminators, permitting edits without
 * recalculating byte extents. Revision 3 additionally supplies and validates
 * selected class layouts; revision 4 extends selected semantic evidence.
 * Revision 5 additionally records known Boolean/string defaults, C-string
 * limits/defaults, and bitfield Text spellings. Revision 6 embeds only runtime
 * declarations reached by the document and their ancestors. Revision 7 uses
 * tagged, independently omittable declaration and layout sections followed by
 * a mandatory payload. All revisions permit concatenation.
 */
class CTextRuntimeSchemaEnvelope {
    enum class Revision {
        COUNTED,
        INDENTED,
        CLASS_LAYOUTS,
        EXTENDED_LAYOUTS,
        SCALAR_AND_BITFIELD,
        SELECTED_SCHEMA,
        OPTIONAL_SCHEMA
    };
    enum class Mode { TREE, GRAPH, FOREST, DIRECT_OBJECT };
    Revision m_revision = Revision::COUNTED;
    TextClassLayoutPolicy m_layoutPolicy = TextClassLayoutPolicy::EXACT;
    TextRuntimeDeclarationPolicy m_declarationPolicy = TextRuntimeDeclarationPolicy::EAGER;
    TextClassLayoutMismatchPolicy m_mismatchPolicy = TextClassLayoutMismatchPolicy::REQUIRE_MATCH;
    TextClassLayoutMismatchHandler m_mismatchHandler;
    TextSchemaEmission m_metadataEmission = TextSchemaEmission::ALL;

    bool emitDeclarations() const noexcept {
        return m_metadataEmission == TextSchemaEmission::ALL ||
               m_metadataEmission == TextSchemaEmission::DECLARATIONS_ONLY;
    }
    bool emitLayouts() const noexcept {
        return classLayouts() && (m_metadataEmission == TextSchemaEmission::ALL ||
                                  m_metadataEmission == TextSchemaEmission::LAYOUTS_ONLY);
    }

    bool supplementaryLayouts() const noexcept {
        return m_layoutPolicy == TextClassLayoutPolicy::SUPPLEMENTARY;
    }

    explicit CTextRuntimeSchemaEnvelope(Revision revision) : m_revision(revision) {}
    bool indented() const noexcept {
        return m_revision != Revision::COUNTED;
    }
    bool classLayouts() const noexcept {
        return m_revision != Revision::COUNTED && m_revision != Revision::INDENTED;
    }
    detail::TextLayoutEvidence layoutEvidence() const noexcept {
        if (m_revision == Revision::SCALAR_AND_BITFIELD || selectedSchema())
            return detail::TextLayoutEvidence::SCALAR_AND_BITFIELD;
        if (m_revision == Revision::EXTENDED_LAYOUTS)
            return detail::TextLayoutEvidence::EXTENDED;
        return detail::TextLayoutEvidence::SHAPE;
    }

    bool selectedSchema() const noexcept {
        return m_revision == Revision::SELECTED_SCHEMA || taggedSections();
    }

    bool taggedSections() const noexcept {
        return m_revision == Revision::OPTIONAL_SCHEMA;
    }

    std::string_view magic(Mode mode) const noexcept {
        // Explicit header for each mode/revision; a reader never selects a
        // revision from the incoming bytes.
        constexpr std::string_view headers[4][7] = {
            {"LO6T-RUNTIME-1\n", "LO6T-RUNTIME-2\n", "LO6T-RUNTIME-3\n", "LO6T-RUNTIME-4\n",
             "LO6T-RUNTIME-5\n", "LO6T-RUNTIME-6\n", "LO6T-RUNTIME-7\n"},
            {"LO6T-RUNTIME-GRAPH-1\n", "LO6T-RUNTIME-GRAPH-2\n", "LO6T-RUNTIME-GRAPH-3\n",
             "LO6T-RUNTIME-GRAPH-4\n", "LO6T-RUNTIME-GRAPH-5\n", "LO6T-RUNTIME-GRAPH-6\n",
             "LO6T-RUNTIME-GRAPH-7\n"},
            {"LO6T-RUNTIME-FOREST-1\n", "LO6T-RUNTIME-FOREST-2\n", "LO6T-RUNTIME-FOREST-3\n",
             "LO6T-RUNTIME-FOREST-4\n", "LO6T-RUNTIME-FOREST-5\n", "LO6T-RUNTIME-FOREST-6\n",
             "LO6T-RUNTIME-FOREST-7\n"},
            {"LO6T-RUNTIME-OBJECT-1\n", "LO6T-RUNTIME-OBJECT-2\n", "LO6T-RUNTIME-OBJECT-3\n",
             "LO6T-RUNTIME-OBJECT-4\n", "LO6T-RUNTIME-OBJECT-5\n", "LO6T-RUNTIME-OBJECT-6\n",
             "LO6T-RUNTIME-OBJECT-7\n"}};
        return headers[static_cast<std::size_t>(mode)][static_cast<std::size_t>(m_revision)];
    }

    void header(std::istream& in, Mode mode) const {
        for (char expected : magic(mode))
            if (detail::get(in) != expected)
                throw CLegacyException("invalid Text runtime schema envelope header");
    }
    static void requireTag(std::istream& in, std::string_view tag) {
        for (char expected : tag)
            if (detail::get(in) != expected)
                throw CLegacyException("invalid Text runtime schema section tag");
    }
    // Section tags have distinct initial characters. Look ahead by one byte
    // without seeking or consuming the next section when metadata is absent.
    static bool optionalTag(std::istream& in, std::string_view tag) {
        if (in.rdbuf()->sgetc() != tag.front())
            return false;
        requireTag(in, tag);
        return true;
    }
    void writePart(std::ostream& out, const CContext& c, std::string_view bytes) const {
        if (indented()) {
            indented_field()->write(out, c,
                                    [&](std::ostream& field) { detail::literal(field, bytes); });
        } else {
            decimal_index()->write(out, bytes.size());
            detail::literal(out, bytes);
        }
    }
    std::string readPart(std::istream& in, const CContext& c) const {
        if (indented()) {
            std::string bytes;
            indented_field()->read(in, c, [&](std::istream& field) {
                bytes.assign(std::istreambuf_iterator<char>(field), {});
            });
            return bytes;
        }
        const auto size = decimal_index()->read(in);
        return detail::sized_string_read(in, size, c.limits().m_maxGraphBytes, std::string{});
    }
    schema::CSchemaDocument schemaPart(std::istream& in, const CContext& c) const {
        auto bytes = readPart(in, c);
        std::istringstream payload(bytes);
        schema::CSchemaDocument declaration;
        default_stream_text().readObjectStrict(payload, bytes.size(), declaration,
                                               c.nestedDocumentIsolated());
        if (declaration.m_version != 1)
            throw CLegacyException("unsupported Text runtime schema version");
        return declaration;
    }

    template <class Write>
    void writeDocument(std::ostream& out, const schema::CSchemaRegistry& codecs,
                       const CContext& options, Mode mode, Write write) const {
        if (!out)
            throw CLegacyException("invalid Text runtime schema output");
        auto child = options.nestedDocumentInheritingKnowledge();
        if (options.knowledge().m_pAssetContext &&
            !std::ranges::equal(options.contextualClasses(),
                                options.knowledge().m_pAssetContext->classes()))
            throw CLegacyException("Text runtime schema requires published source definitions");
        detail::CTextClassLayouts layouts(child, layoutEvidence());
        const auto encode_declaration = [&] {
            const auto declarations =
                options.knowledge().m_pAssetContext
                    ? schema::detail::capture_runtime_schema_if(
                          *options.knowledge().m_pAssetContext, codecs,
                          [&](const CClassInfo& cls) {
                              return !selectedSchema() || layouts.captured(cls);
                          })
                    : schema::CSchemaDocument{};
            return default_stream_text().encodeObject(declarations,
                                                      options.nestedDocumentIsolated());
        };
        // Legacy revisions keep their complete source declaration prelude.
        // Revision 6 derives the selection during the existing object traversal.
        if (selectedSchema() && emitDeclarations())
            (void)schema::CSchemaDocument::GetStaticClassInfo();
        auto declaration =
            !selectedSchema() && emitDeclarations() ? encode_declaration() : std::string{};
        if (emitLayouts())
            detail::context_execution(child).m_observeObjectLayout = [&](const CObject& object,
                                                                         const CContext& c) {
                if (supplementaryLayouts())
                    layouts.captureSupplementary(object, c);
                else
                    layouts.capture(object, c);
            };
        else if (selectedSchema() && emitDeclarations())
            detail::context_execution(child).m_observeObjectLayout = [&](const CObject& object,
                                                                         const CContext& c) {
                layouts.captureIdentity(object, c);
            };
        auto body = stream_detail::stage_payload(
            options, [&](std::ostream& payload) { write(payload, child); });
        if (selectedSchema() && emitDeclarations())
            declaration = encode_declaration();
        auto document = stream_detail::stage_payload(options, [&](std::ostream& staged) {
            detail::literal(staged, magic(mode));
            if (emitDeclarations()) {
                if (taggedSections())
                    detail::literal(staged, "schema\n");
                writePart(staged, options, declaration);
                if (!indented())
                    detail::put(staged, '\n');
            }
            if (emitLayouts()) {
                if (taggedSections())
                    detail::literal(staged, "layouts\n");
                const CStoredClassDictionaryCodec codec(decimal_index(), quoted_string());
                writePart(staged, options, codec.encode(layouts.entries(), options));
            }
            if (taggedSections())
                detail::literal(staged, "payload\n");
            writePart(staged, options, body);
        });
        detail::literal(out, document);
    }
    std::optional<schema::CSchemaDocument> inspectSchema(std::istream& in, const CContext& c,
                                                         Mode mode) const {
        if (!in)
            throw CLegacyException("invalid Text runtime schema input");
        detail::CLimitedInput limited(in.rdbuf(), c.limits().m_maxGraphBytes);
        std::istream bounded(&limited);
        header(bounded, mode);
        if (taggedSections() && !optionalTag(bounded, "schema\n"))
            return std::nullopt;
        auto result = schemaPart(bounded, c);
        if (!indented() && detail::get(bounded) != '\n')
            throw CLegacyException("invalid Text runtime schema separator");
        return result;
    }
    schema::CSchemaDocument inspect(std::istream& in, const CContext& c, Mode mode) const {
        auto result = inspectSchema(in, c, mode);
        return result ? std::move(*result) : schema::CSchemaDocument{};
    }
    std::optional<memory::Vector<CBinaryClassLayout>> inspectLayouts(std::istream& in,
                                                                     const CContext& c) const {
        if (!classLayouts() || !in)
            throw CLegacyException("Text class layout section not selected or invalid input");
        detail::CLimitedInput limited(in.rdbuf(), c.limits().m_maxGraphBytes);
        std::istream bounded(&limited);
        if (taggedSections() && !optionalTag(bounded, "layouts\n"))
            return std::nullopt;
        auto bytes = readPart(bounded, c);
        return CStoredClassDictionaryCodec(decimal_index(), quoted_string()).decode(bytes, c);
    }
    CTextSchemaMetadata inspectMetadata(std::istream& in, const CContext& c, Mode mode) const {
        if (!in)
            throw CLegacyException("invalid Text runtime schema input");
        // One aggregate limit for the whole prelude, including the payload tag.
        detail::CLimitedInput limited(in.rdbuf(), c.limits().m_maxGraphBytes);
        std::istream bounded(&limited);
        CTextSchemaMetadata result;
        result.m_runtimeDeclarations = inspectSchema(bounded, c, mode);
        if (classLayouts())
            result.m_classLayouts = inspectLayouts(bounded, c);
        if (taggedSections())
            requireTag(bounded, "payload\n");
        return result;
    }
    static void requirePayloadEnd(std::istream& payload) {
        // Reject trailing non-whitespace within this frame, not the following envelope.
        while (detail::merge_space(payload.rdbuf()->sgetc()))
            payload.rdbuf()->sbumpc();
        if (!payload || payload.rdbuf()->sgetc() != EOF)
            throw CLegacyException("Text runtime schema payload extent mismatch");
    }
    // Direct bodies lack their own root type header. Bind the explicit class
    // name to the caller-owned destination rather than constructing a new root.
    static std::string_view directClass(const CObject& object, const CContext& c) {
        const auto& cls = object.GetClassInfo();
        const std::string_view name = detail::graph_class_name(cls, c).m_human;
        if (cls.recoveryOnly() ||
            (object.genericData() && object.genericData()->m_unknownClassName) || name.empty() ||
            name.size() > c.limits().m_maxString ||
            detail::graph_class(name, format<CText>(), c) != &cls ||
            (c.policy().m_allowGraphClass && !c.policy().m_allowGraphClass(cls)))
            throw CLegacyException("unregistered or rejected direct Text object class");
        return name;
    }
    template <class Read>
    auto readDocument(std::istream& in, const schema::CSchemaRegistry& codecs,
                      std::span<const schema::CSchemaNativeBase> bases, const CContext& options,
                      Mode mode, Read read) const {
        if (!in)
            throw CLegacyException("invalid Text runtime schema input");
        return read_asset_document(in, options, [&](std::istream& bounded, const CContext& active) {
            auto metadata = inspectMetadata(bounded, active, mode);
            auto& declaration = metadata.m_runtimeDeclarations;
            auto bytes = readPart(bounded, active);
            std::optional<detail::CTextRuntimeDeclarations> pending;
            if (declaration && !declaration->m_classes.empty()) {
                if (m_declarationPolicy == TextRuntimeDeclarationPolicy::ON_DEMAND)
                    pending.emplace(*declaration, codecs, active, bases);
                else
                    schema::install_runtime_schema(*declaration, active, codecs, bases);
            }
            std::istringstream payload(bytes);
            auto child = active.nestedDocumentInheritingKnowledge();
            if (pending)
                child.policy().m_loadGraphClass = [&, load = child.policy().m_loadGraphClass](
                                                      std::string_view name, const CFormat& f) {
                    if (load)
                        load(name, f);
                    if (!detail::graph_class(name, f, child))
                        pending->tryInstall(name);
                };
            detail::CTextClassLayouts inventory(
                std::move(metadata.m_classLayouts).value_or(memory::Vector<CBinaryClassLayout>{}),
                child, layoutEvidence(), m_mismatchPolicy, m_mismatchHandler);
            if (classLayouts() && supplementaryLayouts()) {
                // Preserve the host's unknown-class authorization contract. Our
                // added known-class checker is not a host allowlist.
                auto allow = child.policy().m_allowGraphClass;
                auto allow_unknown = child.policy().m_allowUnknownGraphClass;
                child.policy().m_allowUnknownGraphClass =
                    [allow, allow_unknown](std::string_view name, const CClassInfo& base) {
                        return (!allow || allow_unknown) &&
                               (!allow_unknown || allow_unknown(name, base));
                    };
                child.policy().m_allowGraphClass = [&, allow](const CClassInfo& cls) {
                    if (allow && !allow(cls))
                        return false;
                    inventory.verifySupplementary(cls, child);
                    return true;
                };
                detail::context_execution(child).m_observeObjectLayout = [&](const CObject& object,
                                                                             const CContext& c) {
                    inventory.verifySupplementary(object, c);
                };
            } else if (classLayouts()) {
                inventory.verifyAll(child);
                child.policy().m_allowGraphClass =
                    [&, allow = child.policy().m_allowGraphClass](const CClassInfo& cls) {
                        inventory.verify(cls, child);
                        return !allow || allow(cls);
                    };
                child.policy().m_allowUnknownGraphClass = [](std::string_view, const CClassInfo&) {
                    return false;
                };
                // Graph embedded objects do not pass through node authorization.
                detail::context_execution(child).m_observeObjectLayout = [&](const CObject& object,
                                                                             const CContext& c) {
                    inventory.verify(object.GetClassInfo(), c);
                };
            }
            auto result = read(payload, bytes.size(), child);
            requirePayloadEnd(payload);
            return result;
        });
    }

public:
    /// Preserve the original counted framing by default.
    CTextRuntimeSchemaEnvelope() = default;
    /// Explicitly select revision 2 with editable, indented schema and payload sections.
    static CTextRuntimeSchemaEnvelope mergeFriendly() {
        return CTextRuntimeSchemaEnvelope(Revision::INDENTED);
    }
    /// Select revision 3: indented declarations, selected class layouts, and payload.
    /// Supplied shapes must match the host-selected native/runtime layouts exactly.
    static CTextRuntimeSchemaEnvelope withClassLayouts() {
        return CTextRuntimeSchemaEnvelope(Revision::CLASS_LAYOUTS);
    }
    /// Select revision 4: additionally verify known numeric constraints/defaults
    /// and paired enumeration spellings/defaults, recursively through types.
    /// This remains selected evidence, not complete semantic equivalence.
    static CTextRuntimeSchemaEnvelope withExtendedClassLayouts() {
        return CTextRuntimeSchemaEnvelope(Revision::EXTENDED_LAYOUTS);
    }
    /// Select revision 5: revision 4 evidence plus known Boolean/string defaults,
    /// C-string byte limits/defaults and paired bitfield member spellings.
    static CTextRuntimeSchemaEnvelope withScalarAndBitfieldLayouts() {
        return CTextRuntimeSchemaEnvelope(Revision::SCALAR_AND_BITFIELD);
    }
    /// Select revision 6: embed revision 5 class layouts and only the portable
    /// runtime declarations of encountered object classes and their ancestors.
    /// Native bindings and custom codec prerequisites remain host knowledge.
    static CTextRuntimeSchemaEnvelope withSelectedSchema() {
        return CTextRuntimeSchemaEnvelope(Revision::SELECTED_SCHEMA);
    }
    /// Select revision 7: tagged optional schema/layout sections in fixed order
    /// before the mandatory payload. Writers include both metadata sections by default.
    /// Missing layout entries are accepted only under supplementary coverage
    /// (or when no corresponding class is needed); no decoding knowledge is assumed.
    static CTextRuntimeSchemaEnvelope withOptionalSchemaSections() {
        return CTextRuntimeSchemaEnvelope(Revision::OPTIONAL_SCHEMA);
    }
    /** Return a copy selecting which optional metadata sections to emit.
     * Only revision 7 supports this policy. Omitted sections are not computed;
     * portable declaration selection still includes encountered ancestors.
     * Reader policies are unchanged: an exact reader may reject omitted layout
     * evidence, and the host must supply indispensable decoding knowledge.
     */
    CTextRuntimeSchemaEnvelope withMetadataEmission(TextSchemaEmission emission) const {
        if (!taggedSections() ||
            (emission != TextSchemaEmission::ALL &&
             emission != TextSchemaEmission::DECLARATIONS_ONLY &&
             emission != TextSchemaEmission::LAYOUTS_ONLY && emission != TextSchemaEmission::NONE))
            throw CLegacyException("invalid Text metadata emission policy");
        auto result = *this;
        result.m_metadataEmission = emission;
        return result;
    }
    /** Return a copy with explicitly selected class layout coverage. Revisions
     * 3--7 retain their selected physical framing. Supplementary coverage allows
     * missing/unused layout entries but rejects conflicts for selected known
     * classes unless a separate mismatch policy resolves them. Unknown named
     * classes may be recovered only under the host's
     * existing policy; their native bases, not placeholders, supply evidence.
     * Revisions 3--6 require the framed metadata sections; revision 7 permits omission.
     */
    CTextRuntimeSchemaEnvelope withClassLayoutPolicy(TextClassLayoutPolicy policy) const {
        if (!classLayouts() ||
            (policy != TextClassLayoutPolicy::EXACT &&
             policy != TextClassLayoutPolicy::SUPPLEMENTARY) ||
            (policy == TextClassLayoutPolicy::EXACT &&
             m_declarationPolicy == TextRuntimeDeclarationPolicy::ON_DEMAND))
            throw CLegacyException("invalid Text class layout policy");
        auto result = *this;
        result.m_layoutPolicy = policy;
        return result;
    }
    /** Select a trusted synchronous mismatch handler for known class layouts.
     * Called only for conflicting unshimmed layouts under REQUIRE_MATCH.
     * Select a contextual profile for the reported class through the active
     * context, then return RECHECK to verify it; ACCEPT waives only the layout
     * comparison for an unshimmed class, and REJECT fails the read. A selected
     * shim (including an inherited shim) requires matching supplied evidence.
     * Do not change other classes or retain borrowed evidence. The handler cannot change physical
     * framing, class authorization, native bindings or the host's compatibility ceiling. Context
     * changes commit only with the complete document; external callback effects are the
     * application's responsibility.
     */
    CTextRuntimeSchemaEnvelope
    withClassLayoutMismatchHandler(TextClassLayoutMismatchHandler handler) const {
        if (!classLayouts())
            throw CLegacyException("Text class layout section not selected");
        auto result = *this;
        result.m_mismatchHandler = std::move(handler);
        return result;
    }
    /** Select whether layout conflicts require resolution. ALLOW_MISMATCH
     * bypasses notification for unshimmed classes, not class/field decoding,
     * selected shim matching or inventory coverage.
     * The default preserves exact comparison and rejects unresolved conflicts.
     */
    CTextRuntimeSchemaEnvelope
    withClassLayoutMismatchPolicy(TextClassLayoutMismatchPolicy policy) const {
        if (!classLayouts() || (policy != TextClassLayoutMismatchPolicy::REQUIRE_MATCH &&
                                policy != TextClassLayoutMismatchPolicy::ALLOW_MISMATCH))
            throw CLegacyException("invalid Text class layout mismatch policy");
        auto result = *this;
        result.m_mismatchPolicy = policy;
        return result;
    }
    /** Select eager installation (legacy) or consult the portable declarations
     * only for missing named classes. On-demand installation requires
     * supplementary layout coverage when a layout inventory is present.
     * Unavailable declarations fall back to the host's reconstruction policy;
     * invalid selected definitions and incompatible installed ancestors fail.
     */
    CTextRuntimeSchemaEnvelope
    withRuntimeDeclarationPolicy(TextRuntimeDeclarationPolicy policy) const {
        if ((policy != TextRuntimeDeclarationPolicy::EAGER &&
             policy != TextRuntimeDeclarationPolicy::ON_DEMAND) ||
            (policy == TextRuntimeDeclarationPolicy::ON_DEMAND && classLayouts() &&
             !supplementaryLayouts()))
            throw CLegacyException("invalid Text runtime declaration policy");
        auto result = *this;
        result.m_declarationPolicy = policy;
        return result;
    }
    /// Inspect the class layout section immediately following the mode-specific
    /// schema inspection. No class is installed or native binding selected.
    memory::Vector<CBinaryClassLayout> readClassLayouts(std::istream& in,
                                                        const CContext& c = {}) const {
        auto result = inspectLayouts(in, c);
        return result ? std::move(*result) : memory::Vector<CBinaryClassLayout>{};
    }
    /// Stage a complete tree and the source environment's portable runtime declarations.
    /// A source without an asset environment supplies an empty runtime schema.
    void writeTree(std::ostream& out, const CObject& root, const schema::CSchemaRegistry& codecs,
                   const CContext& options = {}) const {
        writeDocument(out, codecs, options, Mode::TREE,
                      [&](std::ostream& payload, const CContext& child) {
                          default_stream_text().writeTree(payload, root, child);
                      });
    }
    /// Stage a graph with fresh identities and portable runtime declarations.
    void writeGraph(std::ostream& out, const CObject& root, const schema::CSchemaRegistry& codecs,
                    const CContext& options = {}) const {
        writeDocument(out, codecs, options, Mode::GRAPH,
                      [&](std::ostream& payload, const CContext& child) {
                          default_stream_text().writeGraph(payload, root, child);
                      });
    }
    /// Re-export a reconstructed graph with its retained identities.
    void writeGraph(std::ostream& out, const CObjectGraph& graph,
                    const schema::CSchemaRegistry& codecs, const CContext& options = {}) const {
        writeDocument(out, codecs, options, Mode::GRAPH,
                      [&](std::ostream& payload, const CContext& child) {
                          default_stream_text().writeGraph(payload, graph, child);
                      });
    }
    /// Stage an ordered forest with a shared traversal budget. An empty forest is valid.
    void writeForest(std::ostream& out, std::span<const CObject* const> roots,
                     const schema::CSchemaRegistry& codecs, const CContext& options = {}) const {
        writeDocument(
            out, codecs, options, Mode::FOREST, [&](std::ostream& payload, const CContext& child) {
                detail::literal(payload, default_stream_text().encodeTreeSection(roots, child));
            });
    }
    /// Stage a class-identified direct object body for an authoritative destination.
    void writeObject(std::ostream& out, const CObject& object,
                     const schema::CSchemaRegistry& codecs, const CContext& options = {}) const {
        writeDocument(out, codecs, options, Mode::DIRECT_OBJECT,
                      [&](std::ostream& payload, const CContext& child) {
                          quoted_string()->write(payload, directClass(object, child), child, {});
                          detail::literal(payload,
                                          default_stream_text().encodeObject(object, child));
                      });
    }
    /// Inspect and consume only the tree header and runtime schema, without installing it.
    schema::CSchemaDocument readSchema(std::istream& in, const CContext& c = {}) const {
        return inspect(in, c, Mode::TREE);
    }
    /// Inspect and consume only the graph header and runtime schema, without installing it.
    schema::CSchemaDocument readGraphSchema(std::istream& in, const CContext& c = {}) const {
        return inspect(in, c, Mode::GRAPH);
    }
    /// Inspect only the forest header and portable declarations.
    schema::CSchemaDocument readForestSchema(std::istream& in, const CContext& c = {}) const {
        return inspect(in, c, Mode::FOREST);
    }
    /// Inspect only the direct-object header and portable declarations.
    schema::CSchemaDocument readObjectSchema(std::istream& in, const CContext& c = {}) const {
        return inspect(in, c, Mode::DIRECT_OBJECT);
    }
    /** Inspect the entire tree prelude, preserving absent versus empty metadata.
     * Consume through the required payload tag (revision 7), leaving the payload
     * frame untouched. Do not install definitions, compare native layouts, call
     * compatibility handlers or validate the payload. The aggregate byte budget
     * includes the magic and all consumed metadata; no seeking is required.
     */
    CTextSchemaMetadata inspectTreeMetadata(std::istream& in, const CContext& c = {}) const {
        return inspectMetadata(in, c, Mode::TREE);
    }
    /// Inspect the graph prelude with the same contract as inspectTreeMetadata().
    CTextSchemaMetadata inspectGraphMetadata(std::istream& in, const CContext& c = {}) const {
        return inspectMetadata(in, c, Mode::GRAPH);
    }
    /// Inspect the forest prelude with the same contract as inspectTreeMetadata().
    CTextSchemaMetadata inspectForestMetadata(std::istream& in, const CContext& c = {}) const {
        return inspectMetadata(in, c, Mode::FOREST);
    }
    /// Inspect the direct-object prelude with the same contract as inspectTreeMetadata().
    CTextSchemaMetadata inspectObjectMetadata(std::istream& in, const CContext& c = {}) const {
        return inspectMetadata(in, c, Mode::DIRECT_OBJECT);
    }
    /** Read one tree and consult supplied runtime classes in the enclosing
     * asset transaction according to the selected declaration policy. Actual
     * installation requires host-authorized mutable translated/permissive
     * knowledge. No automatic compatibility transition.
     */
    std::shared_ptr<CObject> readTree(std::istream& in, const schema::CSchemaRegistry& codecs,
                                      std::span<const schema::CSchemaNativeBase> bases,
                                      const CContext& options = {}) const {
        return readDocument(in, codecs, bases, options, Mode::TREE,
                            [](std::istream& payload, std::size_t, const CContext& child) {
                                return default_stream_text().readTree(payload, child);
                            });
    }
    /// Read one graph with the same transactional installation contract as readTree().
    /// The graph mode and envelope revision must be selected before reading.
    CObjectGraph readGraph(std::istream& in, const schema::CSchemaRegistry& codecs,
                           std::span<const schema::CSchemaNativeBase> bases,
                           const CContext& options = {}) const {
        return readDocument(in, codecs, bases, options, Mode::GRAPH,
                            [](std::istream& payload, std::size_t, const CContext& child) {
                                return default_stream_text().readGraph(payload, child);
                            });
    }
    /// Read an entire ordered forest in one asset transaction, including empty forests.
    memory::Vector<std::shared_ptr<CObject>>
    readForest(std::istream& in, const schema::CSchemaRegistry& codecs,
               std::span<const schema::CSchemaNativeBase> bases,
               const CContext& options = {}) const {
        return readDocument(in, codecs, bases, options, Mode::FOREST,
                            [](std::istream& payload, std::size_t size, const CContext& child) {
                                return default_stream_text().readTreeSection(payload, size, child);
                            });
    }
    /// Restore an existing authoritative object, checking the exact class and
    /// complete body extent before native publication. As with other inherited
    /// transactions, a caller must not expose changes before outer success.
    void readObject(std::istream& in, CObject& object, const schema::CSchemaRegistry& codecs,
                    std::span<const schema::CSchemaNativeBase> bases,
                    const CContext& options = {}) const {
        (void)readDocument(in, codecs, bases, options, Mode::DIRECT_OBJECT,
                           [&](std::istringstream& payload, std::size_t, const CContext& child) {
                               const auto name = quoted_string()->read(payload, child, {});
                               if (name != directClass(object, child))
                                   throw CLegacyException("direct Text object class mismatch");
                               // The entire outer frame is already staged in a string buffer.
                               // Its remaining extent is exact; no seek on the caller stream.
                               const auto size =
                                   static_cast<std::size_t>(payload.rdbuf()->in_avail());
                               default_stream_text().readObject(payload, size, object, child);
                               return true;
                           });
    }
};
} // namespace lo6rs::serialization
