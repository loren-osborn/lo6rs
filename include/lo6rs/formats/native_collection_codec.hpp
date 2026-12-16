/** @file
 * @brief Result-native built-in collection values, including configured framing.
 */
#pragma once
#include <lo6rs/formats/native_scalar_codec.hpp>
#include <lo6rs/formats/sequence.hpp>
#include <array>
#include <optional>
#include <span>
#include <vector>

namespace lo6rs::serialization {
namespace detail {
// Only choose this path when the element itself implements the result contract.
// Legacy/custom formats and legacy-only element codecs retain their grammar.
template <class T, class F>
concept NativeResultSequenceElement =
    NativeSequence<F> &&
    // Direct-only codecs cannot replace legacy collection codecs that still
    // dispatch document-local traversal. Remove this marker when traversal migrates.
    (!requires { CCodec<T, F>::RESULT_DIRECT_BINDINGS_ONLY; }) &&
    requires(std::ostream& out, std::istream& in, const T& value, const CContext& c,
             CCallStackDebugContext& context) {
        {
            CCodec<T, F>::writeImpl(out, value, c, context)
        } -> std::same_as<CResult<std::monostate>>;
        { CCodec<T, F>::readImpl(in, c, context) } -> std::same_as<CResult<T>>;
    };

template <class T, class F>
    requires NativeResultSequenceElement<T, F>
CResult<std::monostate> write_native_sequence_impl(std::ostream& out, std::span<const T> values,
                                                   const CContext& c,
                                                   CCallStackDebugContext& context) {
    using Status = CResult<std::monostate>;
    CCallStackDebugContext::CFrame frame(
        context, {"native collection write", {}, std::string(c.field().m_name)});
    auto nested = c.sequenceElementImpl(context);
    if (nested.encounteredError())
        return Status::propagateFailure(nested);
    const auto& child = nested.value();
    auto opening = sequence_begin_impl<F>(out, values.size(), c, context);
    if (opening.encounteredError())
        return opening;
    std::size_t index = 0;
    for (const auto& value : values) {
        CCallStackDebugContext::CFrame item_frame(
            context, {"write collection element " + std::to_string(index)});
        auto begin = sequence_item_begin_impl<F>(out, c, index++, context);
        if (begin.encounteredError())
            return begin;
        auto payload = CCodec<T, F>::writeImpl(out, value, child, context);
        if (payload.encounteredError())
            return payload;
        auto end = sequence_item_end_impl<F>(out, c, context);
        if (end.encounteredError())
            return end;
    }
    return sequence_end_impl<F>(out, c, context);
}

template <class T, class F>
    requires NativeResultSequenceElement<T, F>
CResult<T> read_native_item_impl(std::istream& in, CSequenceReader& sequence, const CContext& child,
                                 std::size_t index, CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context,
                                         {"read collection element " + std::to_string(index)});
    auto begin = sequence.beginItemImpl(context);
    if (begin.encounteredError())
        return CResult<T>::propagateFailure(begin);
    auto payload = CCodec<T, F>::readImpl(in, child, context);
    if (payload.encounteredError())
        return payload;
    auto end = sequence.itemImpl(context);
    if (end.encounteredError())
        return CResult<T>::propagateFailure(end);
    return payload;
}

// Common public result entry points and temporary old reflection wrappers.
// CRTP only adapts the result contract; all wire operations remain in Impl.
template <class Derived, class T> struct CNativeCollectionEntryPoints {
    [[nodiscard]] static CResult<std::monostate> tryWrite(std::ostream& out, const T& value,
                                                          const CContext& c) {
        CCallStackDebugContext context;
        return Derived::writeImpl(out, value, c, context);
    }
    [[nodiscard]] static CResult<T> tryRead(std::istream& in, const CContext& c) {
        CCallStackDebugContext context;
        return Derived::readImpl(in, c, context);
    }
#if LO6RS_HAS_EXCEPTIONS
    // Existing reflected consumers still catch CLegacyException. Remove after migration.
    /// @exceptionsonly
    static void write(std::ostream& out, const T& value, const CContext& c) {
        (void)legacy_result_value(tryWrite(out, value, c));
    }
    /// @exceptionsonly
    static T read(std::istream& in, const CContext& c) {
        return legacy_result_value(tryRead(in, c));
    }
#endif
};
} // namespace detail

template <class T, std::size_t N, class F>
    requires detail::NativeResultSequenceElement<T, F>
