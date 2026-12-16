/** @file
 * @brief Collection cursor and static/runtime framing dispatch.
 */
#pragma once
#include <lo6rs/formats/descriptor.hpp>
#include <lo6rs/formats/binary.hpp>
#include <lo6rs/formats/text_sequence.hpp>

namespace lo6rs::serialization {
struct CText;
struct CLegacyText;
namespace detail {
// A cursor accommodates both counted and terminator-framed formats. Check the
// limit before decoding each item, including for streams that cannot seek.
/// Borrow a stream/context for one collection. Enforce the limit before reading
/// an item, regardless of whether the format counts or probes for termination.
/// Call begin_item() and item() around each decoded value; finish() checks
/// the closing boundary and rejects extra items.
class CSequenceReader {
    std::istream& m_in;
    std::size_t m_count, m_limit, m_consumed{};
    const CContext* m_pContext{};
    const CStreamCollectionAccess* m_pCollection{};
    bool m_bProbe{};
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    bool (*m_pHasItem)(std::istream&){};
    /// @exceptionsonly
    void (*m_pItem)(std::istream&){};
    /// @exceptionsonly
    void (*m_pEnd)(std::istream&){};
    /// @exceptionsonly
    void (*m_pPrefix)(std::istream&, const CContext&, std::size_t){};
#endif
    using Status = CResult<std::monostate>;
    CSequenceReader(std::istream& in, std::size_t limit, std::optional<std::size_t> count,
                    const CContext* context_ptr, const CStreamCollectionAccess* collection_ptr)
        : m_in(in), m_count(count.value_or(0)), m_limit(limit), m_pContext(context_ptr),
          m_pCollection(collection_ptr), m_bProbe(!count) {}

public:
    static CResult<CSequenceReader> createCountedImpl(std::istream& in, std::size_t limit,
                                                      std::size_t count,
                                                      CCallStackDebugContext& context) {
        if (count > limit)
            LO6RS_FAIL(context, CError("collection limit exceeded"));
        return CSequenceReader(in, limit, count, nullptr, nullptr);
    }
    static CResult<CSequenceReader> createConfiguredImpl(std::istream& in, std::size_t limit,
                                                         const CContext& c,
                                                         CCallStackDebugContext& context) {
        auto* collection_ptr = context_execution(c).m_pStreamCollections;
        if (!collection_ptr)
            LO6RS_FAIL(context, CError("missing configured collection codec"));
        return createPolicyImpl(in, limit, c, *collection_ptr, context);
    }
    static CResult<CSequenceReader> createPolicyImpl(std::istream& in, std::size_t limit,
                                                     const CContext& c,
                                                     const CStreamCollectionAccess& policy,
                                                     CCallStackDebugContext& context) {
        auto count = policy.beginReadImpl(in, c, context);
        if (count.encounteredError())
            return CResult<CSequenceReader>::propagateFailure(count);
        if (count.value() && *count.value() > limit)
            LO6RS_FAIL(context, CError("collection limit exceeded"));
        return CSequenceReader(in, limit, count.value(), &c, &policy);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    static CResult<CSequenceReader>
    createLegacyImpl(std::istream& in, std::size_t limit, std::size_t count,
                     bool (*has_item_ptr)(std::istream&), void (*item_ptr)(std::istream&),
                     void (*end_ptr)(std::istream&), const CContext* context_ptr,
                     void (*prefix_ptr)(std::istream&, const CContext&, std::size_t),
                     CCallStackDebugContext& context) {
        if (!has_item_ptr && count > limit)
            LO6RS_FAIL(context, CError("collection limit exceeded"));
        CSequenceReader result(in, limit, has_item_ptr ? std::nullopt : std::optional{count},
                               context_ptr, nullptr);
        result.m_pHasItem = has_item_ptr;
        result.m_pItem = item_ptr;
        result.m_pEnd = end_ptr;
        result.m_pPrefix = prefix_ptr;
        return result;
    }
#endif
    std::size_t reserveHint() const {
        return m_bProbe ? 0 : m_count;
    }
    CResult<bool> nextImpl(CCallStackDebugContext& context) {
        bool more_bool = m_consumed < m_count;
        if (m_bProbe) {
            if (m_pCollection) {
                auto more = m_pCollection->hasItemImpl(m_in, *m_pContext, context);
                if (more.encounteredError())
                    return more;
                more_bool = more.value();
            }
#if LO6RS_HAS_EXCEPTIONS
            // Only a legacy-created cursor can carry these callbacks. They
            // retain their old exception contract until CFormat migrates.
            else if (m_pHasItem)
                more_bool = m_pHasItem(m_in);
#endif
            else
                LO6RS_FAIL(context, CError("missing collection probe"));
        }
        if (!more_bool)
            return false;
        if (m_consumed >= m_limit)
            LO6RS_FAIL(context, CError("collection limit exceeded"));
        return true;
    }
    // Kept separate from next(): next() also probes for excess items in finish().
    Status beginItemImpl(CCallStackDebugContext& context) {
        if (m_pCollection)
            return m_pCollection->itemBeginReadImpl(m_in, *m_pContext, m_consumed, context);
#if LO6RS_HAS_EXCEPTIONS
        if (m_pPrefix)
            m_pPrefix(m_in, *m_pContext, m_consumed);
#endif
        return std::monostate{};
    }
    Status itemImpl(CCallStackDebugContext& context) {
        if (m_consumed >= m_limit || (!m_bProbe && m_consumed >= m_count))
            LO6RS_FAIL(context, CError("collection item outside declared extent"));
        if (m_pCollection) {
            auto status = m_pCollection->itemEndReadImpl(m_in, *m_pContext, context);
            if (status.encounteredError())
                return status;
        }
#if LO6RS_HAS_EXCEPTIONS
        else if (m_pItem)
            m_pItem(m_in);
#endif
        ++m_consumed;
        return std::monostate{};
    }
    Status finishImpl(CCallStackDebugContext& context) {
        auto more = nextImpl(context);
        if (more.encounteredError())
            return Status::propagateFailure(more);
        if (more.value())
            LO6RS_FAIL(context, CError("unexpected extra sequence item"));
        if (m_pCollection)
            return m_pCollection->endReadImpl(m_in, *m_pContext, context);
#if LO6RS_HAS_EXCEPTIONS
        if (m_pEnd)
            m_pEnd(m_in);
#endif
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    // Existing reflected and custom format consumers are migrated separately.
    /// @exceptionsonly
    bool next() {
        CCallStackDebugContext context;
        return legacy_result_value(nextImpl(context));
    }
    /// @exceptionsonly
    void beginItem() {
        CCallStackDebugContext context;
        (void)legacy_result_value(beginItemImpl(context));
    }
    /// @exceptionsonly
    void item() {
        CCallStackDebugContext context;
        (void)legacy_result_value(itemImpl(context));
    }
    /// @exceptionsonly
    void finish() {
        CCallStackDebugContext context;
        (void)legacy_result_value(finishImpl(context));
    }
#endif
};

/// Built-in framing is result-native, with an explicit configured override.
template <class F>
concept NativeCountedSequence = std::same_as<F, CBinary> || std::same_as<F, CWire>;
template <class F>
concept NativeTextSequence = std::same_as<F, CText> || std::same_as<F, CLegacyText>;
template <class F>
concept NativeSequence = NativeCountedSequence<F> || NativeTextSequence<F>;
template <NativeSequence F> const CStreamCollectionAccess* sequence_policy(const CContext& c) {
    if (auto* policy_ptr = context_execution(c).m_pStreamCollections)
        return policy_ptr;
    if constexpr (NativeTextSequence<F>)
        return &CNativeTextSequence<std::same_as<F, CLegacyText>>::instance();
    return nullptr;
}
template <NativeSequence F>
CResult<CSequenceReader> sequence_reader_impl(std::istream& in, std::size_t limit,
                                              const CContext& c, CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"sequence opening"});
    if (auto* policy_ptr = sequence_policy<F>(c))
        return CSequenceReader::createPolicyImpl(in, limit, c, *policy_ptr, context);
    if constexpr (NativeCountedSequence<F>) {
        auto* document_ptr = context_execution(c).m_pBinaryDocument;
        const auto count = std::same_as<F, CBinary> && document_ptr
                               ? document_ptr->readCountImpl(in, context)
                               : F::sequenceBeginReadImpl(in, context);
        if (count.encounteredError())
            return CResult<CSequenceReader>::propagateFailure(count);
        return CSequenceReader::createCountedImpl(in, limit, count.value(), context);
    } else
        LO6RS_FAIL(context, CError("missing native Text collection policy"));
}
template <NativeSequence F>
CResult<std::monostate> sequence_begin_impl(std::ostream& out, std::size_t count, const CContext& c,
                                            CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"sequence opening"});
    if (count > c.limits().m_maxCollection)
        LO6RS_FAIL(context, CError("collection limit exceeded"));
    if (const auto* policy_ptr = sequence_policy<F>(c))
        return policy_ptr->beginWriteImpl(out, count, c, context);
    if constexpr (NativeCountedSequence<F>) {
        if constexpr (std::same_as<F, CBinary>)
            if (auto* document_ptr = context_execution(c).m_pBinaryDocument)
                return document_ptr->writeCountImpl(out, count, context);
        return F::sequenceBeginWriteImpl(out, count, context);
    } else
        LO6RS_FAIL(context, CError("missing native Text collection policy"));
}
template <NativeSequence F>
CResult<std::monostate> sequence_item_begin_impl(std::ostream& out, const CContext& c,
                                                 std::size_t index,
                                                 CCallStackDebugContext& context) {
    if (const auto* policy_ptr = sequence_policy<F>(c))
        return policy_ptr->itemBeginWriteImpl(out, c, index, context);
    return std::monostate{};
}
template <NativeSequence F>
CResult<std::monostate> sequence_item_end_impl(std::ostream& out, const CContext& c,
                                               CCallStackDebugContext& context) {
    if (const auto* policy_ptr = sequence_policy<F>(c))
        return policy_ptr->itemEndWriteImpl(out, c, context);
    return std::monostate{};
}
template <NativeSequence F>
CResult<std::monostate> sequence_end_impl(std::ostream& out, const CContext& c,
                                          CCallStackDebugContext& context) {
    if (const auto* policy_ptr = sequence_policy<F>(c))
        return policy_ptr->endWriteImpl(out, c, context);
    return std::monostate{};
}
/// A format may explicitly supply a result-native collection policy. Never
/// infer this capability from legacy hooks inherited by a custom format.
template <NativeSequence F> const CSequenceResultCodec& native_sequence_result_codec() {
    static constexpr CSequenceResultCodec codec{sequence_reader_impl<F>, sequence_begin_impl<F>,
                                                sequence_item_begin_impl<F>,
                                                sequence_item_end_impl<F>, sequence_end_impl<F>};
    return codec;
}
template <class Reader>
auto read_framed_item_impl(CSequenceReader& pair, Reader read, const CContext& item,
                           const char* operation, const char* missing, CCallStackDebugContext& ctx)
    -> decltype(read(item)) {
    using Result = decltype(read(item));
    CCallStackDebugContext::CFrame frame(ctx, {operation});
    auto more = pair.nextImpl(ctx);
    if (more.encounteredError())
        return Result::propagateFailure(more);
    if (!more.value())
        LO6RS_FAIL(ctx, CError(missing));
    auto begin = pair.beginItemImpl(ctx);
    if (begin.encounteredError())
        return Result::propagateFailure(begin);
    auto payload = read(item);
    if (payload.encounteredError())
        return payload;
    auto end = pair.itemImpl(ctx);
    if (end.encounteredError())
        return Result::propagateFailure(end);
    return payload;
}
inline bool has_result_sequence(const CFormat& f, const CContext& c) {
    return context_execution(c).m_pStreamCollections || f.m_pResultSequence;
}
inline CResult<CSequenceReader> sequence_reader_impl(std::istream& in, const CFormat& f,
                                                     std::size_t limit, const CContext& c,
                                                     CCallStackDebugContext& context) {
    if (context_execution(c).m_pStreamCollections)
        return CSequenceReader::createConfiguredImpl(in, limit, c, context);
    if (f.m_pResultSequence)
        return f.m_pResultSequence->m_pRead(in, limit, c, context);
    LO6RS_FAIL(context, CError("format has no result-native collection grammar"));
}
inline CResult<std::monostate> sequence_begin_impl(std::ostream& out, const CFormat& f,
                                                   std::size_t count, const CContext& c,
                                                   CCallStackDebugContext& context) {
    if (count > c.limits().m_maxCollection)
        LO6RS_FAIL(context, CError("collection limit exceeded"));
    if (auto* policy_ptr = context_execution(c).m_pStreamCollections)
        return policy_ptr->beginWriteImpl(out, count, c, context);
    if (f.m_pResultSequence)
        return f.m_pResultSequence->m_pBegin(out, count, c, context);
    LO6RS_FAIL(context, CError("format has no result-native collection grammar"));
}
inline CResult<std::monostate> sequence_item_begin_impl(std::ostream& out, const CFormat& f,
                                                        const CContext& c, std::size_t index,
                                                        CCallStackDebugContext& context) {
    if (auto* policy_ptr = context_execution(c).m_pStreamCollections)
        return policy_ptr->itemBeginWriteImpl(out, c, index, context);
    if (f.m_pResultSequence)
        return f.m_pResultSequence->m_pItemBegin(out, c, index, context);
    LO6RS_FAIL(context, CError("format has no result-native collection grammar"));
}
inline CResult<std::monostate> sequence_item_end_impl(std::ostream& out, const CFormat& f,
                                                      const CContext& c,
                                                      CCallStackDebugContext& context) {
    if (auto* policy_ptr = context_execution(c).m_pStreamCollections)
        return policy_ptr->itemEndWriteImpl(out, c, context);
    if (f.m_pResultSequence)
        return f.m_pResultSequence->m_pItemEnd(out, c, context);
    LO6RS_FAIL(context, CError("format has no result-native collection grammar"));
}
inline CResult<std::monostate> sequence_end_impl(std::ostream& out, const CFormat& f,
                                                 const CContext& c,
                                                 CCallStackDebugContext& context) {
    if (auto* policy_ptr = context_execution(c).m_pStreamCollections)
        return policy_ptr->endWriteImpl(out, c, context);
    if (f.m_pResultSequence)
        return f.m_pResultSequence->m_pEnd(out, c, context);
    LO6RS_FAIL(context, CError("format has no result-native collection grammar"));
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <class F> void sequence_begin(std::ostream& out, std::size_t count, const CContext& c) {
    CCallStackDebugContext context;
    if constexpr (NativeSequence<F>)
        (void)legacy_result_value(sequence_begin_impl<F>(out, count, c, context));
    else if (auto* collection_ptr = context_execution(c).m_pStreamCollections)
        (void)legacy_result_value(collection_ptr->beginWriteImpl(out, count, c, context));
    else if constexpr (requires { F::sequenceBeginContextWrite(out, count, c); })
        F::sequenceBeginContextWrite(out, count, c);
    else
        F::sequenceBeginWrite(out, count);
}
/// @exceptionsonly
template <class F> std::size_t sequence_count(std::istream& in, const CContext& c) {
    if constexpr (std::same_as<F, CBinary>)
        if (detail::context_execution(c).m_pBinaryDocument)
            return detail::context_execution(c).m_pBinaryDocument->readCount(in);
    if constexpr (requires { F::sequenceBeginContextRead(in, c); })
        return F::sequenceBeginContextRead(in, c);
    else
        return F::sequenceBeginRead(in);
}
/// @exceptionsonly
template <class F>
CSequenceReader sequence_reader(std::istream& in, std::size_t limit, const CContext& c) {
    CCallStackDebugContext context;
    if constexpr (NativeSequence<F>)
        return legacy_result_value(sequence_reader_impl<F>(in, limit, c, context));
    if (context_execution(c).m_pStreamCollections)
        return legacy_result_value(CSequenceReader::createConfiguredImpl(in, limit, c, context));
    bool (*has_item_ptr)(std::istream&) = nullptr;
    if constexpr (requires { &F::sequenceHasItem; })
        has_item_ptr = &F::sequenceHasItem;
    void (*prefix_ptr)(std::istream&, const CContext&, std::size_t) = nullptr;
    if constexpr (requires(std::istream& s, const CContext& ctx, std::size_t i) {
                      F::sequenceItemPrefixRead(s, ctx, i);
                  })
        prefix_ptr = [](std::istream& s, const CContext& ctx, std::size_t i) {
            F::sequenceItemPrefixRead(s, ctx, i);
        };
    return legacy_result_value(CSequenceReader::createLegacyImpl(
        in, limit, sequence_count<F>(in, c), has_item_ptr, F::sequenceItemRead, F::sequenceEndRead,
        &c, prefix_ptr, context));
}
/// @exceptionsonly
template <class F>
void sequence_item_begin(std::ostream& out, const CContext& c, std::size_t index) {
    if constexpr (NativeSequence<F>) {
        CCallStackDebugContext context;
        (void)legacy_result_value(sequence_item_begin_impl<F>(out, c, index, context));
        return;
    }
    if (detail::context_execution(c).m_pStreamCollections) {
        detail::context_execution(c).m_pStreamCollections->itemBeginWrite(out, c, index);
        return;
    }
    if constexpr (requires { &F::sequenceItemBeginWrite; })
        F::sequenceItemBeginWrite(out);
    if constexpr (requires { F::sequenceItemPrefixWrite(out, c, index); })
        F::sequenceItemPrefixWrite(out, c, index);
}
/// @exceptionsonly
template <class F> void sequence_item_end(std::ostream& out, const CContext& c) {
    if constexpr (NativeSequence<F>) {
        CCallStackDebugContext context;
        (void)legacy_result_value(sequence_item_end_impl<F>(out, c, context));
        return;
    }
    if (detail::context_execution(c).m_pStreamCollections)
        detail::context_execution(c).m_pStreamCollections->itemEndWrite(out, c);
    else
        F::sequenceItemWrite(out);
}
/// @exceptionsonly
template <class F> void sequence_end(std::ostream& out, const CContext& c) {
    if constexpr (NativeSequence<F>) {
        CCallStackDebugContext context;
        (void)legacy_result_value(sequence_end_impl<F>(out, c, context));
        return;
    }
    if (detail::context_execution(c).m_pStreamCollections)
        detail::context_execution(c).m_pStreamCollections->endWrite(out, c);
    else
        F::sequenceEndWrite(out);
}
} // namespace detail
namespace detail {
/// @exceptionsonly
inline CSequenceReader sequence_reader(std::istream& in, const CFormat& f, std::size_t limit,
                                       const CContext& c) {
    CCallStackDebugContext context;
    if (has_result_sequence(f, c))
        return legacy_result_value(sequence_reader_impl(in, f, limit, c, context));
    const auto count =
        f.m_type == ilcpl::type_id<CBinary>() && context_execution(c).m_pBinaryDocument
            ? context_execution(c).m_pBinaryDocument->readCount(in)
        : f.m_pSequenceBeginContextRead ? f.m_pSequenceBeginContextRead(in, c)
                                        : f.m_pSequenceBeginRead(in);
    return legacy_result_value(CSequenceReader::createLegacyImpl(
        in, limit, count, f.m_pSequenceHasItem, f.m_pSequenceItemRead, f.m_pSequenceEndRead, &c,
        f.m_pSequenceItemPrefixRead, context));
}
/// @exceptionsonly
inline void sequence_begin(std::ostream& out, const CFormat& f, std::size_t count,
                           const CContext& c) {
    if (has_result_sequence(f, c)) {
        CCallStackDebugContext context;
        (void)legacy_result_value(sequence_begin_impl(out, f, count, c, context));
    } else if (f.m_type == ilcpl::type_id<CBinary>() &&
               detail::context_execution(c).m_pBinaryDocument)
        detail::context_execution(c).m_pBinaryDocument->writeCount(out, count);
    else if (f.m_pSequenceBeginContextWrite)
        f.m_pSequenceBeginContextWrite(out, count, c);
    else
        f.m_pSequenceBeginWrite(out, count);
}
/// @exceptionsonly
inline void sequence_item_begin(std::ostream& out, const CFormat& f, const CContext& c,
                                std::size_t index) {
    if (has_result_sequence(f, c)) {
        CCallStackDebugContext context;
        (void)legacy_result_value(sequence_item_begin_impl(out, f, c, index, context));
        return;
    }
    if (f.m_pSequenceItemBeginWrite)
        f.m_pSequenceItemBeginWrite(out);
    if (f.m_pSequenceItemPrefixWrite)
        f.m_pSequenceItemPrefixWrite(out, c, index);
}
/// @exceptionsonly
inline void sequence_item_end(std::ostream& out, const CFormat& f, const CContext& c) {
    if (has_result_sequence(f, c)) {
        CCallStackDebugContext context;
        (void)legacy_result_value(sequence_item_end_impl(out, f, c, context));
    } else
        f.m_pSequenceItemWrite(out);
}
/// @exceptionsonly
inline void sequence_end(std::ostream& out, const CFormat& f, const CContext& c) {
    if (has_result_sequence(f, c)) {
        CCallStackDebugContext context;
        (void)legacy_result_value(sequence_end_impl(out, f, c, context));
    } else
        f.m_pSequenceEndWrite(out);
}
#endif // LO6RS_HAS_EXCEPTIONS
} // namespace detail
} // namespace lo6rs::serialization
