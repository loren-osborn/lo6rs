/** @file
 * @brief Native fixed array, vector and optional Codec specializations.
 */
#pragma once
#include <lo6rs/formats/sequence.hpp>
#include <lo6rs/formats/native_collection_codec.hpp>
#include <lo6rs/formats/value_codecs.hpp>
#include <array>
#include <vector>
#include <variant>
#include <limits>

namespace lo6rs::serialization {
#if LO6RS_HAS_EXCEPTIONS
template <class T, std::size_t N, class F>
    requires SerializableIn<T, F> && (!detail::NativeResultSequenceElement<T, F>)
struct CCodec<std::array<T, N>, F> {
    /// @exceptionsonly
    static void write(std::ostream& s, const std::array<T, N>& v, const CContext& c) {
        auto child = c.sequenceElement();
        if (N > c.limits().m_maxCollection)
            throw CLegacyException("collection limit exceeded");
        detail::sequence_begin<F>(s, N, c);
        std::size_t index = 0;
        for (auto& x : v) {
            detail::sequence_item_begin<F>(s, c, index++);
            CCodec<T, F>::write(s, x, child);
            detail::sequence_item_end<F>(s, c);
        }
        detail::sequence_end<F>(s, c);
    }
    /// @exceptionsonly
    static std::array<T, N> read(std::istream& s, const CContext& c) {
        auto child = c.sequenceElement();
        if (N > c.limits().m_maxCollection)
            throw CLegacyException("array size mismatch");
        auto sequence = detail::sequence_reader<F>(s, N, c);
        auto item = [&] {
            if (!sequence.next())
                throw CLegacyException("array size mismatch");
            sequence.beginItem();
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
    requires SerializableIn<T, F> && (!detail::NativeResultSequenceElement<T, F>) &&
             (!std::same_as<T, bool>) && std::default_initializable<A> &&
             (std::allocator_traits<A>::is_always_equal::value || memory::is_pmr_allocator<A, T>)
struct CCodec<std::vector<T, A>, F> {
    /// @exceptionsonly
    static void write(std::ostream& s, const std::vector<T, A>& v, const CContext& c) {
        auto child = c.sequenceElement();
        if (v.size() > c.limits().m_maxCollection)
            throw CLegacyException("collection limit exceeded");
        detail::sequence_begin<F>(s, v.size(), c);
        std::size_t index = 0;
        for (auto& x : v) {
            detail::sequence_item_begin<F>(s, c, index++);
            CCodec<T, F>::write(s, x, child);
            detail::sequence_item_end<F>(s, c);
        }
        detail::sequence_end<F>(s, c);
    }
    /// @exceptionsonly
    static std::vector<T, A> read(std::istream& s, const CContext& c) {
        auto child = c.sequenceElement();
        auto sequence = detail::sequence_reader<F>(s, c.limits().m_maxCollection, c);
        std::vector<T, A> v = [] {
            if constexpr (memory::is_pmr_allocator<A, T>)
                return std::vector<T, A>(memory::resource());
            else
                return std::vector<T, A>{};
        }();
        v.reserve(sequence.reserveHint());
        while (sequence.next()) {
            sequence.beginItem();
            v.push_back(CCodec<T, F>::read(s, child));
            sequence.item();
        }
        sequence.finish();
        return v;
    }
};
template <class T, class F>
    requires SerializableIn<T, F> && (!detail::NativeResultSequenceElement<T, F>)
struct CCodec<std::optional<T>, F> {
    /// @exceptionsonly
    static void write(std::ostream& s, const std::optional<T>& v, const CContext& c) {
        auto child = c.sequenceElement();
        if (v && !c.limits().m_maxCollection)
            throw CLegacyException("collection limit exceeded");
        detail::sequence_begin<F>(s, v ? 1 : 0, c);
        if (v) {
            detail::sequence_item_begin<F>(s, c, 0);
            CCodec<T, F>::write(s, *v, child);
            detail::sequence_item_end<F>(s, c);
        }
        detail::sequence_end<F>(s, c);
    }
    /// @exceptionsonly
    static std::optional<T> read(std::istream& s, const CContext& c) {
        auto child = c.sequenceElement();
        auto sequence = detail::sequence_reader<F>(s, c.limits().m_maxCollection ? 1 : 0, c);
        std::optional<T> v;
        if (sequence.next()) {
            sequence.beginItem();
            v.emplace(CCodec<T, F>::read(s, child));
            sequence.item();
        }
        sequence.finish();
        return v;
    }
};
namespace detail {
// Index-based dispatch works even when alternatives repeat the same C++ type.
/// @exceptionsonly
template <std::size_t Count, std::size_t I = 0, class F>
decltype(auto) visit_variant_index(std::size_t index, F&& action) {
    if (index == I)
        return action(std::integral_constant<std::size_t, I>{});
    if constexpr (I + 1 < Count)
        return visit_variant_index<Count, I + 1>(index, std::forward<F>(action));
    else
        throw std::out_of_range("invalid variant alternative");
}
} // namespace detail

/// A discriminated native value uses a two-item sequence: ordinal, payload.
/// The semantic descriptor uses the same grammar with the selected child CType.
template <class F, class... T>
    requires(sizeof...(T) > 0) && (SerializableIn<T, F> && ...) &&
            SerializableIn<std::uint32_t, F> &&
            (!(detail::NativeResultSequenceElement<T, F> && ...))
struct CCodec<std::variant<T...>, F> {
    using Storage = std::variant<T...>;
    /// @exceptionsonly
    static constexpr std::size_t COUNT = sizeof...(T);
    static_assert(COUNT <= std::numeric_limits<std::uint32_t>::max());
    /// @exceptionsonly
    static void write(std::ostream& s, const Storage& value, const CContext& c) {
        if (value.valueless_by_exception() || c.limits().m_maxCollection < 2)
            throw CLegacyException("invalid variant or collection limit exceeded");
        auto child = c.sequenceElement();
        detail::sequence_begin<F>(s, 2, c);
        detail::sequence_item_begin<F>(s, c, 0);
        CCodec<std::uint32_t, F>::write(s, static_cast<std::uint32_t>(value.index()), child);
        detail::sequence_item_end<F>(s, c);
        detail::sequence_item_begin<F>(s, c, 1);
        std::visit(
            [&](const auto& alternative) {
                CCodec<std::remove_cvref_t<decltype(alternative)>, F>::write(s, alternative, child);
            },
            value);
        detail::sequence_item_end<F>(s, c);
        detail::sequence_end<F>(s, c);
    }
    /// @exceptionsonly
    static Storage read(std::istream& s, const CContext& c) {
        if (c.limits().m_maxCollection < 2)
            throw CLegacyException("variant collection limit exceeded");
        auto child = c.sequenceElement();
        auto sequence = detail::sequence_reader<F>(s, 2, c);
        if (!sequence.next())
            throw CLegacyException("missing variant alternative index");
        sequence.beginItem();
        auto index = CCodec<std::uint32_t, F>::read(s, child);
        sequence.item();
        if (index >= COUNT || !sequence.next())
            throw CLegacyException("invalid or missing variant alternative");
        sequence.beginItem();
        auto value = detail::visit_variant_index<COUNT>(index, [&](auto i) -> Storage {
            using A = std::variant_alternative_t<i, Storage>;
            return Storage(std::in_place_index<i>, CCodec<A, F>::read(s, child));
        });
        sequence.item();
        sequence.finish();
        return value;
    }
};
#endif // LO6RS_HAS_EXCEPTIONS

/// Native discriminated value with the established ordinal/payload framing.
template <class F, class... T>
    requires(sizeof...(T) > 0) && (detail::NativeResultSequenceElement<T, F> && ...)
struct CCodec<std::variant<T...>, F>
    : detail::CNativeCollectionEntryPoints<CCodec<std::variant<T...>, F>, std::variant<T...>> {
    using Storage = std::variant<T...>;
    using Result = CResult<Storage>;
    using Status = CResult<std::monostate>;
    static constexpr std::size_t COUNT = sizeof...(T);
    static_assert(COUNT <= std::numeric_limits<std::uint32_t>::max());
    static Status writeImpl(std::ostream& out, const Storage& value, const CContext& c,
                            CCallStackDebugContext& context) {
        CCallStackDebugContext::CFrame frame(
            context, {"native variant write", {}, std::string(c.field().m_name)});
        if (value.valueless_by_exception() || c.limits().m_maxCollection < 2)
            LO6RS_FAIL(context, CError("invalid variant or collection limit exceeded"));
        auto nested = c.sequenceElementImpl(context);
        if (nested.encounteredError())
            return Status::propagateFailure(nested);
        auto opening = detail::sequence_begin_impl<F>(out, 2, c, context);
        if (opening.encounteredError())
            return opening;
        auto first = writeItem(out, static_cast<std::uint32_t>(value.index()), c, nested.value(), 0,
                               context);
        if (first.encounteredError())
            return first;
        auto second = std::visit(
            [&](const auto& alternative) {
                return writeItem(out, alternative, c, nested.value(), 1, context);
            },
            value);
        if (second.encounteredError())
            return second;
        return detail::sequence_end_impl<F>(out, c, context);
    }
    static Result readImpl(std::istream& in, const CContext& c, CCallStackDebugContext& context) {
        CCallStackDebugContext::CFrame frame(
            context, {"native variant read", {}, std::string(c.field().m_name)});
        if (c.limits().m_maxCollection < 2)
            LO6RS_FAIL(context, CError("variant collection limit exceeded"));
        auto nested = c.sequenceElementImpl(context);
        if (nested.encounteredError())
            return Result::propagateFailure(nested);
        auto opened = detail::sequence_reader_impl<F>(in, 2, c, context);
        if (opened.encounteredError())
            return Result::propagateFailure(opened);
        auto sequence = ::lo6rs::detail::take_fresh_success(std::move(opened));
        auto first = sequence.nextImpl(context);
        if (first.encounteredError())
            return Result::propagateFailure(first);
        if (!first.value())
            LO6RS_FAIL(context, CError("missing variant alternative index"));
        auto index = detail::read_native_item_impl<std::uint32_t, F>(in, sequence, nested.value(),
                                                                     0, context);
        if (index.encounteredError())
            return Result::propagateFailure(index);
        if (index.value() >= COUNT)
            LO6RS_FAIL(context, CError("invalid variant alternative"));
        auto second = sequence.nextImpl(context);
        if (second.encounteredError())
            return Result::propagateFailure(second);
        if (!second.value())
            LO6RS_FAIL(context, CError("missing variant alternative"));
        auto value = readAlternative(in, sequence, nested.value(), index.value(), context);
        if (value.encounteredError())
            return value;
        auto end = sequence.finishImpl(context);
        if (end.encounteredError())
            return Result::propagateFailure(end);
        return value;
    }

private:
    template <class A>
    static Status writeItem(std::ostream& out, const A& value, const CContext& c,
                            const CContext& child, std::size_t index,
                            CCallStackDebugContext& context) {
        CCallStackDebugContext::CFrame frame(context,
                                             {"write variant item " + std::to_string(index)});
        auto begin = detail::sequence_item_begin_impl<F>(out, c, index, context);
        if (begin.encounteredError())
            return begin;
        auto payload = CCodec<A, F>::writeImpl(out, value, child, context);
        if (payload.encounteredError())
            return payload;
        return detail::sequence_item_end_impl<F>(out, c, context);
    }
    template <std::size_t I = 0>
    static Result readAlternative(std::istream& in, detail::CSequenceReader& sequence,
                                  const CContext& child, std::uint32_t index,
                                  CCallStackDebugContext& context) {
        if (index == I) {
            using A = std::variant_alternative_t<I, Storage>;
            auto payload = detail::read_native_item_impl<A, F>(in, sequence, child, 1, context);
            if (payload.encounteredError())
                return Result::propagateFailure(payload);
            return Storage(std::in_place_index<I>,
                           ::lo6rs::detail::take_fresh_success(std::move(payload)));
        }
        if constexpr (I + 1 < COUNT)
            return readAlternative<I + 1>(in, sequence, child, index, context);
        else
            LO6RS_FAIL(context, CError("invalid variant alternative"));
    }
};
} // namespace lo6rs::serialization
