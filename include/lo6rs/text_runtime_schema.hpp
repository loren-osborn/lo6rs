/** @file
 * @brief Versioned Text tree envelope with an explicit portable runtime schema.
 */
#pragma once
#include <lo6rs/configured_stream.hpp>
#include <lo6rs/schema_definitions.hpp>
#include <lo6rs/serialization/asset_context.hpp>
#include <lo6rs/stream/indented_fields.hpp>
#include <algorithm>
#include <iterator>

namespace lo6rs::serialization {
/** A fixed Text bootstrap envelope for a tree and its runtime declarations.
 * Native classes, schema type codecs, and authorized native bases still come
 * from the host. The envelope does not automatically install native classes,
 * change the selected physical plan, or claim to describe every native type.
 * Revision 1 uses decimal byte extents; the opt-in revision 2 uses line
 * indentation and explicit dedented terminators, permitting edits without
 * recalculating byte extents. Both permit concatenation.
 */
class CTextRuntimeSchemaEnvelope {
    bool m_bIndented = false;

    explicit CTextRuntimeSchemaEnvelope(bool b_indented) : m_bIndented(b_indented) {}

    std::string_view magic() const noexcept {
        return m_bIndented ? "LO6T-RUNTIME-2\n" : "LO6T-RUNTIME-1\n";
    }

    void header(std::istream& in) const {
        for (char expected : magic())
            if (detail::get(in) != expected)
                throw CError("invalid Text runtime schema envelope header");
    }
    void writePart(std::ostream& out, const CContext& c, std::string_view bytes) const {
        if (m_bIndented) {
            indented_field()->write(out, c, [&](std::ostream& field) { detail::literal(field, bytes); });
        } else {
            decimal_index()->write(out, bytes.size());
            detail::literal(out, bytes);
        }
    }
    std::string readPart(std::istream& in, const CContext& c) const {
        if (m_bIndented) {
            std::string bytes;
            indented_field()->read(in, c, [&](std::istream& field) {
                bytes.assign(std::istreambuf_iterator<char>(field), {});
            });
            return bytes;
        }
        const auto size = decimal_index()->read(in);
        return detail::sized_string_read(in, size, c.m_maxGraphBytes, std::string{});
    }
    schema::CSchemaDocument schemaPart(std::istream& in, const CContext& c) const {
        auto bytes = readPart(in, c);
        std::istringstream payload(bytes);
        schema::CSchemaDocument declaration;
        default_stream_text().readObjectStrict(payload, bytes.size(), declaration,
                                               c.nestedDocumentIsolated());
        if (declaration.m_version != 1)
            throw CError("unsupported Text runtime schema version");
        return declaration;
    }

public:
    /// Preserve the original counted framing by default.
    CTextRuntimeSchemaEnvelope() = default;
    /// Explicitly select revision 2 with editable, indented schema and tree sections.
    static CTextRuntimeSchemaEnvelope mergeFriendly() {
        return CTextRuntimeSchemaEnvelope(true);
    }
    /// Stage a complete tree and the source environment's portable runtime declarations.
    /// A source without an asset environment supplies an empty runtime schema.
    void writeTree(std::ostream& out, const CObject& root, const schema::CSchemaRegistry& codecs,
                   const CContext& options = {}) const {
        if (!out)
            throw CError("invalid Text runtime schema output");
        const auto child = options.nestedDocumentInheritingKnowledge();
        if (options.m_pAssetContext &&
            !std::ranges::equal(options.contextualClasses(), options.m_pAssetContext->classes()))
            throw CError("Text runtime schema requires published source definitions");
        const auto declarations = options.m_pAssetContext
                                ? schema::capture_runtime_schema(*options.m_pAssetContext, codecs)
                                : schema::CSchemaDocument{};
        const auto declaration = default_stream_text().encodeObject(
            declarations, options.nestedDocumentIsolated());
        auto tree = stream_detail::stage_payload(options, [&](std::ostream& payload) {
            default_stream_text().writeTree(payload, root, child);
        });
        auto document = stream_detail::stage_payload(options, [&](std::ostream& staged) {
            detail::literal(staged, magic());
            writePart(staged, options, declaration);
            if (!m_bIndented)
                detail::put(staged, '\n');
            writePart(staged, options, tree);
        });
        detail::literal(out, document);
    }
    /// Inspect and consume only the header and runtime schema, without installing it.
    schema::CSchemaDocument readSchema(std::istream& in, const CContext& c = {}) const {
        if (!in)
            throw CError("invalid Text runtime schema input");
        detail::CLimitedInput limited(in.rdbuf(), c.m_maxGraphBytes);
        std::istream bounded(&limited);
        header(bounded);
        auto result = schemaPart(bounded, c);
        if (!m_bIndented && detail::get(bounded) != '\n')
            throw CError("invalid Text runtime schema separator");
        return result;
    }
    /** Read one tree and install any supplied runtime classes in the enclosing
     * asset transaction. A nonempty schema requires host-authorized mutable
     * translated/permissive knowledge. No automatic compatibility transition.
     */
    std::shared_ptr<CObject> readTree(std::istream& in, const schema::CSchemaRegistry& codecs,
                                     std::span<const schema::CSchemaNativeBase> bases,
                                     const CContext& options = {}) const {
        if (!in)
            throw CError("invalid Text runtime schema input");
        return read_asset_document(in, options, [&](std::istream& bounded, const CContext& active) {
            auto declaration = readSchema(bounded, active);
            auto bytes = readPart(bounded, active);
            if (!declaration.m_classes.empty())
                schema::install_runtime_schema(declaration, active, codecs, bases);
            std::istringstream payload(bytes);
            auto result = default_stream_text().readTree(
                payload, active.nestedDocumentInheritingKnowledge());
            // The native Text tree finishes with whitespace; reject any other
            // trailing content within the frame, not the following envelope.
            while (detail::merge_space(payload.rdbuf()->sgetc()))
                payload.rdbuf()->sbumpc();
            if (!payload || payload.rdbuf()->sgetc() != EOF)
                throw CError("Text runtime schema tree extent mismatch");
            return result;
        });
    }
};
} // namespace lo6rs::serialization
