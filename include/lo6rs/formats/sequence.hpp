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
    bool m_probe{};

public:
    CSequenceReader(std::istream& in, std::size_t limit, std::size_t count,
                   bool (*pHasItem)(std::istream&), void (*pItem)(std::istream&),
                   void (*pEnd)(std::istream&), const CContext* pContext = nullptr,
                   void (*pPrefix)(std::istream&, const CContext&, std::size_t) = nullptr)
        : m_in(in), m_count(count), m_limit(limit), m_pHasItem(pHasItem), m_pItem(pItem), m_pEnd(pEnd),
          m_pContext(pContext), m_pPrefix(pPrefix) {
        if (!m_pHasItem && m_count > m_limit)
            throw CError("collection limit exceeded");
    }
    CSequenceReader(std::istream& in, std::size_t limit, const CContext& context)
        : m_in(in), m_count(0), m_limit(limit), m_pHasItem(nullptr), m_pItem(nullptr), m_pEnd(nullptr),
          m_pContext(&context), m_pCollection(context.m_pStreamCollections) {
        auto count = m_pCollection->begin_read(in, context);
        m_probe = !count;
        m_count = count.value_or(0);
        if (!m_probe && m_count > m_limit)
            throw CError("collection limit exceeded");
    }
    std::size_t reserveHint() const {
        return (m_pCollection ? m_probe : m_pHasItem != nullptr) ? 0 : m_count;
    }
    bool next() {
        const bool more =
            m_pCollection ? (m_probe ? m_pCollection->hasItem(m_in, *m_pContext) : m_consumed < m_count)
                        : (m_pHasItem ? m_pHasItem(m_in) : m_consumed < m_count);
        if (!more)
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
            m_pCollection->end_read(m_in, *m_pContext);
        else
            m_pEnd(m_in);
    }
};
template <class F> void sequence_begin(std::ostream& out, std::size_t count, const CContext& c) {
    if (c.m_pStreamCollections) {
        c.m_pStreamCollections->begin_write(out, count, c);
        return;
    }
    if constexpr (std::same_as<F, CBinary>)
        if (c.m_pBinaryDocument) {
            c.m_pBinaryDocument->writeCount(out, count);
            return;
        }
    if constexpr (requires { F::sequence_begin_context_write(out, count, c); })
        F::sequence_begin_context_write(out, count, c);
    else
        F::sequence_begin_write(out, count);
}
template <class F> std::size_t sequence_count(std::istream& in, const CContext& c) {
    if constexpr (std::same_as<F, CBinary>)
        if (c.m_pBinaryDocument)
            return c.m_pBinaryDocument->readCount(in);
    if constexpr (requires { F::sequence_begin_context_read(in, c); })
        return F::sequence_begin_context_read(in, c);
    else
        return F::sequence_begin_read(in);
}
template <class F>
CSequenceReader sequence_reader(std::istream& in, std::size_t limit, const CContext& c) {
    if (c.m_pStreamCollections)
        return {in, limit, c};
    bool (*pHasItem)(std::istream&) = nullptr;
    if constexpr (requires { &F::sequence_has_item; })
        pHasItem = &F::sequence_has_item;
    void (*pPrefix)(std::istream&, const CContext&, std::size_t) = nullptr;
    if constexpr (requires(std::istream& s, const CContext& ctx, std::size_t i) {
                      F::sequence_item_prefix_read(s, ctx, i);
                  })
        pPrefix = [](std::istream& s, const CContext& ctx, std::size_t i) {
            F::sequence_item_prefix_read(s, ctx, i);
        };
    return {
        in, limit, sequence_count<F>(in, c), pHasItem, F::sequence_item_read, F::sequence_end_read,
        &c, pPrefix};
}
template <class F>
void sequence_item_begin(std::ostream& out, const CContext& c, std::size_t index) {
    if (c.m_pStreamCollections) {
        c.m_pStreamCollections->itemBeginWrite(out, c, index);
        return;
    }
    if constexpr (requires { &F::sequence_item_begin_write; })
        F::sequence_item_begin_write(out);
    if constexpr (requires { F::sequence_item_prefix_write(out, c, index); })
        F::sequence_item_prefix_write(out, c, index);
}
template <class F> void sequence_item_end(std::ostream& out, const CContext& c) {
    if (c.m_pStreamCollections)
        c.m_pStreamCollections->itemEndWrite(out, c);
    else
        F::sequence_item_write(out);
}
template <class F> void sequence_end(std::ostream& out, const CContext& c) {
    if (c.m_pStreamCollections)
        c.m_pStreamCollections->end_write(out, c);
    else
        F::sequence_end_write(out);
}
} // namespace detail
namespace detail {
inline CSequenceReader sequence_reader(std::istream& in, const CFormat& f, std::size_t limit,
                                      const CContext& c) {
    if (c.m_pStreamCollections)
        return {in, limit, c};
    return {in,
            limit,
            f.type == typeid(CBinary) && c.m_pBinaryDocument ? c.m_pBinaryDocument->readCount(in)
            : f.m_pSequenceBeginContextRead               ? f.m_pSequenceBeginContextRead(in, c)
                                                          : f.sequence_begin_read(in),
            f.sequence_has_item,
            f.sequence_item_read,
            f.sequence_end_read,
            &c,
            f.m_pSequenceItemPrefixRead};
}
inline void sequence_begin(std::ostream& out, const CFormat& f, std::size_t count,
                           const CContext& c) {
    if (c.m_pStreamCollections)
        c.m_pStreamCollections->begin_write(out, count, c);
    else if (f.type == typeid(CBinary) && c.m_pBinaryDocument)
        c.m_pBinaryDocument->writeCount(out, count);
    else if (f.m_pSequenceBeginContextWrite)
        f.m_pSequenceBeginContextWrite(out, count, c);
    else
        f.sequence_begin_write(out, count);
}
inline void sequence_item_begin(std::ostream& out, const CFormat& f, const CContext& c,
                                std::size_t index) {
    if (c.m_pStreamCollections) {
        c.m_pStreamCollections->itemBeginWrite(out, c, index);
        return;
    }
    if (f.sequence_item_begin_write)
        f.sequence_item_begin_write(out);
    if (f.m_pSequenceItemPrefixWrite)
        f.m_pSequenceItemPrefixWrite(out, c, index);
}
inline void sequence_item_end(std::ostream& out, const CFormat& f, const CContext& c) {
    if (c.m_pStreamCollections)
        c.m_pStreamCollections->itemEndWrite(out, c);
    else
        f.sequence_item_write(out);
}
inline void sequence_end(std::ostream& out, const CFormat& f, const CContext& c) {
    if (c.m_pStreamCollections)
        c.m_pStreamCollections->end_write(out, c);
    else
        f.sequence_end_write(out);
}
} // namespace detail
} // namespace lo6rs::serialization
