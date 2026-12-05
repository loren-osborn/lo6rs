/** @file
 * @brief Read/write policies, limits, identity bindings and traversal context.
 */
#pragma once
#include <lo6rs/formats/sessions.hpp>
#include <lo6rs/memory/any.hpp>

namespace lo6rs::serialization {
// A small configurable textual token vocabulary. Both enclosure pairs are
// reserved by the lexer; the grammar assigns their semantic roles. Numeric
// tokens already terminate at either closing delimiter or separator.
struct CTextSyntax {
    char object_open = '{', object_close = '}';
    char collection_open = '[', collection_close = ']';
    char assignment = '=', separator = ';';
    std::string indentation = "    ";
    bool native_grammar() const noexcept {
        return object_open == '{' && object_close == '}' && collection_open == '[' &&
               collection_close == ']' && assignment == '=' && separator == ';';
    }
    void validate() const {
        const bool native_pairs = object_open == '{' && object_close == '}' &&
                                  collection_open == '[' && collection_close == ']';
        const bool exchanged_pairs = object_open == '[' && object_close == ']' &&
                                     collection_open == '{' && collection_close == '}';
        if ((!native_pairs && !exchanged_pairs) || (assignment != '=' && assignment != ':') ||
            (separator != ';' && separator != ',') || indentation.size() > 32 ||
            indentation.find_first_not_of(" \t") != std::string::npos)
            throw CError("invalid text syntax");
    }
};
/// Native relationship presented by an object codec, independent of topology.
enum class ObjectEdgeKind { BORROWED, SHARED, WEAK, EMBEDDED };
struct CObjectWriteEdge {
    const CObject* object;
    ObjectEdgeKind kind;
    // Lazy so graph and direct-object codecs need not resolve a class merely
    // to write a null reference. Tree framing may require the declared class.
    const CClassInfo& (*declared_class)();
};
/// A native pointer codec supplies its relationship and identity decoder. The
/// document representation chooses whether to decode a definition or a reference.
struct CObjectReadEdge {
    ObjectEdgeKind kind;
    const CClassInfo& (*declared_class)();
    const CFormat& (*codec_format)();
    std::string (*read_identity)(std::istream&, const CContext&);
};
/// Per-operation limits, borrowed services, schema selections and identity mappings.
/// Nested copies inherit policies and consume one depth level; graph/tree engines
/// install traversal callbacks only for the duration of their operations.
struct CContext {
    std::size_t max_string = 1u << 20;
    std::size_t max_collection = 1u << 20;
    std::size_t max_depth = 128;
    memory::UnorderedMap<const CClassInfo*, std::string> profiles;
    memory::UnorderedMap<const CObject*, std::string> object_ids;
    memory::UnorderedMap<std::string, CObject*> objects;
    memory::UnorderedMap<std::string, const CObject*> const_objects;
    std::function<std::string(const CObject&)> discover_object;
    std::function<bool(const CClassInfo&)> allow_graph_class;
    std::function<bool(std::string_view, const CClassInfo&)> allow_unknown_graph_class;
    const CClassInfo* unknown_root_base = nullptr;
    std::function<const CClassInfo*(std::string_view)> unknown_base_for;
    std::function<CObject*(std::string_view, const CClassInfo&)> resolve_object;
    std::size_t max_graph_bytes = 64u << 20;
    UnknownFieldPolicy unknown_fields = UnknownFieldPolicy::REJECT;
    UnknownFieldPolicy unknown_fallback = UnknownFieldPolicy::REJECT;
    UnknownClassPolicy unknown_classes = UnknownClassPolicy::REJECT;
    ObjectIdentityEncoding object_identity = ObjectIdentityEncoding::SEQUENTIAL;
    // Internal graph-writing constraint; nested codecs inherit it.
    bool require_original_graph_for_opaque = false;
    // Trusted application hook for a missing serialized class name on graph or tree read.
    // Register definitions explicitly; the reader repeats ordinary lookup afterward.
    std::function<void(std::string_view, const CFormat&)> load_graph_class;
    // Optional trusted policy, highest-priority candidate first. Only formats
    // with complete-value and equivalence capabilities participate; no default guesses.
    std::function<memory::Vector<std::shared_ptr<const CType>>(
        const CUnknownPropertySet&, const CUnknownProperty&, const CFormat&)>
        unknown_property_candidates;
    bool promote_unknown_properties = false;
    // A trusted, read-scoped consumer supplies original metadata values from
    // its own physical schema/metadata placement, once per inferred definition.
    // Null property denotes the unresolved class itself.
    std::function<memory::Vector<CSerializedMetadata>(const CUnknownPropertySet&,
                                                     const CUnknownProperty*, const CFormat&)>
        capture_unknown_metadata;
    // Internal read transaction: defer population finalization to the outer
    // direct object, tree or graph reader, not temporary embedded values.
    bool defer_unknown_population = false;
    // Internal synchronous write traversal. Nullopt means the representation
    // wrote the entire edge; an engaged value is an identity for the native
    // reference codec to encode (empty string denotes null).
    std::function<std::optional<std::string>(std::ostream&, CObjectWriteEdge, const CContext&)>
        write_object_edge;
    // Internal document reconstruction: return the existing shared ownership
    // block, irrespective of whether the destination observes or retains it.
    std::function<std::shared_ptr<CObject>(std::istream&, CObjectReadEdge, const CContext&)>
        read_object_edge;
    std::function<void(std::istream&, CObject&, const CContext&)> read_object_value;
    // Physical inline identity decoding also serves the opaque reference scanner.
    std::function<std::string(std::istream&, const CContext&)> read_graph_reference;
    std::function<void(std::ostream&, const CInlineGraphReference&, std::string_view, bool,
                       const CContext&)>
        write_opaque_graph_reference;
    CSerializationFieldContext field{};
    // Per bulk value budget, independent of ordinary sequence limits.
    std::size_t max_blob_bytes = 16u << 20;
    // Optional consumer-owned document state. Use a shared handle for state
    // that must survive nested Context copies; the core never interprets it.
    memory::any format_state;
    // Explicit migration of pre-canonical-name asset references. Class and
    // enum naming domains are unaffected. Never guess the old domain.
    bool legacy_resource_name_domain = false;
    // Borrowed for the duration of a configured binary document operation.
    CBinaryDocumentSession* binary_document = nullptr;
    const CStreamValueAccess* stream_values = nullptr; // synchronous borrowed document session
    const CStreamCollectionAccess* stream_collections = nullptr; // synchronous property grammar
    const CStreamGraphEnvelopeAccess* stream_graph_envelope =
        nullptr;                                    // synchronous document grammar
    const CTextSyntax* stream_text_syntax = nullptr; // synchronous lexical vocabulary

