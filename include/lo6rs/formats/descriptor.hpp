/** @file
 * @brief Type-erased physical format descriptor and extension hooks.
 */
#pragma once
#include <lo6rs/formats/sessions.hpp>
#include <typeindex>

namespace lo6rs::serialization {
/// Type-erased physical grammar contract for reflected traversal and native dispatch.
/// Required callbacks describe ordinary field/sequence framing; null optional
/// callbacks mean the format does not expose the corresponding capability.
/// Prefer format<F>() to construct and validate the descriptor.
struct CFormat {
    std::type_index type;
    std::string_view id, label;
    bool human_readable;
    void (*begin_write)(std::ostream&);
    void (*end_write)(std::ostream&);
    void (*field_write)(std::ostream&, std::string_view);
    void (*field_end_write)(std::ostream&);
    void (*begin_read)(std::istream&);
    void (*end_read)(std::istream&);
    void (*field_read)(std::istream&, std::string_view);
    void (*field_end_read)(std::istream&);
    void (*sequence_begin_write)(std::ostream&, std::size_t);
    void (*sequence_item_write)(std::ostream&);
    void (*sequence_end_write)(std::ostream&);
    std::size_t (*sequence_begin_read)(std::istream&);
    void (*sequence_item_read)(std::istream&);
    void (*sequence_end_read)(std::istream&);
    std::optional<std::string> (*next_field)(std::istream&, const CContext&){};
    CGenericValue (*read_generic)(std::istream&, const CContext&){};
    void (*write_generic)(std::ostream&, const CGenericValue&, const CContext&){};
    std::optional<CFieldHeader> (*next_field_header)(std::istream&, const CContext&){};
    void (*write_preserved_header)(std::ostream&, std::string_view, std::string_view,
                                   const CContext&){};
    bool generic_reference_scan{};
    const CNamedFieldLayoutCodec* field_layout{};
    // The candidate decoder receives the captured value alone. The format
    // decides whether any unconsumed bytes are acceptable (e.g. whitespace).
    bool (*complete_generic_value)(std::istream&){};
    bool (*sequence_has_item)(std::istream&){};
    void (*sequence_item_begin_write)(std::ostream&){};
    void (*tree_class_write)(std::ostream&, std::string_view, const CContext&){};
    std::string (*tree_class_read)(std::istream&, const CContext&){};
    void (*tree_finish_write)(std::ostream&){};
    bool named_enumerations{};
    const CInlineGraphFraming* inline_graph{};
    // Optional prefix before each collection element, after ordinary item
    // opening/indentation and before the element codec. Graph tables are not
    // property collections and do not use these hooks.
    void (*sequence_item_prefix_write)(std::ostream&, const CContext&, std::size_t){};
    void (*sequence_item_prefix_read)(std::istream&, const CContext&, std::size_t){};
    // Optional inter-root/trailing separator for a bounded tree section.
    void (*tree_section_separator_read)(std::istream&){};
    // Optional replacement for property collection opening/count framing.
    // Envelope tables and string lengths retain their own ordinary codecs.
    void (*sequence_begin_context_write)(std::ostream&, std::size_t, const CContext&){};
    std::size_t (*sequence_begin_context_read)(std::istream&, const CContext&){};
    // Optional tree-only class header replacement. Null declared class means
    // a root; nested values receive their declared native class descriptor.
    void (*tree_class_context_write)(std::ostream&, std::string_view, const CClassInfo*,
                                     const CContext&){};
    std::string (*tree_class_context_read)(std::istream&, const CClassInfo*, const CContext&){};
    // Optional construction parameters following a non-null tree class header.
    // The owned reader returns a fresh object; the embedded reader receives
    // the staged native value. All three hooks are required together.
    void (*tree_parameters_write)(std::ostream&, const CObject&, const CContext&){};
    std::unique_ptr<CObject> (*tree_construct_read)(std::istream&, const CClassInfo&,
                                                    const CContext&){};
    void (*tree_embedded_parameters_read)(std::istream&, CObject&, const CContext&){};
    // Optional tree body framing around the ordinary reflected body. The
    // synchronous continuation must be invoked exactly once on success.
    void (*tree_body_write)(std::ostream&, const CObject&, const CContext&,
                            const std::function<void()>&){};
    void (*tree_body_read)(std::istream&, CObject&, const CContext&, const std::function<void()>&){};
    // Independent staged graph envelopes exchange bounded root-first records.
    // The consumer determines physical order and class/identity representation.
    void (*graph_envelope_write)(std::ostream&, std::span<const CInlineGraphRecord>,
                                 const CContext&){};
    memory::Vector<CInlineGraphRecord> (*graph_envelope_read)(std::istream&, const CContext&){};
    std::string (*graph_allocate_identity)(const CObject&, std::size_t, const CContext&){};
    void (*graph_reference_write)(std::ostream&, std::string_view, const CContext&){};
    std::string (*graph_reference_read)(std::istream&, const CContext&){};
    // Staged graph records may prefix the reflected body with constructor
    // parameters, then wrap it with format-specific payloads.
    void (*graph_parameters_write)(std::ostream&, const CObject&, const CContext&){};
    std::unique_ptr<CObject> (*graph_construct_read)(std::istream&, const CClassInfo&,
                                                     const CContext&){};
    void (*graph_body_write)(std::ostream&, const CObject&, const CContext&,
                             const std::function<void()>&){};
    void (*graph_body_read)(std::istream&, CObject&, const CContext&,
                            const std::function<void()>&){};
    // Interleave format-specific data around each selected reflected field.
    // Unknown-field capture is separate and must delimit the entire payload.
    void (*field_payload_write)(std::ostream&, const CContext&, const std::function<void()>&){};
    void (*field_payload_read)(std::istream&, const CContext&, const std::function<void()>&){};
    // Stable key for the physical context needed to interpret opaque values.
    std::string (*opaque_context_key)(const CContext&){};
    // Trusted proof of equivalence between a complete captured value and the
    // staged candidate. A format may use the witness encoding or inspect the
    // native value directly. Without this opt-in, inference is unavailable.
    bool (*candidate_value_equivalent)(const CRuntimeValue&, std::string_view, std::string_view,
                                       const CContext&){};
};
} // namespace lo6rs::serialization
