/** @file
 * @brief Collection cursor and static/runtime framing dispatch.
 */
#pragma once
#include <lo6rs/formats/descriptor.hpp>
#include <lo6rs/formats/binary.hpp>

namespace lo6rs::serialization {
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
    bool (*m_pHasItem)(std::istream&);
    void (*m_pItem)(std::istream&);
    void (*m_pEnd)(std::istream&);
    const CContext* m_pContext{};
    void (*m_pPrefix)(std::istream&, const CContext&, std::size_t){};
    const CStreamCollectionAccess* m_pCollection{};
    bool m_bProbe{};

public:
    CSequenceReader(std::istream& in, std::size_t limit, std::size_t count,
                    bool (*has_item_ptr)(std::istream&), void (*item_ptr)(std::istream&),
                    void (*end_ptr)(std::istream&), const CContext* context_ptr = nullptr,
                    void (*prefix_ptr)(std::istream&, const CContext&, std::size_t) = nullptr)
        : m_in(in), m_count(count), m_limit(limit), m_pHasItem(has_item_ptr), m_pItem(item_ptr),
          m_pEnd(end_ptr), m_pContext(context_ptr), m_pPrefix(prefix_ptr) {
        if (!m_pHasItem && m_count > m_limit)
            throw CError("collection limit exceeded");
    }
    CSequenceReader(std::istream& in, std::size_t limit, const CContext& context)
        : m_in(in), m_count(0), m_limit(limit), m_pHasItem(nullptr), m_pItem(nullptr),
          m_pEnd(nullptr), m_pContext(&context),
          m_pCollection(detail::context_execution(context).m_pStreamCollections) {
        auto count = m_pCollection->beginRead(in, context);
        m_bProbe = !count;
        m_count = count.value_or(0);
        if (!m_bProbe && m_count > m_limit)
            throw CError("collection limit exceeded");
    }
    std::size_t reserveHint() const {
        return (m_pCollection ? m_bProbe : m_pHasItem != nullptr) ? 0 : m_count;
    }
    bool next() {
        const bool more_bool =
            m_pCollection
                ? (m_bProbe ? m_pCollection->hasItem(m_in, *m_pContext) : m_consumed < m_count)
                : (m_pHasItem ? m_pHasItem(m_in) : m_consumed < m_count);
        if (!more_bool)
            return false;
        if (m_consumed >= m_limit)
            throw CError("collection limit exceeded");
        return true;
    }
    // Kept separate from next(): next() also probes for excess items in finish().
    void beginItem() {
        if (m_pCollection)
            m_pCollection->itemBeginRead(m_in, *m_pContext, m_consumed);
        else if (m_pPrefix)
            m_pPrefix(m_in, *m_pContext, m_consumed);
    }
    void item() {
        if (m_pCollection)
            m_pCollection->itemEndRead(m_in, *m_pContext);
        else
            m_pItem(m_in);
        ++m_consumed;
    }
    void finish() {
        if (next())
            throw CError("unexpected extra sequence item");
        if (m_pCollection)
            m_pCollection->endRead(m_in, *m_pContext);
        else
            m_pEnd(m_in);
    }
};
template <class F> void sequence_begin(std::ostream& out, std::size_t count, const CContext& c) {
    if (detail::context_execution(c).m_pStreamCollections) {
        detail::context_execution(c).m_pStreamCollections->beginWrite(out, count, c);
        return;
    }
    if constexpr (std::same_as<F, CBinary>)
        if (detail::context_execution(c).m_pBinaryDocument) {
            detail::context_execution(c).m_pBinaryDocument->writeCount(out, count);
            return;
        }
    if constexpr (requires { F::sequenceBeginContextWrite(out, count, c); })
        F::sequenceBeginContextWrite(out, count, c);
    else
        F::sequenceBeginWrite(out, count);
}
template <class F> std::size_t sequence_count(std::istream& in, const CContext& c) {
    if constexpr (std::same_as<F, CBinary>)
        if (detail::context_execution(c).m_pBinaryDocument)
            return detail::context_execution(c).m_pBinaryDocument->readCount(in);
    if constexpr (requires { F::sequenceBeginContextRead(in, c); })
        return F::sequenceBeginContextRead(in, c);
    else
        return F::sequenceBeginRead(in);
}
template <class F>
CSequenceReader sequence_reader(std::istream& in, std::size_t limit, const CContext& c) {
    if (detail::context_execution(c).m_pStreamCollections)
        return {in, limit, c};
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
    return {in,
            limit,
            sequence_count<F>(in, c),
            has_item_ptr,
            F::sequenceItemRead,
            F::sequenceEndRead,
            &c,
            prefix_ptr};
}
template <class F>
void sequence_item_begin(std::ostream& out, const CContext& c, std::size_t index) {
    if (detail::context_execution(c).m_pStreamCollections) {
        detail::context_execution(c).m_pStreamCollections->itemBeginWrite(out, c, index);
        return;
    }
    if constexpr (requires { &F::sequenceItemBeginWrite; })
        F::sequenceItemBeginWrite(out);
    if constexpr (requires { F::sequenceItemPrefixWrite(out, c, index); })
        F::sequenceItemPrefixWrite(out, c, index);
}
template <class F> void sequence_item_end(std::ostream& out, const CContext& c) {
    if (detail::context_execution(c).m_pStreamCollections)
        detail::context_execution(c).m_pStreamCollections->itemEndWrite(out, c);
    else
        F::sequenceItemWrite(out);
}
template <class F> void sequence_end(std::ostream& out, const CContext& c) {
    if (detail::context_execution(c).m_pStreamCollections)
        detail::context_execution(c).m_pStreamCollections->endWrite(out, c);
    else
        F::sequenceEndWrite(out);
}
} // namespace detail
namespace detail {
inline CSequenceReader sequence_reader(std::istream& in, const CFormat& f, std::size_t limit,
                                       const CContext& c) {
    if (detail::context_execution(c).m_pStreamCollections)
        return {in, limit, c};
    return {in,
            limit,
            f.m_type == ilcpl::type_id<CBinary>() && detail::context_execution(c).m_pBinaryDocument
                ? detail::context_execution(c).m_pBinaryDocument->readCount(in)
            : f.m_pSequenceBeginContextRead ? f.m_pSequenceBeginContextRead(in, c)
                                            : f.m_pSequenceBeginRead(in),
            f.m_pSequenceHasItem,
            f.m_pSequenceItemRead,
            f.m_pSequenceEndRead,
            &c,
            f.m_pSequenceItemPrefixRead};
}
inline void sequence_begin(std::ostream& out, const CFormat& f, std::size_t count,
                           const CContext& c) {
    if (detail::context_execution(c).m_pStreamCollections)
        detail::context_execution(c).m_pStreamCollections->beginWrite(out, count, c);
    else if (f.m_type == ilcpl::type_id<CBinary>() &&
             detail::context_execution(c).m_pBinaryDocument)
        detail::context_execution(c).m_pBinaryDocument->writeCount(out, count);
    else if (f.m_pSequenceBeginContextWrite)
        f.m_pSequenceBeginContextWrite(out, count, c);
    else
        f.m_pSequenceBeginWrite(out, count);
}
inline void sequence_item_begin(std::ostream& out, const CFormat& f, const CContext& c,
                                std::size_t index) {
    if (detail::context_execution(c).m_pStreamCollections) {
        detail::context_execution(c).m_pStreamCollections->itemBeginWrite(out, c, index);
        return;
    }
    if (f.m_pSequenceItemBeginWrite)
        f.m_pSequenceItemBeginWrite(out);
    if (f.m_pSequenceItemPrefixWrite)
        f.m_pSequenceItemPrefixWrite(out, c, index);
}
inline void sequence_item_end(std::ostream& out, const CFormat& f, const CContext& c) {
    if (detail::context_execution(c).m_pStreamCollections)
        detail::context_execution(c).m_pStreamCollections->itemEndWrite(out, c);
    else
        f.m_pSequenceItemWrite(out);
}
inline void sequence_end(std::ostream& out, const CFormat& f, const CContext& c) {
    if (detail::context_execution(c).m_pStreamCollections)
        detail::context_execution(c).m_pStreamCollections->endWrite(out, c);
    else
        f.m_pSequenceEndWrite(out);
}
} // namespace detail
} // namespace lo6rs::serialization
