/** @file
 * @brief Bit-aware values and explicit aligned groups in ordinary record layouts.
 */
#pragma once
#include <lo6rs/stream/bounded_bits.hpp>
#include <lo6rs/stream/record_values.hpp>
#include <tuple>
#include <variant>

namespace lo6rs::serialization {
namespace stream_detail {
inline void require_bit_success(StreamBitError error) {
    if (error != StreamBitError::NONE)
        throw CLegacyException("bit record operation failed (StreamBitError " +
                               std::to_string(static_cast<int>(error)) + ")");
}
inline std::size_t record_bit_budget(std::size_t remaining, const CContext& c) {
    return std::min({remaining, c.limits().m_maxGraphBytes,
                     std::numeric_limits<std::size_t>::max() / 8}) *
           8;
}
} // namespace stream_detail

/// A paired value description on an existing stream bit cursor. Read into
/// private staging storage; callbacks may not retain cursor or context references.
/// No implicit alignment or inference of stable physical schema evidence.
template <class T> class CBitRecordValue {
    std::function<void(CStreamBitReader&, T&, const CContext&)> m_read;
    std::function<void(CStreamBitWriter&, const T&, const CContext&)> m_write;

public:
    using Value = T;
    CBitRecordValue(decltype(m_read) read, decltype(m_write) write)
        : m_read(std::move(read)), m_write(std::move(write)) {
        if (!m_read || !m_write)
            throw CLegacyException("missing bit record value operation");
    }
    void read(CStreamBitReader& in, T& value, const CContext& c) const {
        m_read(in, value, c);
    }
    void write(CStreamBitWriter& out, const T& value, const CContext& c) const {
        m_write(out, value, c);
    }
};

/// A context-dependent range and encoding, resolved by the same factory in
/// both directions. The application must supply stable, checked facts.
template <std::integral T, class Factory>
CBitRecordValue<T> bit_bounded_integer_from(Factory factory) {
    static_assert(std::same_as<std::invoke_result_t<const Factory&, const CContext&>,
                               CBitBoundedIntegerCodec<T>>);
    return {[factory](auto& in, T& value, const CContext& c) {
                stream_detail::require_bit_success(std::invoke(factory, c).read(in, value));
            },
            [factory](auto& out, const T& value, const CContext& c) {
                stream_detail::require_bit_success(std::invoke(factory, c).write(out, value));
            }};
}
/// A fixed range (not necessarily a fixed physical bit width).
template <std::integral T>
CBitRecordValue<T> bit_bounded_integer(CBitBoundedIntegerCodec<T> codec) {
    stream_detail::require_bit_success(codec.status());
    return bit_bounded_integer_from<T>([codec](const CContext&) { return codec; });
}

/// Explicitly align with the selected padding, then use an existing byte
/// record value. A variable-length byte codec must delimit itself; the outer
/// group supplies only a maximum budget, not a separate length prefix.
template <class T>
CBitRecordValue<T> bit_aligned_value(CStreamRecordValue<T> value, StreamPaddingBit padding) {
    return {[value, padding](auto& in, T& target, const CContext& c) {
                stream_detail::require_bit_success(in.alignToByte(padding));
                const auto budget = std::min(in.remaining() / 8, c.limits().m_maxGraphBytes);
                stream_detail::require_bit_success(
                    in.withAlignedInput(budget, [&](std::istream& source) {
                        detail::CLimitedInput bound(source.rdbuf(), budget);
                        std::istream input(&bound);
                        stream_detail::CRecordInput operation{input, bound};
                        value.read(operation, target, c);
                    }));
            },
            [value, padding](auto& out, const T& source, const CContext& c) {
                stream_detail::require_bit_success(out.alignToByte(padding));
                const auto budget = std::min(out.remaining() / 8, c.limits().m_maxGraphBytes);
                stream_detail::require_bit_success(
                    out.withAlignedOutput(budget, [&](std::ostream& target) {
                        auto remaining = budget;
                        detail::CLimitedOutput bound(target.rdbuf(), remaining);
                        std::ostream output(&bound);
                        stream_detail::CRecordOutput operation{output, remaining};
                        value.write(operation, source, c);
                    }));
            }};
}

/// One immutable physical tag mapping to an existing native variant alternative.
/// Multiple historical aliases can be represented by distinct alternatives of
/// the same native type; no automatic tag canonicalization is performed.
template <class Variant> struct CBitVariantCase {
    std::uint64_t m_tag;
    std::size_t m_alternative;
    CBitRecordValue<Variant> m_body;
};
template <std::size_t I, class Variant>
CBitVariantCase<Variant>
bit_variant_case(std::uint64_t tag, CBitRecordValue<std::variant_alternative_t<I, Variant>> body) {
    using T = std::variant_alternative_t<I, Variant>;
    static_assert(std::default_initializable<T> && std::is_nothrow_move_constructible_v<T>);
    return {tag,
            I,
            {[body](auto& in, Variant& value, const CContext& c) {
                 T decoded{};
                 body.read(in, decoded, c);
                 value.template emplace<I>(std::move(decoded));
             },
             [body](auto& out, const Variant& value, const CContext& c) {
                 body.write(out, std::get<I>(value), c);
             }}};
}
/// Freeze an explicitly supplied numeric table. Each alternative has exactly
/// one tag (aliases may use separate variant alternatives); omitted tag codes
/// are reserved and rejected. The tag codec itself supplies the physical width.
/// No live registry order, class name, alignment, body length or fallback.
template <class Variant>
CBitRecordValue<Variant> bit_variant(CBitRecordValue<std::uint64_t> tag,
                                     std::vector<CBitVariantCase<Variant>> cases) {
    if (cases.size() != std::variant_size_v<Variant>)
        throw CLegacyException("incomplete bit variant table");
    for (std::size_t i = 0; i < cases.size(); ++i) {
        if (cases[i].m_alternative >= cases.size())
            throw CLegacyException("invalid bit variant alternative");
        for (std::size_t j = 0; j < i; ++j)
            if (cases[i].m_tag == cases[j].m_tag ||
                cases[i].m_alternative == cases[j].m_alternative)
                throw CLegacyException("duplicate bit variant tag or alternative");
    }
    auto table_ptr =
        std::make_shared<const std::vector<CBitVariantCase<Variant>>>(std::move(cases));
    return {[tag, table_ptr](auto& in, Variant& value, const CContext& c) {
                std::uint64_t code{};
                tag.read(in, code, c);
                for (const auto& entry : *table_ptr)
                    if (entry.m_tag == code) {
                        entry.m_body.read(in, value, c);
                        return;
                    }
                throw CLegacyException("unrecognized bit variant tag " + std::to_string(code));
            },
            [tag, table_ptr](auto& out, const Variant& value, const CContext& c) {
                for (const auto& entry : *table_ptr)
                    if (entry.m_alternative == value.index()) {
                        tag.write(out, entry.m_tag, c);
                        entry.m_body.write(out, value, c);
                        return;
                    }
                throw CLegacyException("invalid bit variant value");
            }};
}

/// Named field description for binding to an authoritative reflected property.
template <class T> struct CNamedBitField {
    using Value = T;
    std::string m_name;
    CBitRecordValue<T> m_value;
};
template <class T> CNamedBitField<T> bit_field(std::string name, CBitRecordValue<T> value) {
    return {std::move(name), std::move(value)};
}

/// A reflected field selected using earlier decoded properties and the
/// operation context. The factory is called in both directions. On read, a
/// property that is not yet decoded is unavailable, not a default value.
template <class T, class Factory> struct CDependentBitField {
    using Value = T;
    std::string m_name;
    Factory m_factory;
};
template <class T, class Factory>
CDependentBitField<T, Factory> bit_field_from(std::string name, Factory factory) {
    return {std::move(name), std::move(factory)};
}

/// Preserve explicitly represented padding bits as a value. The width is
/// determined by the current bit offset, including zero. Significance is low
/// first. Bind a uint8_t property when noncanonical padding must be retained;
/// the following explicit alignment then consumes no further padding.
inline CBitRecordValue<std::uint8_t> bit_padding_bits() {
    constexpr auto low = StreamValueBitOrder::LEAST_SIGNIFICANT_FIRST;
    return {[](auto& in, std::uint8_t& value, const CContext&) {
                const auto width = static_cast<unsigned>((8 - in.position() % 8) % 8);
                std::uint64_t bits{};
                stream_detail::require_bit_success(in.readBits(bits, width, low));
                value = static_cast<std::uint8_t>(bits);
            },
            [](auto& out, const std::uint8_t& value, const CContext&) {
                const auto width = static_cast<unsigned>((8 - out.position() % 8) % 8);
                stream_detail::require_bit_success(out.writeBits(value, width, low));
            }};
}

namespace stream_detail {
// A native member or a reflected private staging accessor; identical read/write
// field order, shared cursor, and the ordinary record's transaction boundary.
template <class Access, class Factory> struct CBitMember {
    std::string m_name;
    Access m_access;
    Factory m_factory;
    template <class Record>
    void read(CStreamBitReader& in, Record& record, const CContext& c) const {
        try {
            std::invoke(m_factory, std::as_const(record), c)
                .read(in, std::invoke(m_access, record), c);
        } catch (const CLegacyException& error) {
            throw CLegacyException(m_name + " at bit " + std::to_string(in.position()) + ": " +
                                   error.what());
        }
    }
    template <class Record>
    void write(CStreamBitWriter& out, const Record& record, const CContext& c) const {
        try {
            std::invoke(m_factory, record, c).write(out, std::invoke(m_access, record), c);
        } catch (const CLegacyException& error) {
            throw CLegacyException(m_name + " at bit " + std::to_string(out.position()) + ": " +
                                   error.what());
        }
    }
};
} // namespace stream_detail
/// Bind a bit value to a native member/accessor in a bit group.
template <class Access, class T>
auto bit_member(std::string name, Access access, CBitRecordValue<T> value) {
    auto factory = [value = std::move(value)](const auto&, const CContext&) -> const auto& {
        return value;
    };
    return stream_detail::CBitMember<Access, decltype(factory)>{std::move(name), std::move(access),
                                                                std::move(factory)};
}

/// Native dependent field. The factory receives the current private record
/// (or complete source on write) and the operation context. Depend only on
/// already decoded members; native records do not track member initialization.
template <class Access, class Factory>
auto bit_member_from(std::string name, Access access, Factory factory) {
    return stream_detail::CBitMember<Access, Factory>{std::move(name), std::move(access),
                                                      std::move(factory)};
}

/// One explicitly byte-ended group within an existing record. Fields share
/// one bit cursor; only the group's final alignment is automatic and its
/// padding value is explicit. No prefix, count or additional envelope.
/// Reads and writes use the enclosing record's bounded transport and staging.
template <class Record, class... Members>
CStreamRecordValue<Record> record_bit_group(StreamBitOrder order, StreamPaddingBit final_padding,
                                            Members... members) {
    static_assert(sizeof...(Members) > 0);
    if ((order != StreamBitOrder::LEAST_SIGNIFICANT_FIRST &&
         order != StreamBitOrder::MOST_SIGNIFICANT_FIRST) ||
        (final_padding != StreamPaddingBit::ZERO && final_padding != StreamPaddingBit::ONE))
        throw CLegacyException("invalid bit group packing or padding");
    auto fields = std::tuple{std::move(members)...};
    return {[fields, order, final_padding](auto& in, Record& record, const CContext& c) {
                CStreamBitReader reader(in.m_stream,
                                        stream_detail::record_bit_budget(in.remaining(), c), order);
                std::apply([&](const auto&... field) { (field.read(reader, record, c), ...); },
                           fields);
                stream_detail::require_bit_success(reader.alignToByte(final_padding));
            },
            [fields, order, final_padding](auto& out, const Record& record, const CContext& c) {
                CStreamBitWriter writer(
                    out.m_stream, stream_detail::record_bit_budget(out.remaining(), c), order);
                std::apply([&](const auto&... field) { (field.write(writer, record, c), ...); },
                           fields);
                stream_detail::require_bit_success(writer.alignToByte(final_padding));
                stream_detail::require_bit_success(writer.finish(final_padding));
            }};
}
} // namespace lo6rs::serialization
