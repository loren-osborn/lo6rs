/** @file
 * @brief Compile-time validation and construction of type-erased format descriptors.
 */
#pragma once
#include <lo6rs/formats/value_codecs.hpp>
#include <lo6rs/formats/descriptor.hpp>
#include <lo6rs/formats/sequence.hpp>
#include <lo6rs/formats/field_dispatch.hpp>

namespace lo6rs::serialization {
/// Return the program-lifetime descriptor for a native format policy.
/// Paired and dependent extension hooks are checked at compile time.
/// Inherited Text preservation hooks are enabled only for compatible grammars.
/// @tparam F Static native format policy with the required framing operations.
template <class F> const CFormat& format() {
    static const CFormat descriptor = [] {
#if LO6RS_HAS_EXCEPTIONS
        CFormat result{ilcpl::type_id<F>(),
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
            constexpr auto SAME_LAYOUT_GRAMMAR = []<class Base>() {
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
                           SAME_LAYOUT_GRAMMAR.template operator()<CLegacyText>()) ||
                          (&F::layoutCodec == &CText::layoutCodec &&
                           SAME_LAYOUT_GRAMMAR.template operator()<CText>()))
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
        constexpr bool CONTEXTUAL_BEGIN_WRITE =
            requires(std::ostream& s, std::size_t n, const CContext& c) {
                F::sequenceBeginContextWrite(s, n, c);
            };
        constexpr bool CONTEXTUAL_BEGIN_READ = requires(std::istream& s, const CContext& c) {
            { F::sequenceBeginContextRead(s, c) } -> std::convertible_to<std::size_t>;
        };
        static_assert(CONTEXTUAL_BEGIN_WRITE == CONTEXTUAL_BEGIN_READ,
                      "contextual sequence opening requires paired read/write hooks");
        if constexpr (CONTEXTUAL_BEGIN_WRITE && CONTEXTUAL_BEGIN_READ) {
            result.m_pSequenceBeginContextWrite = [](std::ostream& s, std::size_t n,
                                                     const CContext& c) {
                F::sequenceBeginContextWrite(s, n, c);
            };
            result.m_pSequenceBeginContextRead = [](std::istream& s,
                                                    const CContext& c) -> std::size_t {
                return F::sequenceBeginContextRead(s, c);
            };
        }
        constexpr bool CONTEXTUAL_CLASS_WRITE =
            requires(std::ostream& s, std::string_view name, const CClassInfo* base_ptr,
                     const CContext& c) { F::treeClassContextWrite(s, name, base_ptr, c); };
        constexpr bool CONTEXTUAL_CLASS_READ =
            requires(std::istream& s, const CClassInfo* base_ptr, const CContext& c) {
                { F::treeClassContextRead(s, base_ptr, c) } -> std::convertible_to<std::string>;
            };
        static_assert(CONTEXTUAL_CLASS_WRITE == CONTEXTUAL_CLASS_READ,
                      "contextual tree class headers require paired read/write hooks");
        if constexpr (CONTEXTUAL_CLASS_WRITE && CONTEXTUAL_CLASS_READ) {
            result.m_pTreeClassContextWrite = [](std::ostream& s, std::string_view name,
                                                 const CClassInfo* base_ptr, const CContext& c) {
                F::treeClassContextWrite(s, name, base_ptr, c);
            };
            result.m_pTreeClassContextRead = [](std::istream& s, const CClassInfo* base_ptr,
                                                const CContext& c) -> std::string {
                return F::treeClassContextRead(s, base_ptr, c);
            };
        }
        constexpr bool PARAMETERS_WRITE = requires { &F::treeParametersWrite; };
        constexpr bool CONSTRUCT_READ = requires { &F::treeConstructRead; };
        constexpr bool EMBEDDED_READ = requires { &F::treeEmbeddedParametersRead; };
        static_assert(PARAMETERS_WRITE == CONSTRUCT_READ && CONSTRUCT_READ == EMBEDDED_READ,
                      "tree construction parameters require all three hooks");
        if constexpr (PARAMETERS_WRITE && CONSTRUCT_READ && EMBEDDED_READ) {
            result.m_pTreeParametersWrite = &F::treeParametersWrite;
            result.m_pTreeConstructRead = &F::treeConstructRead;
            result.m_pTreeEmbeddedParametersRead = &F::treeEmbeddedParametersRead;
        }
        constexpr bool BODY_WRITE = requires { &F::treeBodyWrite; };
        constexpr bool BODY_READ = requires { &F::treeBodyRead; };
        static_assert(BODY_WRITE == BODY_READ, "tree body framing requires paired hooks");
        if constexpr (BODY_WRITE && BODY_READ) {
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
        constexpr bool ENVELOPE_WRITE = requires { &F::graphEnvelopeWrite; };
        constexpr bool ENVELOPE_READ = requires { &F::graphEnvelopeRead; };
        constexpr bool REFERENCE_WRITE = requires { &F::graphReferenceWrite; };
        constexpr bool REFERENCE_READ = requires { &F::graphReferenceRead; };
        constexpr bool IDENTITY_ALLOCATE = requires { &F::graphAllocateIdentity; };
        static_assert(ENVELOPE_WRITE == ENVELOPE_READ, "graph envelope requires paired hooks");
        static_assert(REFERENCE_WRITE == REFERENCE_READ, "graph references require paired hooks");
        static_assert(ENVELOPE_WRITE || (!REFERENCE_WRITE && !IDENTITY_ALLOCATE),
                      "custom graph identities require an independent envelope");
        if constexpr (ENVELOPE_WRITE && ENVELOPE_READ) {
            result.m_pGraphEnvelopeWrite = &F::graphEnvelopeWrite;
            result.m_pGraphEnvelopeRead = &F::graphEnvelopeRead;
            result.m_pInlineGraph = nullptr;
        }
        if constexpr (IDENTITY_ALLOCATE)
            result.m_pGraphAllocateIdentity = &F::graphAllocateIdentity;
        if constexpr (REFERENCE_WRITE && REFERENCE_READ) {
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
        static_assert(ENVELOPE_WRITE || (!GRAPH_PARAMETERS_WRITE && !GRAPH_BODY_WRITE),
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
#else
        // Legacy callbacks have exception-only signatures; do not install them
        // in compiler-disabled builds. Native result contracts below are the
        // actual operational format descriptor, not placeholder callbacks.
        CFormat result{ilcpl::type_id<F>(), F::ID, F::LABEL, F::HUMAN_READABLE};
        if constexpr (requires { F::NAMED_ENUMERATIONS; })
            result.m_bNamedEnumerations = F::NAMED_ENUMERATIONS;
        if constexpr (requires { F::GENERIC_REFERENCE_SCAN; })
            result.m_bGenericReferenceScan = F::GENERIC_REFERENCE_SCAN;
#endif
        if constexpr (detail::NativeSequence<F>)
            result.m_pResultSequence = &detail::native_sequence_result_codec<F>();
        else if constexpr (requires {
                               {
                                   F::sequenceResultCodec()
                               } -> std::same_as<const CSequenceResultCodec&>;
                           })
            result.m_pResultSequence = &F::sequenceResultCodec();
        if constexpr (detail::NativeCountedSequence<F>) {
            static const CTableCountResultCodec table{
                &F::sequenceBeginWriteImpl, &F::sequenceBeginReadImpl,
                [](std::istream&, CCallStackDebugContext&) -> CResult<std::monostate> {
                    return std::monostate{};
                },
                [](std::istream&, CCallStackDebugContext&) -> CResult<std::monostate> {
                    return std::monostate{};
                }};
            result.m_pResultTableCount = &table;
        } else if constexpr (detail::NativeTextSequence<F>) {
            // Ordinary Text opening deliberately ignores property-specific configuration.
            static const CTableCountResultCodec table{
                [](std::ostream& out, std::size_t n, CCallStackDebugContext& ctx) {
                    return detail::CNativeTextSequence<std::same_as<F, CLegacyText>>::instance()
                        .beginWriteImpl(out, n, CContext{}, ctx);
                },
                [](std::istream& in, CCallStackDebugContext& ctx) -> CResult<std::size_t> {
                    auto count =
                        detail::CNativeTextSequence<std::same_as<F, CLegacyText>>::instance()
                            .beginReadImpl(in, CContext{}, ctx);
                    if (count.encounteredError())
                        return CResult<std::size_t>::propagateFailure(count);
                    return count.value().value_or(0);
                },
                [](std::istream& in, CCallStackDebugContext& ctx) {
                    return detail::CNativeTextSequence<std::same_as<F, CLegacyText>>::instance()
                        .itemEndReadImpl(in, CContext{}, ctx);
                },
                [](std::istream& in, CCallStackDebugContext& ctx) {
                    return detail::CNativeTextSequence<std::same_as<F, CLegacyText>>::instance()
                        .endReadImpl(in, CContext{}, ctx);
                }};
            result.m_pResultTableCount = &table;
        } else if constexpr (requires {
                                 {
                                     F::tableCountResultCodec()
                                 } -> std::same_as<const CTableCountResultCodec&>;
                             })
            result.m_pResultTableCount = &F::tableCountResultCodec();
        if constexpr (detail::NativeFieldFormat<F>)
            result.m_pResultFields = &detail::native_field_result_codec<F>();
        else if constexpr (requires {
                               { F::fieldResultCodec() } -> std::same_as<const CFieldResultCodec&>;
                           })
            result.m_pResultFields = &F::fieldResultCodec();
        if constexpr (std::same_as<F, CText> || std::same_as<F, CLegacyText>) {
            static const CGenericResultCodec generic{
                &F::readGenericImpl, &F::writeGenericImpl, &F::completeGenericValueImpl,
                [](const CRuntimeValue&, std::string_view a, std::string_view b, const CContext& c,
                   CCallStackDebugContext& ctx) {
                    return detail::text_candidate_equivalent_impl(a, b, c, ctx);
                }};
            result.m_pResultGeneric = &generic;
        } else if constexpr (requires {
                                 {
                                     F::genericResultCodec()
                                 } -> std::same_as<const CGenericResultCodec&>;
                             })
            result.m_pResultGeneric = &F::genericResultCodec();
        if constexpr (std::same_as<F, CText>) {
            static const CInlineGraphResultCodec graph{
                &detail::merge_reference_write_impl, &detail::merge_reference_read_impl,
                [](std::ostream& out, CCallStackDebugContext& ctx) {
                    return detail::write_byte_impl(out, ' ', ctx);
                },
                [](std::istream& in, const CContext& c, CCallStackDebugContext& ctx) {
                    return detail::CMergeGraphScanner(in, c, true).documentImpl(ctx);
                }};
            result.m_pResultInlineGraph = &graph;
            static const CTreeResultCodec tree{&F::treeClassWriteImpl, &F::treeClassReadImpl,
                                               &F::treeFinishWriteImpl,
                                               &F::treeSectionSeparatorReadImpl};
            result.m_pResultTree = &tree;
        } else if constexpr (std::same_as<F, CBinary> || std::same_as<F, CWire>) {
            static const CTreeResultCodec tree{[](std::ostream& out, std::string_view name,
                                                  const CContext& c, CCallStackDebugContext& ctx) {
                                                   return CCodec<std::string, F>::writeImpl(
                                                       out, std::string(name), c, ctx);
                                               },
                                               &CCodec<std::string, F>::readImpl};
            result.m_pResultTree = &tree;
        } else if constexpr (requires {
                                 { F::treeResultCodec() } -> std::same_as<const CTreeResultCodec&>;
                             })
            result.m_pResultTree = &F::treeResultCodec();
        if constexpr (requires {
                          {
                              F::inlineGraphResultCodec()
                          } -> std::same_as<const CInlineGraphResultCodec&>;
                      })
            result.m_pResultInlineGraph = &F::inlineGraphResultCodec();
#if !LO6RS_HAS_EXCEPTIONS
        static_assert(
            detail::NativeFieldFormat<F> || requires { F::fieldResultCodec(); },
            "compiler-disabled formats require a result-native field grammar");
        static_assert(
            detail::NativeSequence<F> || requires { F::sequenceResultCodec(); },
            "compiler-disabled formats require a result-native collection grammar");
#endif
        return result;
    }();
    return descriptor;
}
} // namespace lo6rs::serialization
