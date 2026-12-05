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
    std::istream& in_;
    std::size_t count_, m_limit, m_consumed{};
    bool (*has_item_)(std::istream&);
    void (*m_item)(std::istream&);
    void (*m_end)(std::istream&);
    const Context* context_{};
    void (*prefix_)(std::istream&, const Context&, std::size_t){};
    const CStreamCollectionAccess* collection_{};
    bool m_probe{};

public:
    CSequenceReader(std::istream& in, std::size_t limit, std::size_t count,
                   bool (*has_item)(std::istream&), void (*item)(std::istream&),
                   void (*end)(std::istream&), const Context* context = nullptr,
                   void (*prefix)(std::istream&, const Context&, std::size_t) = nullptr)
        : in_(in), count_(count), m_limit(limit), has_item_(has_item), m_item(item), m_end(end),
          context_(context), prefix_(prefix) {
        if (!has_item_ && count_ > m_limit)
            throw Error("collection limit exceeded");
    }
    CSequenceReader(std::istream& in, std::size_t limit, const Context& context)
        : in_(in), count_(0), m_limit(limit), has_item_(nullptr), m_item(nullptr), m_end(nullptr),
          context_(&context), collection_(context.stream_collections) {
        auto count = collection_->begin_read(in, context);
        m_probe = !count;
        count_ = count.value_or(0);
        if (!m_probe && count_ > m_limit)
            throw Error("collection limit exceeded");
    }
    std::size_t reserve_hint() const {
        return (collection_ ? m_probe : has_item_ != nullptr) ? 0 : count_;
    }
    bool next() {
        const bool more =
            collection_ ? (m_probe ? collection_->has_item(in_, *context_) : m_consumed < count_)
                        : (has_item_ ? has_item_(in_) : m_consumed < count_);
        if (!more)
            return false;
        if (m_consumed >= m_limit)
            throw Error("collection limit exceeded");
        return true;
    }
    // Kept separate from next(): next() also probes for excess items in finish().
    void begin_item() {
        if (collection_)
            collection_->item_begin_read(in_, *context_, m_consumed);
        else if (prefix_)
            prefix_(in_, *context_, m_consumed);
    }
    void item() {
        if (collection_)
            collection_->item_end_read(in_, *context_);
        else
            m_item(in_);
        ++m_consumed;
    }
    void finish() {
        if (next())
            throw Error("unexpected extra sequence item");
        if (collection_)
            collection_->end_read(in_, *context_);
        else
            m_end(in_);
    }
};
template <class F> void sequence_begin(std::ostream& out, std::size_t count, const Context& c) {
    if (c.stream_collections) {
        c.stream_collections->begin_write(out, count, c);
        return;
    }
    if constexpr (std::same_as<F, Binary>)
        if (c.binary_document) {
            c.binary_document->write_count(out, count);
            return;
        }
    if constexpr (requires { F::sequence_begin_context_write(out, count, c); })
        F::sequence_begin_context_write(out, count, c);
    else
        F::sequence_begin_write(out, count);
}
template <class F> std::size_t sequence_count(std::istream& in, const Context& c) {
    if constexpr (std::same_as<F, Binary>)
        if (c.binary_document)
            return c.binary_document->read_count(in);
    if constexpr (requires { F::sequence_begin_context_read(in, c); })
        return F::sequence_begin_context_read(in, c);
    else
        return F::sequence_begin_read(in);
}
template <class F>
CSequenceReader sequence_reader(std::istream& in, std::size_t limit, const Context& c) {
    if (c.stream_collections)
        return {in, limit, c};
    bool (*has_item)(std::istream&) = nullptr;
    if constexpr (requires { &F::sequence_has_item; })
        has_item = &F::sequence_has_item;
    void (*prefix)(std::istream&, const Context&, std::size_t) = nullptr;
    if constexpr (requires(std::istream& s, const Context& ctx, std::size_t i) {
                      F::sequence_item_prefix_read(s, ctx, i);
                  })
        prefix = [](std::istream& s, const Context& ctx, std::size_t i) {
            F::sequence_item_prefix_read(s, ctx, i);
        };
    return {
        in, limit, sequence_count<F>(in, c), has_item, F::sequence_item_read, F::sequence_end_read,
        &c, prefix};
}
template <class F>
void sequence_item_begin(std::ostream& out, const Context& c, std::size_t index) {
    if (c.stream_collections) {
        c.stream_collections->item_begin_write(out, c, index);
        return;
    }
    if constexpr (requires { &F::sequence_item_begin_write; })
        F::sequence_item_begin_write(out);
    if constexpr (requires { F::sequence_item_prefix_write(out, c, index); })
        F::sequence_item_prefix_write(out, c, index);
}
template <class F> void sequence_item_end(std::ostream& out, const Context& c) {
    if (c.stream_collections)
        c.stream_collections->item_end_write(out, c);
    else
        F::sequence_item_write(out);
}
template <class F> void sequence_end(std::ostream& out, const Context& c) {
    if (c.stream_collections)
        c.stream_collections->end_write(out, c);
    else
        F::sequence_end_write(out);
}
} // namespace detail
namespace detail {
inline CSequenceReader sequence_reader(std::istream& in, const Format& f, std::size_t limit,
                                      const Context& c) {
    if (c.stream_collections)
        return {in, limit, c};
    return {in,
            limit,
            f.type == typeid(Binary) && c.binary_document ? c.binary_document->read_count(in)
            : f.sequence_begin_context_read               ? f.sequence_begin_context_read(in, c)
                                                          : f.sequence_begin_read(in),
            f.sequence_has_item,
            f.sequence_item_read,
            f.sequence_end_read,
            &c,
            f.sequence_item_prefix_read};
}
inline void sequence_begin(std::ostream& out, const Format& f, std::size_t count,
                           const Context& c) {
    if (c.stream_collections)
        c.stream_collections->begin_write(out, count, c);
    else if (f.type == typeid(Binary) && c.binary_document)
        c.binary_document->write_count(out, count);
    else if (f.sequence_begin_context_write)
        f.sequence_begin_context_write(out, count, c);
    else
        f.sequence_begin_write(out, count);
}
inline void sequence_item_begin(std::ostream& out, const Format& f, const Context& c,
                                std::size_t index) {
    if (c.stream_collections) {
        c.stream_collections->item_begin_write(out, c, index);
        return;
    }
    if (f.sequence_item_begin_write)
        f.sequence_item_begin_write(out);
    if (f.sequence_item_prefix_write)
        f.sequence_item_prefix_write(out, c, index);
}
inline void sequence_item_end(std::ostream& out, const Format& f, const Context& c) {
    if (c.stream_collections)
        c.stream_collections->item_end_write(out, c);
    else
        f.sequence_item_write(out);
}
inline void sequence_end(std::ostream& out, const Format& f, const Context& c) {
    if (c.stream_collections)
        c.stream_collections->end_write(out, c);
    else
        f.sequence_end_write(out);
}
} // namespace detail
} // namespace lo6rs::serialization
