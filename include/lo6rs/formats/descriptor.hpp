/** @file
 * @brief Type-erased physical format descriptor and extension hooks.
 */
#pragma once
#include <lo6rs/formats/sessions.hpp>
#include <ilcpl/type_identity.hpp>

namespace lo6rs::serialization {
namespace detail {
class CSequenceReader;
}
/// Complete result-native collection framing contract. All callbacks are
/// required; a descriptor without this contract can still use an explicitly
/// configured CStreamCollectionAccess, or the legacy exception-only path.
struct CSequenceResultCodec {
    CResult<detail::CSequenceReader> (*m_pRead)(std::istream&, std::size_t, const CContext&,
                                                CCallStackDebugContext&);
    CResult<std::monostate> (*m_pBegin)(std::ostream&, std::size_t, const CContext&,
                                        CCallStackDebugContext&);
    CResult<std::monostate> (*m_pItemBegin)(std::ostream&, const CContext&, std::size_t,
                                            CCallStackDebugContext&);
    CResult<std::monostate> (*m_pItemEnd)(std::ostream&, const CContext&, CCallStackDebugContext&);
    CResult<std::monostate> (*m_pEnd)(std::ostream&, const CContext&, CCallStackDebugContext&);
};
/// Optional complete retained-layout contract. The new-field hook is optional.
struct CNamedFieldResultLayoutCodec {
    CResult<std::string> (*m_pReadSpace)(std::istream&, std::size_t, CCallStackDebugContext&);
    CResult<std::monostate> (*m_pBegin)(std::ostream&, CCallStackDebugContext&);
    CResult<std::monostate> (*m_pField)(std::ostream&, std::string_view, std::string_view,
                                        std::string_view, const CContext&, CCallStackDebugContext&);
    CResult<std::monostate> (*m_pFieldEnd)(std::ostream&, CCallStackDebugContext&);
    CResult<std::monostate> (*m_pEnd)(std::ostream&, std::string_view, const CContext&,
                                      CCallStackDebugContext&);
    CResult<std::monostate> (*m_pNewField)(std::ostream&, std::string_view,
                                           CCallStackDebugContext&){};
};
/// Result-native ordinary field framing. The eight framing hooks are required;
/// named and preserved headers are optional capabilities. The table is borrowed
/// for the lifetime of its descriptor. A legacy-only grammar is never invoked
/// by a result operation.
struct CFieldResultCodec {
    CResult<std::monostate> (*m_pBeginWrite)(std::ostream&, const CContext&,
                                             CCallStackDebugContext&);
    CResult<std::monostate> (*m_pEndWrite)(std::ostream&, const CContext&, CCallStackDebugContext&);
    CResult<std::monostate> (*m_pFieldWrite)(std::ostream&, std::string_view, const CContext&,
                                             CCallStackDebugContext&);
    CResult<std::monostate> (*m_pFieldEndWrite)(std::ostream&, const CContext&,
                                                CCallStackDebugContext&);
    CResult<std::monostate> (*m_pBeginRead)(std::istream&, const CContext&,
                                            CCallStackDebugContext&);
    CResult<std::monostate> (*m_pEndRead)(std::istream&, const CContext&, CCallStackDebugContext&);
    CResult<std::monostate> (*m_pFieldRead)(std::istream&, std::string_view, const CContext&,
                                            CCallStackDebugContext&);
    CResult<std::monostate> (*m_pFieldEndRead)(std::istream&, const CContext&,
                                               CCallStackDebugContext&);
    CResult<std::optional<CFieldHeader>> (*m_pNextHeader)(std::istream&, const CContext&,
                                                          CCallStackDebugContext&){};
    CResult<std::monostate> (*m_pPreservedHeader)(std::ostream&, std::string_view, std::string_view,
                                                  const CContext&, CCallStackDebugContext&){};
    const CNamedFieldResultLayoutCodec* m_pLayout{};
    CResult<std::optional<std::string>> (*m_pNextField)(std::istream&, const CContext&,
                                                        CCallStackDebugContext&){};
};
/// Complete result-native opaque value contract. The same captured lexical
/// bytes are used by the ordinary parser and graph-aware replay.
struct CGenericResultCodec {
    CResult<CGenericValue> (*m_pRead)(std::istream&, const CContext&, CCallStackDebugContext&);
    CResult<std::monostate> (*m_pWrite)(std::ostream&, const CGenericValue&, const CContext&,
                                        CCallStackDebugContext&);
    CResult<bool> (*m_pComplete)(std::istream&, CCallStackDebugContext&);
    CResult<bool> (*m_pCandidateEquivalent)(const CRuntimeValue&, std::string_view,
                                            std::string_view, const CContext&,
                                            CCallStackDebugContext&){};
};
/// Result-native physical inline graph discovery and references (not native
/// object reconstruction or publication).
struct CInlineGraphResultCodec {
    CResult<std::monostate> (*m_pWriteReference)(std::ostream&, const CInlineGraphReference&,
                                                 const CContext&, CCallStackDebugContext&);
    CResult<CInlineGraphReference> (*m_pReadReference)(std::istream&, const CContext&,
                                                       CCallStackDebugContext&);
    CResult<std::monostate> (*m_pDefinitionSeparator)(std::ostream&, CCallStackDebugContext&);
    CResult<memory::Vector<CInlineGraphRecord>> (*m_pReadDocument)(std::istream&, const CContext&,
                                                                   CCallStackDebugContext&);
};
/// Result-native physical tree class headers, with optional document delimiters.
struct CTreeResultCodec {
    CResult<std::monostate> (*m_pClassWrite)(std::ostream&, std::string_view, const CContext&,
                                             CCallStackDebugContext&);
    CResult<std::string> (*m_pClassRead)(std::istream&, const CContext&, CCallStackDebugContext&);
    CResult<std::monostate> (*m_pFinishWrite)(std::ostream&, const CContext&,
                                              CCallStackDebugContext&){};
    CResult<std::monostate> (*m_pSectionSeparatorRead)(std::istream&, const CContext&,
                                                       CCallStackDebugContext&){};
};
/// Envelope table opening is distinct from configurable property collections.
/// The callbacks retain the format's ordinary count representation.
struct CTableCountResultCodec {
    CResult<std::monostate> (*m_pWrite)(std::ostream&, std::size_t, CCallStackDebugContext&);
    CResult<std::size_t> (*m_pRead)(std::istream&, CCallStackDebugContext&);
    // Optional physical table suffixes, independent of property collection policy.
    CResult<std::monostate> (*m_pItemRead)(std::istream&, CCallStackDebugContext&){};
    CResult<std::monostate> (*m_pEndRead)(std::istream&, CCallStackDebugContext&){};
};
/// Type-erased physical grammar contract for reflected traversal and native dispatch.
/// Required callbacks describe ordinary field/sequence framing; null optional
/// callbacks mean the format does not expose the corresponding capability.
/// Prefer format<F>() to construct and validate the descriptor.
struct CFormat {
    ilcpl::CTypeId m_type;
    std::string_view m_id, m_label;
    bool m_bHumanReadable;
    void (*m_pBeginWrite)(std::ostream&){};
    void (*m_pEndWrite)(std::ostream&){};
    void (*m_pFieldWrite)(std::ostream&, std::string_view){};
    void (*m_pFieldEndWrite)(std::ostream&){};
    void (*m_pBeginRead)(std::istream&){};
    void (*m_pEndRead)(std::istream&){};
    void (*m_pFieldRead)(std::istream&, std::string_view){};
    void (*m_pFieldEndRead)(std::istream&){};
    void (*m_pSequenceBeginWrite)(std::ostream&, std::size_t){};
    void (*m_pSequenceItemWrite)(std::ostream&){};
    void (*m_pSequenceEndWrite)(std::ostream&){};
    std::size_t (*m_pSequenceBeginRead)(std::istream&){};
    void (*m_pSequenceItemRead)(std::istream&){};
    void (*m_pSequenceEndRead)(std::istream&){};
    std::optional<std::string> (*m_pNextField)(std::istream&, const CContext&){};
    CGenericValue (*m_pReadGeneric)(std::istream&, const CContext&){};
    void (*m_pWriteGeneric)(std::ostream&, const CGenericValue&, const CContext&){};
    std::optional<CFieldHeader> (*m_pNextFieldHeader)(std::istream&, const CContext&){};
    void (*m_pWritePreservedHeader)(std::ostream&, std::string_view, std::string_view,
                                    const CContext&){};
    bool m_bGenericReferenceScan{};
    const CNamedFieldLayoutCodec* m_pFieldLayout{};
    // The candidate decoder receives the captured value alone. The format
    // decides whether any unconsumed bytes are acceptable (e.g. whitespace).
    bool (*m_pCompleteGenericValue)(std::istream&){};
    bool (*m_pSequenceHasItem)(std::istream&){};
    void (*m_pSequenceItemBeginWrite)(std::ostream&){};
    void (*m_pTreeClassWrite)(std::ostream&, std::string_view, const CContext&){};
    std::string (*m_pTreeClassRead)(std::istream&, const CContext&){};
    void (*m_pTreeFinishWrite)(std::ostream&){};
    bool m_bNamedEnumerations{};
    const CInlineGraphFraming* m_pInlineGraph{};
    // Optional prefix before each collection element, after ordinary item
    // opening/indentation and before the element codec. Graph tables are not
    // property collections and do not use these hooks.
    void (*m_pSequenceItemPrefixWrite)(std::ostream&, const CContext&, std::size_t){};
    void (*m_pSequenceItemPrefixRead)(std::istream&, const CContext&, std::size_t){};
    // Optional inter-root/trailing separator for a bounded tree section.
    void (*m_pTreeSectionSeparatorRead)(std::istream&){};
    // Optional replacement for property collection opening/count framing.
    // Envelope tables and string lengths retain their own ordinary codecs.
    void (*m_pSequenceBeginContextWrite)(std::ostream&, std::size_t, const CContext&){};
    std::size_t (*m_pSequenceBeginContextRead)(std::istream&, const CContext&){};
    // Optional tree-only class header replacement. Null declared class means
    // a root; nested values receive their declared native class descriptor.
    void (*m_pTreeClassContextWrite)(std::ostream&, std::string_view, const CClassInfo*,
                                     const CContext&){};
    std::string (*m_pTreeClassContextRead)(std::istream&, const CClassInfo*, const CContext&){};
    // Optional construction parameters following a non-null tree class header.
    // The owned reader returns a fresh object; the embedded reader receives
    // the staged native value. All three hooks are required together.
    void (*m_pTreeParametersWrite)(std::ostream&, const CObject&, const CContext&){};
    std::unique_ptr<CObject> (*m_pTreeConstructRead)(std::istream&, const CClassInfo&,
                                                     const CContext&){};
    void (*m_pTreeEmbeddedParametersRead)(std::istream&, CObject&, const CContext&){};
    // Optional tree body framing around the ordinary reflected body. The
    // synchronous continuation must be invoked exactly once on success.
    void (*m_pTreeBodyWrite)(std::ostream&, const CObject&, const CContext&,
                             const std::function<void()>&){};
    void (*m_pTreeBodyRead)(std::istream&, CObject&, const CContext&,
                            const std::function<void()>&){};
    // Independent staged graph envelopes exchange bounded root-first records.
    // The consumer determines physical order and class/identity representation.
    void (*m_pGraphEnvelopeWrite)(std::ostream&, std::span<const CInlineGraphRecord>,
                                  const CContext&){};
    memory::Vector<CInlineGraphRecord> (*m_pGraphEnvelopeRead)(std::istream&, const CContext&){};
    std::string (*m_pGraphAllocateIdentity)(const CObject&, std::size_t, const CContext&){};
    void (*m_pGraphReferenceWrite)(std::ostream&, std::string_view, const CContext&){};
    std::string (*m_pGraphReferenceRead)(std::istream&, const CContext&){};
    // Staged graph records may prefix the reflected body with constructor
    // parameters, then wrap it with format-specific payloads.
    void (*m_pGraphParametersWrite)(std::ostream&, const CObject&, const CContext&){};
    std::unique_ptr<CObject> (*m_pGraphConstructRead)(std::istream&, const CClassInfo&,
                                                      const CContext&){};
    void (*m_pGraphBodyWrite)(std::ostream&, const CObject&, const CContext&,
                              const std::function<void()>&){};
    void (*m_pGraphBodyRead)(std::istream&, CObject&, const CContext&,
                             const std::function<void()>&){};
    // Interleave format-specific data around each selected reflected field.
    // Unknown-field capture is separate and must delimit the entire payload.
    void (*m_pFieldPayloadWrite)(std::ostream&, const CContext&, const std::function<void()>&){};
    void (*m_pFieldPayloadRead)(std::istream&, const CContext&, const std::function<void()>&){};
    // Stable key for the physical context needed to interpret opaque values.
    std::string (*m_pOpaqueContextKey)(const CContext&){};
    // Trusted proof of equivalence between a complete captured value and the
    // staged candidate. A format may use the witness encoding or inspect the
    // native value directly. Without this opt-in, inference is unavailable.
    bool (*m_pCandidateValueEquivalent)(const CRuntimeValue&, std::string_view, std::string_view,
                                        const CContext&){};
    const CSequenceResultCodec* m_pResultSequence{};
    const CFieldResultCodec* m_pResultFields{};
    const CGenericResultCodec* m_pResultGeneric{};
    const CInlineGraphResultCodec* m_pResultInlineGraph{};
    const CTreeResultCodec* m_pResultTree{};
    const CTableCountResultCodec* m_pResultTableCount{};
};
} // namespace lo6rs::serialization
