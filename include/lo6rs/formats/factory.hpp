/** @file
 * @brief Compile-time validation and construction of type-erased format descriptors.
 */
#pragma once
#include <lo6rs/formats/value_codecs.hpp>
#include <lo6rs/formats/descriptor.hpp>

namespace lo6rs::serialization {
/// Return the program-lifetime descriptor for a native format policy.
/// Paired and dependent extension hooks are checked at compile time.
/// Inherited Text preservation hooks are enabled only for compatible grammars.
/// @tparam F Static native format policy with the required framing operations.
template <class F> const CFormat& format() {
    static const CFormat descriptor = [] {
        CFormat result{typeid(F),
                      F::id,
                      F::label,
                      F::human_readable,
                      F::begin_write,
                      F::end_write,
                      F::field_write,
                      F::field_end_write,
                      F::begin_read,
                      F::end_read,
                      F::field_read,
                      F::field_end_read,
                      F::sequence_begin_write,
                      F::sequence_item_write,
                      F::sequence_end_write,
                      F::sequence_begin_read,
                      F::sequence_item_read,
                      F::sequence_end_read};
        if constexpr (requires {
                          &F::next_field;
                          &F::read_generic;
                          &F::write_generic;
                      }) {
            result.next_field = &F::next_field;
            result.read_generic = &F::read_generic;
            result.write_generic = &F::write_generic;
        }
        if constexpr (requires {
                          &F::next_field;
                          &F::next_field_header;
                          &F::write_preserved_header;
                      }) {
            // A derived format that overrides field parsing but inherits LegacyText's
            // optional lexical hook must not silently bypass its custom parser.
            if constexpr (&F::next_field_header != &CLegacyText::next_field_header ||
                          &F::next_field == &CLegacyText::next_field) {
                result.next_field_header = &F::next_field_header;
                result.write_preserved_header = &F::write_preserved_header;
            }
        }
        if constexpr (requires {
                          F::layoutCodec();
                          &F::next_field_header;
                          &F::next_field;
                      }) {
            // Inherited layout hooks must not replace a custom framing grammar.
            constexpr auto same_layout_grammar = []<class Base>() {
                return &F::begin_write == &Base::begin_write && &F::end_write == &Base::end_write &&
                       &F::field_write == &Base::field_write &&
                       &F::field_end_write == &Base::field_end_write &&
                       &F::begin_read == &Base::begin_read && &F::end_read == &Base::end_read &&
                       &F::field_read == &Base::field_read &&
                       &F::field_end_read == &Base::field_end_read &&
                       &F::next_field == &Base::next_field &&
                       &F::next_field_header == &Base::next_field_header;
            };
            if constexpr ((&F::layoutCodec != &CLegacyText::layoutCodec &&
                           &F::layoutCodec != &CText::layoutCodec) ||
                          (&F::layoutCodec == &CLegacyText::layoutCodec &&
                           same_layout_grammar.template operator()<CLegacyText>()) ||
                          (&F::layoutCodec == &CText::layoutCodec &&
                           same_layout_grammar.template operator()<CText>()))
                result.m_pFieldLayout = &F::layoutCodec();
        }
        if constexpr (requires {
                          &F::complete_generic_value;
                          &F::read_generic;
                      }) {
            // Do not automatically apply LegacyText's end rules to another grammar.
            if constexpr (&F::complete_generic_value != &CLegacyText::complete_generic_value ||
                          &F::read_generic == &CLegacyText::read_generic)
                result.complete_generic_value = &F::complete_generic_value;
        }
        if constexpr (requires { F::generic_reference_scan; })
            result.generic_reference_scan = F::generic_reference_scan;
        if constexpr (requires { &F::sequence_has_item; })
            result.sequence_has_item = &F::sequence_has_item;
        if constexpr (requires { &F::sequence_item_begin_write; })
            result.sequence_item_begin_write = &F::sequence_item_begin_write;
        if constexpr (requires(std::ostream& s, const CContext& c, std::size_t i) {
                          F::sequence_item_prefix_write(s, c, i);
                      })
            result.m_pSequenceItemPrefixWrite = [](std::ostream& s, const CContext& c,
                                                   std::size_t i) {
                F::sequence_item_prefix_write(s, c, i);
            };
        if constexpr (requires(std::istream& s, const CContext& c, std::size_t i) {
                          F::sequence_item_prefix_read(s, c, i);
                      })
            result.m_pSequenceItemPrefixRead = [](std::istream& s, const CContext& c,
                                                  std::size_t i) {
                F::sequence_item_prefix_read(s, c, i);
            };
        constexpr bool contextual_begin_write =
            requires(std::ostream& s, std::size_t n, const CContext& c) {
                F::sequence_begin_context_write(s, n, c);
            };
        constexpr bool contextual_begin_read = requires(std::istream& s, const CContext& c) {
            { F::sequence_begin_context_read(s, c) } -> std::convertible_to<std::size_t>;
        };
        static_assert(contextual_begin_write == contextual_begin_read,
                      "contextual sequence opening requires paired read/write hooks");
        if constexpr (contextual_begin_write && contextual_begin_read) {
            result.m_pSequenceBeginContextWrite = [](std::ostream& s, std::size_t n,
                                                     const CContext& c) {
                F::sequence_begin_context_write(s, n, c);
            };
            result.m_pSequenceBeginContextRead = [](std::istream& s,
                                                    const CContext& c) -> std::size_t {
                return F::sequence_begin_context_read(s, c);
            };
        }
        constexpr bool contextual_class_write =
            requires(std::ostream& s, std::string_view name, const CClassInfo* pBase,
                     const CContext& c) { F::tree_class_context_write(s, name, pBase, c); };
        constexpr bool contextual_class_read =
            requires(std::istream& s, const CClassInfo* pBase, const CContext& c) {
                { F::tree_class_context_read(s, pBase, c) } -> std::convertible_to<std::string>;
            };
        static_assert(contextual_class_write == contextual_class_read,
                      "contextual tree class headers require paired read/write hooks");
        if constexpr (contextual_class_write && contextual_class_read) {
            result.m_pTreeClassContextWrite = [](std::ostream& s, std::string_view name,
                                                 const CClassInfo* pBase, const CContext& c) {
                F::tree_class_context_write(s, name, pBase, c);
            };
            result.m_pTreeClassContextRead = [](std::istream& s, const CClassInfo* pBase,
                                                const CContext& c) -> std::string {
                return F::tree_class_context_read(s, pBase, c);
            };
        }
        constexpr bool parameters_write = requires { &F::tree_parameters_write; };
        constexpr bool construct_read = requires { &F::tree_construct_read; };
        constexpr bool embedded_read = requires { &F::tree_embedded_parameters_read; };
        static_assert(parameters_write == construct_read && construct_read == embedded_read,
                      "tree construction parameters require all three hooks");
        if constexpr (parameters_write && construct_read && embedded_read) {
            result.m_pTreeParametersWrite = &F::tree_parameters_write;
            result.m_pTreeConstructRead = &F::tree_construct_read;
            result.m_pTreeEmbeddedParametersRead = &F::tree_embedded_parameters_read;
        }
        constexpr bool body_write = requires { &F::tree_body_write; };
        constexpr bool body_read = requires { &F::tree_body_read; };
        static_assert(body_write == body_read, "tree body framing requires paired hooks");
        if constexpr (body_write && body_read) {
            result.m_pTreeBodyWrite = &F::tree_body_write;
            result.m_pTreeBodyRead = &F::tree_body_read;
        }
        if constexpr (requires {
                          &F::tree_class_write;
                          &F::tree_class_read;
                      }) {
            result.tree_class_write = &F::tree_class_write;
            result.tree_class_read = &F::tree_class_read;
        } else if constexpr (requires { F::self_describing_tree; }) {
            if constexpr (F::self_describing_tree) {
                result.tree_class_write = [](std::ostream& out, std::string_view name,
                                             const CContext& c) {
                    CCodec<std::string, F>::write(out, std::string(name), c);
                };
                result.tree_class_read = [](std::istream& in, const CContext& c) {
                    return CCodec<std::string, F>::read(in, c);
                };
            }
        }
        if constexpr (requires { &F::tree_finish_write; })
            result.tree_finish_write = &F::tree_finish_write;
        if constexpr (requires { &F::tree_section_separator_read; })
            result.tree_section_separator_read = &F::tree_section_separator_read;
        if constexpr (requires { F::named_enumerations; })
            result.named_enumerations = F::named_enumerations;
        if constexpr (requires { F::inlineGraphCodec(); })
            result.m_pInlineGraph = &F::inlineGraphCodec();
        constexpr bool envelope_write = requires { &F::graph_envelope_write; };
        constexpr bool envelope_read = requires { &F::graph_envelope_read; };
        constexpr bool reference_write = requires { &F::graph_reference_write; };
        constexpr bool reference_read = requires { &F::graph_reference_read; };
        constexpr bool identity_allocate = requires { &F::graph_allocate_identity; };
        static_assert(envelope_write == envelope_read, "graph envelope requires paired hooks");
        static_assert(reference_write == reference_read, "graph references require paired hooks");
        static_assert(envelope_write || (!reference_write && !identity_allocate),
                      "custom graph identities require an independent envelope");
        if constexpr (envelope_write && envelope_read) {
            result.m_pGraphEnvelopeWrite = &F::graph_envelope_write;
            result.m_pGraphEnvelopeRead = &F::graph_envelope_read;
            result.m_pInlineGraph = nullptr;
        }
        if constexpr (identity_allocate)
            result.m_pGraphAllocateIdentity = &F::graph_allocate_identity;
        if constexpr (reference_write && reference_read) {
            result.m_pGraphReferenceWrite = &F::graph_reference_write;
            result.m_pGraphReferenceRead = &F::graph_reference_read;
        }
        constexpr bool graph_parameters_write = requires { &F::graph_parameters_write; };
        constexpr bool graph_construct_read = requires { &F::graph_construct_read; };
        constexpr bool graph_body_write = requires { &F::graph_body_write; };
        constexpr bool graph_body_read = requires { &F::graph_body_read; };
        static_assert(graph_parameters_write == graph_construct_read,
                      "graph construction parameters require paired hooks");
        static_assert(graph_body_write == graph_body_read,
                      "graph body framing requires paired hooks");
        static_assert(envelope_write || (!graph_parameters_write && !graph_body_write),
                      "custom graph construction and bodies require a staged envelope");
        if constexpr (graph_parameters_write && graph_construct_read) {
            result.m_pGraphParametersWrite = &F::graph_parameters_write;
            result.m_pGraphConstructRead = &F::graph_construct_read;
        }
        if constexpr (graph_body_write && graph_body_read) {
            result.m_pGraphBodyWrite = &F::graph_body_write;
            result.m_pGraphBodyRead = &F::graph_body_read;
        }
        constexpr bool field_payload_write = requires { &F::field_payload_write; };
        constexpr bool field_payload_read = requires { &F::field_payload_read; };
        static_assert(field_payload_write == field_payload_read,
                      "field payload framing requires paired hooks");
        if constexpr (field_payload_write && field_payload_read) {
            if constexpr (requires { F::generic_reference_scan; })
                static_assert(
                    !F::generic_reference_scan,
                    "field payload wrappers need a separate structural discovery grammar");
            result.m_pFieldPayloadWrite = &F::field_payload_write;
            result.m_pFieldPayloadRead = &F::field_payload_read;
        }
        if constexpr (requires { &F::opaque_context_key; })
            result.opaque_context_key = &F::opaque_context_key;
        if constexpr (requires { &F::candidate_value_equivalent; })
            result.m_pCandidateValueEquivalent = &F::candidate_value_equivalent;
        else if constexpr (std::same_as<F, CText> || std::same_as<F, CLegacyText>)
            result.m_pCandidateValueEquivalent = &detail::text_candidate_equivalent;
        return result;
    }();
    return descriptor;
}
} // namespace lo6rs::serialization
