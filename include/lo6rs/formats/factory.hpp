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
                      F::ID,
                      F::LABEL,
                      F::HUMAN_READABLE,
                      F::beginWrite,
                      F::endWrite,
                      F::fieldWrite,
                      F::fieldEndWrite,
                      F::beginRead,
                      F::endRead,
                      F::fieldRead,
                      F::fieldEndRead,
                      F::sequenceBeginWrite,
                      F::sequenceItemWrite,
                      F::sequenceEndWrite,
                      F::sequenceBeginRead,
                      F::sequenceItemRead,
                      F::sequenceEndRead};
        if constexpr (requires {
                          &F::nextField;
                          &F::readGeneric;
                          &F::writeGeneric;
                      }) {
            result.m_pNextField = &F::nextField;
            result.m_pReadGeneric = &F::readGeneric;
            result.m_pWriteGeneric = &F::writeGeneric;
        }
        if constexpr (requires {
                          &F::nextField;
                          &F::nextFieldHeader;
                          &F::writePreservedHeader;
                      }) {
            // A derived format that overrides field parsing but inherits LegacyText's
            // optional lexical hook must not silently bypass its custom parser.
            if constexpr (&F::nextFieldHeader != &CLegacyText::nextFieldHeader ||
                          &F::nextField == &CLegacyText::nextField) {
                result.m_pNextFieldHeader = &F::nextFieldHeader;
                result.m_pWritePreservedHeader = &F::writePreservedHeader;
            }
        }
        if constexpr (requires {
                          F::layoutCodec();
                          &F::nextFieldHeader;
                          &F::nextField;
                      }) {
            // Inherited layout hooks must not replace a custom framing grammar.
            constexpr auto same_layout_grammar = []<class Base>() {
                return &F::beginWrite == &Base::beginWrite && &F::endWrite == &Base::endWrite &&
                       &F::fieldWrite == &Base::fieldWrite &&
                       &F::fieldEndWrite == &Base::fieldEndWrite &&
                       &F::beginRead == &Base::beginRead && &F::endRead == &Base::endRead &&
                       &F::fieldRead == &Base::fieldRead &&
                       &F::fieldEndRead == &Base::fieldEndRead &&
                       &F::nextField == &Base::nextField &&
                       &F::nextFieldHeader == &Base::nextFieldHeader;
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
                          &F::completeGenericValue;
                          &F::readGeneric;
                      }) {
            // Do not automatically apply LegacyText's end rules to another grammar.
            if constexpr (&F::completeGenericValue != &CLegacyText::completeGenericValue ||
                          &F::readGeneric == &CLegacyText::readGeneric)
                result.m_pCompleteGenericValue = &F::completeGenericValue;
        }
        if constexpr (requires { F::GENERIC_REFERENCE_SCAN; })
            result.m_bGenericReferenceScan = F::GENERIC_REFERENCE_SCAN;
        if constexpr (requires { &F::sequenceHasItem; })
            result.m_pSequenceHasItem = &F::sequenceHasItem;
        if constexpr (requires { &F::sequenceItemBeginWrite; })
            result.m_pSequenceItemBeginWrite = &F::sequenceItemBeginWrite;
        if constexpr (requires(std::ostream& s, const CContext& c, std::size_t i) {
                          F::sequenceItemPrefixWrite(s, c, i);
                      })
            result.m_pSequenceItemPrefixWrite = [](std::ostream& s, const CContext& c,
                                                   std::size_t i) {
                F::sequenceItemPrefixWrite(s, c, i);
            };
        if constexpr (requires(std::istream& s, const CContext& c, std::size_t i) {
                          F::sequenceItemPrefixRead(s, c, i);
                      })
            result.m_pSequenceItemPrefixRead = [](std::istream& s, const CContext& c,
                                                  std::size_t i) {
                F::sequenceItemPrefixRead(s, c, i);
            };
        constexpr bool contextual_begin_write =
            requires(std::ostream& s, std::size_t n, const CContext& c) {
                F::sequenceBeginContextWrite(s, n, c);
            };
        constexpr bool contextual_begin_read = requires(std::istream& s, const CContext& c) {
            { F::sequenceBeginContextRead(s, c) } -> std::convertible_to<std::size_t>;
        };
        static_assert(contextual_begin_write == contextual_begin_read,
                      "contextual sequence opening requires paired read/write hooks");
        if constexpr (contextual_begin_write && contextual_begin_read) {
            result.m_pSequenceBeginContextWrite = [](std::ostream& s, std::size_t n,
                                                     const CContext& c) {
                F::sequenceBeginContextWrite(s, n, c);
            };
            result.m_pSequenceBeginContextRead = [](std::istream& s,
                                                    const CContext& c) -> std::size_t {
                return F::sequenceBeginContextRead(s, c);
            };
        }
        constexpr bool contextual_class_write =
            requires(std::ostream& s, std::string_view name, const CClassInfo* base_ptr,
                     const CContext& c) { F::treeClassContextWrite(s, name, base_ptr, c); };
        constexpr bool contextual_class_read =
            requires(std::istream& s, const CClassInfo* base_ptr, const CContext& c) {
                { F::treeClassContextRead(s, base_ptr, c) } -> std::convertible_to<std::string>;
            };
        static_assert(contextual_class_write == contextual_class_read,
                      "contextual tree class headers require paired read/write hooks");
        if constexpr (contextual_class_write && contextual_class_read) {
            result.m_pTreeClassContextWrite = [](std::ostream& s, std::string_view name,
                                                 const CClassInfo* base_ptr, const CContext& c) {
                F::treeClassContextWrite(s, name, base_ptr, c);
            };
            result.m_pTreeClassContextRead = [](std::istream& s, const CClassInfo* base_ptr,
                                                const CContext& c) -> std::string {
                return F::treeClassContextRead(s, base_ptr, c);
            };
        }
        constexpr bool parameters_write = requires { &F::treeParametersWrite; };
        constexpr bool construct_read = requires { &F::treeConstructRead; };
        constexpr bool embedded_read = requires { &F::treeEmbeddedParametersRead; };
        static_assert(parameters_write == construct_read && construct_read == embedded_read,
                      "tree construction parameters require all three hooks");
        if constexpr (parameters_write && construct_read && embedded_read) {
            result.m_pTreeParametersWrite = &F::treeParametersWrite;
            result.m_pTreeConstructRead = &F::treeConstructRead;
            result.m_pTreeEmbeddedParametersRead = &F::treeEmbeddedParametersRead;
        }
        constexpr bool body_write = requires { &F::treeBodyWrite; };
        constexpr bool body_read = requires { &F::treeBodyRead; };
        static_assert(body_write == body_read, "tree body framing requires paired hooks");
        if constexpr (body_write && body_read) {
            result.m_pTreeBodyWrite = &F::treeBodyWrite;
            result.m_pTreeBodyRead = &F::treeBodyRead;
        }
        if constexpr (requires {
                          &F::treeClassWrite;
                          &F::treeClassRead;
                      }) {
            result.m_pTreeClassWrite = &F::treeClassWrite;
            result.m_pTreeClassRead = &F::treeClassRead;
        } else if constexpr (requires { F::SELF_DESCRIBING_TREE; }) {
            if constexpr (F::SELF_DESCRIBING_TREE) {
                result.m_pTreeClassWrite = [](std::ostream& out, std::string_view name,
                                             const CContext& c) {
                    CCodec<std::string, F>::write(out, std::string(name), c);
                };
                result.m_pTreeClassRead = [](std::istream& in, const CContext& c) {
                    return CCodec<std::string, F>::read(in, c);
                };
            }
        }
        if constexpr (requires { &F::treeFinishWrite; })
            result.m_pTreeFinishWrite = &F::treeFinishWrite;
        if constexpr (requires { &F::treeSectionSeparatorRead; })
            result.m_pTreeSectionSeparatorRead = &F::treeSectionSeparatorRead;
        if constexpr (requires { F::NAMED_ENUMERATIONS; })
            result.m_bNamedEnumerations = F::NAMED_ENUMERATIONS;
        if constexpr (requires { F::inlineGraphCodec(); })
            result.m_pInlineGraph = &F::inlineGraphCodec();
        constexpr bool envelope_write = requires { &F::graphEnvelopeWrite; };
        constexpr bool envelope_read = requires { &F::graphEnvelopeRead; };
        constexpr bool reference_write = requires { &F::graphReferenceWrite; };
        constexpr bool reference_read = requires { &F::graphReferenceRead; };
        constexpr bool identity_allocate = requires { &F::graphAllocateIdentity; };
        static_assert(envelope_write == envelope_read, "graph envelope requires paired hooks");
        static_assert(reference_write == reference_read, "graph references require paired hooks");
        static_assert(envelope_write || (!reference_write && !identity_allocate),
                      "custom graph identities require an independent envelope");
        if constexpr (envelope_write && envelope_read) {
            result.m_pGraphEnvelopeWrite = &F::graphEnvelopeWrite;
            result.m_pGraphEnvelopeRead = &F::graphEnvelopeRead;
            result.m_pInlineGraph = nullptr;
        }
        if constexpr (identity_allocate)
            result.m_pGraphAllocateIdentity = &F::graphAllocateIdentity;
        if constexpr (reference_write && reference_read) {
            result.m_pGraphReferenceWrite = &F::graphReferenceWrite;
            result.m_pGraphReferenceRead = &F::graphReferenceRead;
        }
        constexpr bool GRAPH_PARAMETERS_WRITE = requires { &F::graphParametersWrite; };
        constexpr bool GRAPH_CONSTRUCT_READ = requires { &F::graphConstructRead; };
        constexpr bool GRAPH_BODY_WRITE = requires { &F::graphBodyWrite; };
        constexpr bool GRAPH_BODY_READ = requires { &F::graphBodyRead; };
        static_assert(GRAPH_PARAMETERS_WRITE == GRAPH_CONSTRUCT_READ,
                      "graph construction parameters require paired hooks");
        static_assert(GRAPH_BODY_WRITE == GRAPH_BODY_READ,
                      "graph body framing requires paired hooks");
        static_assert(envelope_write || (!GRAPH_PARAMETERS_WRITE && !GRAPH_BODY_WRITE),
                      "custom graph construction and bodies require a staged envelope");
        if constexpr (GRAPH_PARAMETERS_WRITE && GRAPH_CONSTRUCT_READ) {
            result.m_pGraphParametersWrite = &F::graphParametersWrite;
            result.m_pGraphConstructRead = &F::graphConstructRead;
        }
        if constexpr (GRAPH_BODY_WRITE && GRAPH_BODY_READ) {
            result.m_pGraphBodyWrite = &F::graphBodyWrite;
            result.m_pGraphBodyRead = &F::graphBodyRead;
        }
        constexpr bool FIELD_PAYLOAD_WRITE = requires { &F::fieldPayloadWrite; };
        constexpr bool FIELD_PAYLOAD_READ = requires { &F::fieldPayloadRead; };
        static_assert(FIELD_PAYLOAD_WRITE == FIELD_PAYLOAD_READ,
                      "field payload framing requires paired hooks");
        if constexpr (FIELD_PAYLOAD_WRITE && FIELD_PAYLOAD_READ) {
            if constexpr (requires { F::GENERIC_REFERENCE_SCAN; })
                static_assert(
                    !F::GENERIC_REFERENCE_SCAN,
                    "field payload wrappers need a separate structural discovery grammar");
            result.m_pFieldPayloadWrite = &F::fieldPayloadWrite;
            result.m_pFieldPayloadRead = &F::fieldPayloadRead;
        }
        if constexpr (requires { &F::opaqueContextKey; })
            result.m_pOpaqueContextKey = &F::opaqueContextKey;
        if constexpr (requires { &F::candidateValueEquivalent; })
            result.m_pCandidateValueEquivalent = &F::candidateValueEquivalent;
        else if constexpr (std::same_as<F, CText> || std::same_as<F, CLegacyText>)
            result.m_pCandidateValueEquivalent = &detail::text_candidate_equivalent;
        return result;
    }();
    return descriptor;
}
} // namespace lo6rs::serialization
