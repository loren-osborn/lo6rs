/** @file
 * @brief Native fixed array, vector and optional Codec specializations.
 */
#pragma once
#include <lo6rs/formats/sequence.hpp>
#include <lo6rs/formats/value_codecs.hpp>
#include <array>
#include <vector>

namespace lo6rs::serialization {
template <class T, std::size_t N, class F>
    requires SerializableIn<T, F>
struct CCodec<std::array<T, N>, F> {
    static void write(std::ostream& s, const std::array<T, N>& v, const CContext& c) {
        auto child = c.sequence_element();
        if (N > c.max_collection)
            throw CError("collection limit exceeded");
        detail::sequence_begin<F>(s, N, c);
        std::size_t index = 0;
        for (auto& x : v) {
            detail::sequence_item_begin<F>(s, c, index++);
            CCodec<T, F>::write(s, x, child);
            detail::sequence_item_end<F>(s, c);
        }
        detail::sequence_end<F>(s, c);
    }
    static std::array<T, N> read(std::istream& s, const CContext& c) {
        auto child = c.sequence_element();
        if (N > c.max_collection)
            throw CError("array size mismatch");
        auto sequence = detail::sequence_reader<F>(s, N, c);
        auto item = [&] {
            if (!sequence.next())
                throw CError("array size mismatch");
            sequence.begin_item();
            auto value = CCodec<T, F>::read(s, child);
            sequence.item();
            return value;
        };
        auto v = [&]<std::size_t... I>(std::index_sequence<I...>) {
            return std::array<T, N>{((void)I, item())...};
        }(std::make_index_sequence<N>{});
        sequence.finish();
        return v;
    }
};
template <class T, class A, class F>
    requires SerializableIn<T, F> && (!std::same_as<T, bool>) && std::default_initializable<A> &&
             (std::allocator_traits<A>::is_always_equal::value || memory::is_pmr_allocator<A, T>)
struct CCodec<std::vector<T, A>, F> {
    static void write(std::ostream& s, const std::vector<T, A>& v, const CContext& c) {
        auto child = c.sequence_element();
        if (v.size() > c.max_collection)
            throw CError("collection limit exceeded");
        detail::sequence_begin<F>(s, v.size(), c);
        std::size_t index = 0;
        for (auto& x : v) {
            detail::sequence_item_begin<F>(s, c, index++);
            CCodec<T, F>::write(s, x, child);
            detail::sequence_item_end<F>(s, c);
        }
        detail::sequence_end<F>(s, c);
    }
    static std::vector<T, A> read(std::istream& s, const CContext& c) {
        auto child = c.sequence_element();
        auto sequence = detail::sequence_reader<F>(s, c.max_collection, c);
        std::vector<T, A> v = [] {
            if constexpr (memory::is_pmr_allocator<A, T>)
                return std::vector<T, A>(memory::resource());
            else
                return std::vector<T, A>{};
        }();
        v.reserve(sequence.reserve_hint());
        while (sequence.next()) {
            sequence.begin_item();
            v.push_back(CCodec<T, F>::read(s, child));
            sequence.item();
        }
        sequence.finish();
        return v;
    }
};
template <class T, class F>
    requires SerializableIn<T, F>
struct CCodec<std::optional<T>, F> {
    static void write(std::ostream& s, const std::optional<T>& v, const CContext& c) {
        auto child = c.sequence_element();
        if (v && !c.max_collection)
            throw CError("collection limit exceeded");
        detail::sequence_begin<F>(s, v ? 1 : 0, c);
        if (v) {
            detail::sequence_item_begin<F>(s, c, 0);
            CCodec<T, F>::write(s, *v, child);
            detail::sequence_item_end<F>(s, c);
        }
        detail::sequence_end<F>(s, c);
    }
    static std::optional<T> read(std::istream& s, const CContext& c) {
        auto child = c.sequence_element();
        auto sequence = detail::sequence_reader<F>(s, c.max_collection ? 1 : 0, c);
        std::optional<T> v;
        if (sequence.next()) {
            sequence.begin_item();
            v.emplace(CCodec<T, F>::read(s, child));
            sequence.item();
        }
        sequence.finish();
        return v;
    }
};
} // namespace lo6rs::serialization
