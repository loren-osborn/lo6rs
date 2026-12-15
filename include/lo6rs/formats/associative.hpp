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
template <class M, class F> struct CAssociativeCodec {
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
