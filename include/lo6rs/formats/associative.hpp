/** @file
 * @brief Deterministic associative collection traversal and native map codecs.
 */
#pragma once
#include <lo6rs/formats/collection_codecs.hpp>
#include <lo6rs/formats/factory.hpp>

namespace lo6rs::serialization {
namespace detail {
// Use immutable, totally ordered value keys. In particular, floating point
// NaNs, references, mutable object keys and identity-dependent comparators are
// not safe portable associative identities.
template <class K>
concept AssociativeKey = std::integral<K> || std::is_enum_v<K> || std::same_as<K, std::string> ||
                         std::same_as<K, memory::String> || std::same_as<K, std::pmr::string>;
template <class A, class K, class V>
concept AssociativeAllocator =
    std::default_initializable<A> && (std::allocator_traits<A>::is_always_equal::value ||
                                      memory::is_pmr_allocator<A, std::pair<const K, V>>);
template <class M> M make_associative() {
    if constexpr (memory::is_pmr_value<M>)
        return M(memory::resource());
    else
        return M{};
}
template <class M> constexpr bool ordered_associative = requires { typename M::key_compare; };
template <class M> auto sorted_entries(const M& values) {
    memory::Vector<const typename M::value_type*> result;
    result.reserve(values.size());
    for (const auto& entry : values)
        result.push_back(&entry);
    if constexpr (!ordered_associative<M>)
        std::sort(result.begin(), result.end(), [](auto a, auto b) {
            return std::less<typename M::key_type>{}(a->first, b->first);
        });
    return result;
}
// Map framing is shared by the native and descriptor-directed result paths.
// Callbacks receive the same active diagnostic context as the enclosing operation.
template <class M, class KeyWriter, class ValueWriter>
CResult<std::monostate> write_associative_impl(std::ostream& out, const M& values, const CFormat& f,
    const CContext& c, KeyWriter key, ValueWriter value, CCallStackDebugContext& ctx) {
    using Status = CResult<std::monostate>;
    CCallStackDebugContext::CFrame frame(ctx, {"write associative collection", {}, std::string(c.field().m_name)});
    if (values.size() > c.limits().m_maxCollection ||
        (!values.empty() && c.limits().m_maxCollection < 2))
        LO6RS_FAIL(ctx, CError("associative collection limit exceeded"));
    auto entry = c.sequenceElementImpl(ctx);
    if (entry.encounteredError())
        return Status::propagateFailure(entry);
    auto item = entry.value().sequenceElementImpl(ctx);
    if (item.encounteredError())
        return Status::propagateFailure(item);
    auto opening = sequence_begin_impl(out, f, values.size(), c, ctx);
    if (opening.encounteredError())
        return opening;
    std::size_t index = 0;
    for (auto p : sorted_entries(values)) {
        CCallStackDebugContext::CFrame entry_frame(ctx, {"write associative entry " + std::to_string(index)});
        auto outer_begin = sequence_item_begin_impl(out, f, c, index++, ctx);
        if (outer_begin.encounteredError())
            return outer_begin;
        auto pair_begin = sequence_begin_impl(out, f, 2, entry.value(), ctx);
        if (pair_begin.encounteredError())
            return pair_begin;
        auto write_item = [&](std::size_t ordinal, auto&& action) -> Status {
            CCallStackDebugContext::CFrame item_frame(ctx, {ordinal == 0 ? "write associative key" : "write associative value"});
            auto begin = sequence_item_begin_impl(out, f, entry.value(), ordinal, ctx);
            if (begin.encounteredError())
                return begin;
            auto payload = action();
            if (payload.encounteredError())
                return payload;
            return sequence_item_end_impl(out, f, entry.value(), ctx);
        };
        auto first = write_item(0, [&] { return key(p->first, item.value()); });
        if (first.encounteredError())
            return first;
        auto second = write_item(1, [&] { return value(p->second, item.value()); });
        if (second.encounteredError())
            return second;
        auto pair_end = sequence_end_impl(out, f, entry.value(), ctx);
        if (pair_end.encounteredError())
            return pair_end;
        auto outer_end = sequence_item_end_impl(out, f, c, ctx);
        if (outer_end.encounteredError())
            return outer_end;
    }
    return sequence_end_impl(out, f, c, ctx);
}
template <class Reader>
auto read_associative_item_impl(CSequenceReader& pair, Reader read, const CContext& item,
    const char* operation, const char* missing, CCallStackDebugContext& ctx) -> decltype(read(item)) {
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
template <class KeyReader, class ValueReader, class Insert>
CResult<std::monostate> read_associative_impl(std::istream& in, const CFormat& f, const CContext& c,
    KeyReader key, ValueReader value, Insert insert, CCallStackDebugContext& ctx) {
    using Status = CResult<std::monostate>;
    CCallStackDebugContext::CFrame frame(ctx, {"read associative collection", {}, std::string(c.field().m_name)});
    auto entry = c.sequenceElementImpl(ctx);
    if (entry.encounteredError())
        return Status::propagateFailure(entry);
    auto item = entry.value().sequenceElementImpl(ctx);
    if (item.encounteredError())
        return Status::propagateFailure(item);
    auto opened = sequence_reader_impl(in, f, c.limits().m_maxCollection, c, ctx);
    if (opened.encounteredError())
        return Status::propagateFailure(opened);
    auto outer = ::lo6rs::detail::take_fresh_success(std::move(opened));
    std::size_t index = 0;
    for (;;) {
        auto more = outer.nextImpl(ctx);
        if (more.encounteredError())
            return Status::propagateFailure(more);
        if (!more.value())
            break;
        CCallStackDebugContext::CFrame entry_frame(ctx, {"read associative entry " + std::to_string(index++)});
        auto outer_begin = outer.beginItemImpl(ctx);
        if (outer_begin.encounteredError())
            return outer_begin;
        if (c.limits().m_maxCollection < 2)
            LO6RS_FAIL(ctx, CError("associative entry limit exceeded"));
        auto pair_opened = sequence_reader_impl(in, f, 2, entry.value(), ctx);
        if (pair_opened.encounteredError())
            return Status::propagateFailure(pair_opened);
        auto pair = ::lo6rs::detail::take_fresh_success(std::move(pair_opened));
        auto k = read_associative_item_impl(pair, key, item.value(), "read associative key", "missing associative key", ctx);
        if (k.encounteredError())
            return Status::propagateFailure(k);
        auto v = read_associative_item_impl(pair, value, item.value(), "read associative value", "missing associative value", ctx);
        if (v.encounteredError())
            return Status::propagateFailure(v);
        auto pair_end = pair.finishImpl(ctx);
        if (pair_end.encounteredError())
            return pair_end;
        auto inserted = insert(::lo6rs::detail::take_fresh_success(std::move(k)),
                               ::lo6rs::detail::take_fresh_success(std::move(v)));
        if (inserted.encounteredError())
            return inserted;
        auto outer_end = outer.itemImpl(ctx);
        if (outer_end.encounteredError())
            return outer_end;
    }
    return outer.finishImpl(ctx);
}
template <class M, class F>
concept NativeAssociativeCodec = NativeResultSequenceElement<typename M::key_type, F> &&
    NativeResultSequenceElement<typename M::mapped_type, F>;
template <class M, class F> requires NativeAssociativeCodec<M, F>
struct CNativeAssociativeCodec : CNativeCollectionEntryPoints<CNativeAssociativeCodec<M, F>, M> {
    using K = typename M::key_type;
    using V = typename M::mapped_type;
    static CResult<std::monostate> writeImpl(std::ostream& s, const M& v, const CContext& c,
                                           CCallStackDebugContext& ctx) {
        return write_associative_impl(s, v, format<F>(), c,
            [&](const K& key, const CContext& child) { return CCodec<K, F>::writeImpl(s, key, child, ctx); },
            [&](const V& value, const CContext& child) { return CCodec<V, F>::writeImpl(s, value, child, ctx); }, ctx);
    }
    static CResult<M> readImpl(std::istream& s, const CContext& c, CCallStackDebugContext& ctx) {
        auto result = make_associative<M>();
        auto read = read_associative_impl(s, format<F>(), c,
            [&](const CContext& child) { return CCodec<K, F>::readImpl(s, child, ctx); },
            [&](const CContext& child) { return CCodec<V, F>::readImpl(s, child, ctx); },
            [&](K key, V value) -> CResult<std::monostate> {
                if (result.size() == result.max_size())
                    LO6RS_FAIL(ctx, CError("associative allocation extent exceeded"));
                if (!result.emplace(std::move(key), std::move(value)).second)
                    LO6RS_FAIL(ctx, CError("duplicate associative key"));
                return std::monostate{};
            }, ctx);
        if (read.encounteredError())
            return CResult<M>::propagateFailure(read);
        return result;
    }
};
#if LO6RS_HAS_EXCEPTIONS
// A map is a collection of exactly-two-element collections. The same
// framing functions are used by raw and descriptor-directed codecs.
template <class M, class KeyWriter, class ValueWriter>
void write_associative(std::ostream& out, const M& values, const CFormat& f, const CContext& c,
                       KeyWriter key, ValueWriter value) {
    if (values.size() > c.limits().m_maxCollection ||
        (!values.empty() && c.limits().m_maxCollection < 2))
        throw CLegacyException("associative collection limit exceeded");
    auto entry = c.sequenceElement();
    auto item = entry.sequenceElement();
    sequence_begin(out, f, values.size(), c);
    std::size_t index = 0;
    for (auto p : sorted_entries(values)) {
        sequence_item_begin(out, f, c, index++);
        sequence_begin(out, f, 2, entry);
        sequence_item_begin(out, f, entry, 0);
        key(p->first, item);
        sequence_item_end(out, f, entry);
        sequence_item_begin(out, f, entry, 1);
        value(p->second, item);
        sequence_item_end(out, f, entry);
        sequence_end(out, f, entry);
        sequence_item_end(out, f, c);
    }
    sequence_end(out, f, c);
}
template <class KeyReader, class ValueReader, class Insert>
void read_associative(std::istream& in, const CFormat& f, const CContext& c, KeyReader key,
                      ValueReader value, Insert insert) {
    auto entry = c.sequenceElement();
    auto item = entry.sequenceElement();
    auto outer = sequence_reader(in, f, c.limits().m_maxCollection, c);
    while (outer.next()) {
        outer.beginItem();
        if (c.limits().m_maxCollection < 2)
            throw CLegacyException("associative entry limit exceeded");
        auto pair = sequence_reader(in, f, 2, entry);
        if (!pair.next())
            throw CLegacyException("missing associative key");
        pair.beginItem();
        auto k = key(item);
        pair.item();
        if (!pair.next())
            throw CLegacyException("missing associative value");
        pair.beginItem();
        auto v = value(item);
        pair.item();
        pair.finish();
        if (!insert(std::move(k), std::move(v)))
            throw CLegacyException("duplicate associative key");
        outer.item();
    }
    outer.finish();
}
template <class M, class F> struct CLegacyAssociativeCodec {
    using K = typename M::key_type;
    using V = typename M::mapped_type;
    static void write(std::ostream& s, const M& v, const CContext& c) {
        write_associative(
            s, v, format<F>(), c,
            [&](const K& key, const CContext& child) { CCodec<K, F>::write(s, key, child); },
            [&](const V& value, const CContext& child) { CCodec<V, F>::write(s, value, child); });
    }
    static M read(std::istream& s, const CContext& c) {
        auto result = make_associative<M>();
        read_associative(
            s, format<F>(), c, [&](const CContext& child) { return CCodec<K, F>::read(s, child); },
            [&](const CContext& child) { return CCodec<V, F>::read(s, child); },
            [&](K key, V value) {
                return result.emplace(std::move(key), std::move(value)).second;
            });
        return result;
    }
};
#endif // LO6RS_HAS_EXCEPTIONS
template <class M, class F> struct CAssociativeCodec;
template <class M, class F> requires NativeAssociativeCodec<M, F>
struct CAssociativeCodec<M, F> : CNativeAssociativeCodec<M, F> {};
#if LO6RS_HAS_EXCEPTIONS
template <class M, class F> requires (!NativeAssociativeCodec<M, F>)
struct CAssociativeCodec<M, F> : CLegacyAssociativeCodec<M, F> {};
#endif
} // namespace detail
template <class K, class V, class C, class A, class F>
    requires detail::AssociativeKey<K> && detail::AssociativeAllocator<A, K, V> &&
             (std::same_as<C, std::less<K>> || std::same_as<C, std::less<>>) &&
             SerializableIn<K, F> && SerializableIn<V, F>
struct CCodec<std::map<K, V, C, A>, F> : detail::CAssociativeCodec<std::map<K, V, C, A>, F> {};
template <class K, class V, class H, class E, class A, class F>
    requires detail::AssociativeKey<K> && detail::AssociativeAllocator<A, K, V> &&
             std::is_empty_v<H> && std::default_initializable<H> &&
             (std::same_as<E, std::equal_to<K>> || std::same_as<E, std::equal_to<>>) &&
             SerializableIn<K, F> && SerializableIn<V, F>
struct CCodec<std::unordered_map<K, V, H, E, A>, F>
    : detail::CAssociativeCodec<std::unordered_map<K, V, H, E, A>, F> {};
} // namespace lo6rs::serialization