struct CCodec<std::array<T, N>, F>
    : detail::CNativeCollectionEntryPoints<CCodec<std::array<T, N>, F>, std::array<T, N>> {
    using Storage = std::array<T, N>;
    using Result = CResult<Storage>;
    static CResult<std::monostate> writeImpl(std::ostream& out, const Storage& v, const CContext& c,
                                             CCallStackDebugContext& context) {
        return detail::write_native_sequence_impl<T, F>(out, v, c, context);
    }
    static Result readImpl(std::istream& in, const CContext& c, CCallStackDebugContext& context) {
        CCallStackDebugContext::CFrame frame(
            context, {"native array read", {}, std::string(c.field().m_name)});
        auto nested = c.sequenceElementImpl(context);
        if (nested.encounteredError())
            return Result::propagateFailure(nested);
        if (N > c.limits().m_maxCollection)
            LO6RS_FAIL(context, CError("array size mismatch"));
        auto opened = detail::sequence_reader_impl<F>(in, N, c, context);
        if (opened.encounteredError())
            return Result::propagateFailure(opened);
        auto sequence = ::lo6rs::detail::take_fresh_success(std::move(opened));
        // Stage without requiring T to be default constructible.
        std::array<std::optional<T>, N> values;
        for (std::size_t i = 0; i < N; ++i) {
            auto more = sequence.nextImpl(context);
            if (more.encounteredError())
                return Result::propagateFailure(more);
            if (!more.value())
                LO6RS_FAIL(context, CError("array size mismatch"));
            auto value =
                detail::read_native_item_impl<T, F>(in, sequence, nested.value(), i, context);
            if (value.encounteredError())
                return Result::propagateFailure(value);
            values[i].emplace(::lo6rs::detail::take_fresh_success(std::move(value)));
        }
        auto end = sequence.finishImpl(context);
        if (end.encounteredError())
            return Result::propagateFailure(end);
        return [&]<std::size_t... I>(std::index_sequence<I...>) {
            return Storage{std::move(*values[I])...};
        }(std::make_index_sequence<N>{});
    }
};

template <class T, class A, class F>
    requires detail::NativeResultSequenceElement<T, F> && (!std::same_as<T, bool>) &&
             std::default_initializable<A> &&
             (std::allocator_traits<A>::is_always_equal::value || memory::is_pmr_allocator<A, T>)
struct CCodec<std::vector<T, A>, F>
    : detail::CNativeCollectionEntryPoints<CCodec<std::vector<T, A>, F>, std::vector<T, A>> {
    using Storage = std::vector<T, A>;
    using Result = CResult<Storage>;
    static CResult<std::monostate> writeImpl(std::ostream& out, const Storage& v, const CContext& c,
                                             CCallStackDebugContext& context) {
        return detail::write_native_sequence_impl<T, F>(out, v, c, context);
    }
    static Result readImpl(std::istream& in, const CContext& c, CCallStackDebugContext& context) {
        CCallStackDebugContext::CFrame frame(
            context, {"native vector read", {}, std::string(c.field().m_name)});
        auto nested = c.sequenceElementImpl(context);
        if (nested.encounteredError())
            return Result::propagateFailure(nested);
        auto opened = detail::sequence_reader_impl<F>(in, c.limits().m_maxCollection, c, context);
        if (opened.encounteredError())
            return Result::propagateFailure(opened);
        auto sequence = ::lo6rs::detail::take_fresh_success(std::move(opened));
        Storage values = [] {
            if constexpr (memory::is_pmr_allocator<A, T>)
                return Storage(memory::resource());
            else
                return Storage{};
        }();
        if (sequence.reserveHint() > values.max_size())
            LO6RS_FAIL(context, CError("collection allocation extent exceeded"));
        values.reserve(sequence.reserveHint());
        for (;;) {
            auto more = sequence.nextImpl(context);
            if (more.encounteredError())
                return Result::propagateFailure(more);
            if (!more.value())
                break;
            if (values.size() == values.max_size())
                LO6RS_FAIL(context, CError("collection allocation extent exceeded"));
            auto value = detail::read_native_item_impl<T, F>(in, sequence, nested.value(),
                                                             values.size(), context);
            if (value.encounteredError())
                return Result::propagateFailure(value);
            values.push_back(::lo6rs::detail::take_fresh_success(std::move(value)));
        }
        auto end = sequence.finishImpl(context);
        if (end.encounteredError())
            return Result::propagateFailure(end);
        return values;
    }
};

template <class T, class F>
    requires detail::NativeResultSequenceElement<T, F>
struct CCodec<std::optional<T>, F>
    : detail::CNativeCollectionEntryPoints<CCodec<std::optional<T>, F>, std::optional<T>> {
    using Storage = std::optional<T>;
    using Result = CResult<Storage>;
    static CResult<std::monostate> writeImpl(std::ostream& out, const Storage& v, const CContext& c,
                                             CCallStackDebugContext& context) {
        return detail::write_native_sequence_impl<T, F>(
            out, std::span<const T>(v ? std::addressof(*v) : nullptr, v ? 1u : 0u), c, context);
    }
    static Result readImpl(std::istream& in, const CContext& c, CCallStackDebugContext& context) {
        CCallStackDebugContext::CFrame frame(
            context, {"native optional read", {}, std::string(c.field().m_name)});
        auto nested = c.sequenceElementImpl(context);
        if (nested.encounteredError())
            return Result::propagateFailure(nested);
        auto opened =
            detail::sequence_reader_impl<F>(in, c.limits().m_maxCollection ? 1 : 0, c, context);
        if (opened.encounteredError())
            return Result::propagateFailure(opened);
        auto sequence = ::lo6rs::detail::take_fresh_success(std::move(opened));
        Storage value;
        auto more = sequence.nextImpl(context);
        if (more.encounteredError())
            return Result::propagateFailure(more);
        if (more.value()) {
            auto item =
                detail::read_native_item_impl<T, F>(in, sequence, nested.value(), 0, context);
            if (item.encounteredError())
                return Result::propagateFailure(item);
            value.emplace(::lo6rs::detail::take_fresh_success(std::move(item)));
        }
        auto end = sequence.finishImpl(context);
        if (end.encounteredError())
            return Result::propagateFailure(end);
        return value;
    }
};
} // namespace lo6rs::serialization