    /// Does the caller request class/field recovery (as opposed to ignoring fields)?
    bool requests_unknown_recovery() const noexcept {
        return unknown_classes == UnknownClassPolicy::PRESERVE ||
               unknown_fields == UnknownFieldPolicy::PRESERVE ||
               unknown_fields == UnknownFieldPolicy::DELEGATE;
    }
    /// External bindings are values, not shared mutable document state.
    bool has_identity_bindings() const noexcept {
        return !object_ids.empty() || !objects.empty() || !const_objects.empty();
    }
    /// A borrowed traversal service must not be used to start another graph/tree.
    bool has_traversal_services() const noexcept {
        return discover_object || resolve_object || write_object_edge || read_object_edge ||
               read_object_value || read_graph_reference || write_opaque_graph_reference;
    }
    /// Opaque read evidence can depend on these reference-resolution services.
    bool has_read_identity_context() const noexcept {
        return read_graph_reference || !objects.empty() || !const_objects.empty() || resolve_object;
    }
    /// Compiled format services are borrowed for a single synchronous document.
    bool has_representation_services() const noexcept {
        return binary_document || stream_values || stream_collections || stream_graph_envelope ||
               stream_text_syntax;
    }
    /// Enter a reflected field without consuming a structural depth level.
    CContext at_field(CSerializationFieldContext location) const {
        auto child = *this;
        child.field = location;
        return child;
    }
    /// Copy the policies for a nested value; throw Error when depth is exhausted.
    CContext nested() const {
        if (max_depth < 2)
            throw CError("serialization depth limit exceeded");
        auto child = *this;
        --child.max_depth;
        return child;
    }
    /// Enter a nested sequence element, retaining the field identity and incrementing depth.
    CContext sequence_element() const {
        auto child = nested();
        ++child.field.sequence_depth;
        return child;
    }
    void select(const CClassInfo&, std::string);
    /// Bind a borrowed mutable object under a unique, nonempty identity.
    /// Both maps are updated atomically with respect to exceptions.
    void bind(std::string id, CObject& obj) {
        bind_identity(std::move(id), obj, objects);
    }
    /// Bind a borrowed read-only object; mutable references cannot resolve to it.
    void bind(std::string id, const CObject& obj) {
        bind_identity(std::move(id), obj, const_objects);
    }

private:
    template <class Object, class Map>
    void bind_identity(std::string id, Object& obj, Map& identities) {
        if (id.empty() || objects.contains(id) || const_objects.contains(id) ||
            object_ids.contains(&obj))
            throw CError("duplicate or empty object identity");
        auto position = identities.emplace(id, &obj).first;
        try {
            object_ids.emplace(&obj, std::move(id));
        } catch (...) {
            identities.erase(position);
            throw;
        }
    }
};
} // namespace lo6rs::serialization
