/** @file
 * @brief Composable byte-oriented values for ordered structural layouts.
 */
#pragma once
#include <lo6rs/binary/layouts.hpp>
#include <lo6rs/detail/bounded_stream.hpp>
#include <lo6rs/formats/byte_io.hpp>
#include <lo6rs/formats/context.hpp>
#include <lo6rs/formats/value_codecs.hpp>
#include <lo6rs/memory.hpp>
#include <lo6rs/stream/booleans.hpp>
#include <lo6rs/stream/collections.hpp>
#include <lo6rs/stream/fields.hpp>
#include <lo6rs/stream/strings.hpp>
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <istream>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace lo6rs::serialization {
namespace stream_detail {
// All child values execute synchronously against the same bounded transport.
struct CRecordInput {
    std::istream& m_stream;
    const detail::CLimitedInput& m_bound;
    std::size_t remaining() const noexcept {
        return m_bound.remaining();
    }
};
struct CRecordOutput {
    std::ostream& m_stream;
    const std::size_t& m_remaining;
    std::size_t remaining() const noexcept {
        return m_remaining;
    }
};
// The outer staged record owns the identity set; nested records and transforms
// inherit it through their context. Retained context copies expire on exit.
class CRecordTreeWriteScope {
    CContext m_options;
    bool m_bOwner = false;

public:
    explicit CRecordTreeWriteScope(const CContext& c) : m_options(c) {
        if (!m_options.m_pRecordTreeWrite) {
            m_options.m_pRecordTreeWrite = memory::make_shared<CContext::CRecordTreeWriteState>();
            m_bOwner = true;
        } else if (!m_options.m_pRecordTreeWrite->m_bActive)
            throw CLegacyException("expired structural tree write scope");
    }
    ~CRecordTreeWriteScope() {
        if (m_bOwner)
            m_options.m_pRecordTreeWrite->m_bActive = false;
    }
    CRecordTreeWriteScope(const CRecordTreeWriteScope&) = delete;
    CRecordTreeWriteScope& operator=(const CRecordTreeWriteScope&) = delete;
    const CContext& options() const noexcept {
        return m_options;
    }
};
template <class Codec> void require_record_codec(const std::shared_ptr<const Codec>& codec_ptr) {
    if (!codec_ptr)
        throw CLegacyException("missing record codec");
    require_stream_boundary(codec_ptr->boundaryContract(),
                            StreamBoundaryContext::CONSECUTIVE_VALUES);
    require_stream_representation(codec_ptr->representation(), StreamDocumentKind::BINARY);
}
template <std::integral T> constexpr CStreamIntegerShape record_integer_shape() {
    static_assert(!std::same_as<T, bool> &&
                  (sizeof(T) == 1 || sizeof(T) == 2 || sizeof(T) == 4 || sizeof(T) == 8));
    return {sizeof(T), std::is_signed_v<T> ? StreamSignedness::SIGNED_VALUE
                                           : StreamSignedness::UNSIGNED_VALUE};
}
inline std::size_t record_blob_limit(std::size_t remaining, const CContext& c) {
    return std::min({remaining, c.limits().m_maxBlobBytes,
                     static_cast<std::size_t>(std::numeric_limits<std::streamsize>::max())});
}
template <class String>
void read_record_bytes(CRecordInput& in, String& value, std::size_t size, const CContext& c) {
    if (size > record_blob_limit(in.remaining(), c))
        throw CLegacyException("record byte extent exceeds remaining budget or blob limit");
    value.resize(size);
    if (size && !in.m_stream.read(value.data(), static_cast<std::streamsize>(size)))
        throw CLegacyException("truncated record bytes");
}
template <class String>
void write_record_bytes(CRecordOutput& out, const String& value, std::size_t size,
                        const CContext& c) {
    if (size > record_blob_limit(out.remaining(), c) || value.size() != size)
        throw CLegacyException("record byte extent mismatch or limit exceeded");
    detail::literal(out.m_stream, std::string_view(value));
}
} // namespace stream_detail

/// A trusted executable value representation, independent of its storage binding.
/// Callbacks must not retain operation references or mutate the prepared representation.
/// Read callbacks populate private operation storage, not a published object.
template <class T> class CStreamRecordValue {
    std::function<void(stream_detail::CRecordInput&, T&, const CContext&)> m_read;
    std::function<void(stream_detail::CRecordOutput&, const T&, const CContext&)> m_write;
    std::optional<CBinaryTypeLayout> m_description;

public:
    using Value = T;
    CStreamRecordValue(decltype(m_read) read, decltype(m_write) write,
                       std::optional<CBinaryTypeLayout> description = {})
        : m_read(std::move(read)), m_write(std::move(write)),
          m_description(std::move(description)) {
        if (!m_read || !m_write)
            throw CLegacyException("missing record value operation");
    }
    /// Stable physical evidence for a standalone byte-oriented value. Custom
    /// callbacks may supply a trusted exact description; absent means unknown.
    const std::optional<CBinaryTypeLayout>& binaryDescription() const noexcept {
        return m_description;
    }
    void read(stream_detail::CRecordInput& in, T& value, const CContext& c) const {
        m_read(in, value, c);
        if (!in.m_stream)
            throw CLegacyException("record value read failed");
    }
    void write(stream_detail::CRecordOutput& out, const T& value, const CContext& c) const {
        m_write(out, value, c);
        if (!out.m_stream)
            throw CLegacyException("record value write failed");
    }
};

/// Compose an arbitrary typed value with an independently bounded payload
/// frame, including consumer-owned transforming frames. The decoded payload
/// has a separate explicit maximum; the outer record retains its byte budget.
/// Frame callbacks must enforce their own staging limits and consume exactly
/// one payload. No automatic stable Binary description is inferred.
template <class T>
CStreamRecordValue<T> record_framed(CStreamRecordValue<T> inner,
                                    std::shared_ptr<const CStreamFieldCodec> frame_ptr,
                                    std::size_t maximum_decoded_bytes) {
    stream_detail::require_payload_frame(frame_ptr);
    require_stream_representation(frame_ptr->representation(), StreamDocumentKind::BINARY);
    return {
        [inner, frame_ptr, maximum_decoded_bytes](auto& in, T& value, const CContext& c) {
            auto child = c.nested();
            child.limits().m_maxGraphBytes =
                std::min(c.limits().m_maxGraphBytes, maximum_decoded_bytes);
            auto framed = c;
            framed.limits().m_maxGraphBytes =
                std::min({c.limits().m_maxGraphBytes, in.remaining(),
                          frame_ptr->payloadByteBudget(child.limits().m_maxGraphBytes)});
            stream_detail::read_framed_value(
                *frame_ptr, in.m_stream, framed, [&](std::istream& payload) {
                    detail::CLimitedInput bound(payload.rdbuf(), child.limits().m_maxGraphBytes);
                    std::istream decoded(&bound);
                    stream_detail::CRecordInput operation{decoded, bound};
                    inner.read(operation, value, child);
                    if (payload.rdbuf()->sgetc() != EOF)
                        throw CLegacyException("unconsumed or oversized decoded record payload");
                });
        },
        [inner, frame_ptr, maximum_decoded_bytes](auto& out, const T& value, const CContext& c) {
            auto child = c.nested();
            child.limits().m_maxGraphBytes =
                std::min(c.limits().m_maxGraphBytes, maximum_decoded_bytes);
            auto framed = c;
            framed.limits().m_maxGraphBytes =
                std::min({c.limits().m_maxGraphBytes, out.remaining(),
                          frame_ptr->payloadByteBudget(child.limits().m_maxGraphBytes)});
            stream_detail::write_framed_value(
                *frame_ptr, out.m_stream, framed, [&](std::ostream& payload) {
                    auto remaining = child.limits().m_maxGraphBytes;
                    detail::CLimitedOutput bound(payload.rdbuf(), remaining);
                    std::ostream decoded(&bound);
                    stream_detail::CRecordOutput operation{decoded, remaining};
                    inner.write(operation, value, child);
                });
        }};
}

/// Bind an integral semantic value to a consecutive physical integer codec.
template <std::integral T>
CStreamRecordValue<T> record_integer(std::shared_ptr<const CStreamIntegerCodec> codec_ptr) {
    stream_detail::require_record_codec(codec_ptr);
    constexpr auto shape = stream_detail::record_integer_shape<T>();
    return {[codec_ptr, shape](auto& in, T& value, const auto&) {
                const auto bits = codec_ptr->read(in.m_stream, shape);
                using U = std::make_unsigned_t<T>;
                if (bits > std::numeric_limits<U>::max())
                    throw CLegacyException("record integer exceeds native width");
                value = std::bit_cast<T>(static_cast<U>(bits));
            },
            [codec_ptr, shape](auto& out, const T& value, const auto&) {
                codec_ptr->write(out.m_stream, std::bit_cast<std::make_unsigned_t<T>>(value),
                                 shape);
            }};
}
/// Use a native scalar codec within an explicitly selected grammar.
/// Text scalars require a separator supplied by the enclosing layout.
/// Unlike record_integer(), this adapter does not promise self-delimitation.
template <class T, class F>
    requires std::is_arithmetic_v<T> && SerializableIn<T, F>
CStreamRecordValue<T> record_scalar() {
    std::optional<CBinaryTypeLayout> description;
    if constexpr (std::same_as<F, CBinary> || std::same_as<F, CWire>) {
        const char* encoding = "little-endian";
        if constexpr (std::same_as<T, bool>)
            encoding = "byte-boolean";
        else if constexpr (std::integral<T> && std::same_as<F, CWire>)
            encoding = std::is_signed_v<T> ? "zigzag-varuint" : "varuint";
        description = CBinaryTypeLayout{"record-scalar",
                                        {encoding, std::to_string(sizeof(T) * 8),
                                         std::same_as<T, bool>    ? "bool"
                                         : std::floating_point<T> ? "ieee754"
                                         : std::is_signed_v<T>    ? "signed"
                                                                  : "unsigned"},
                                        {}};
    }
    return {
        [](auto& in, T& value, const CContext& c) { value = CCodec<T, F>::read(in.m_stream, c); },
        [](auto& out, const T& value, const CContext& c) {
            CCodec<T, F>::write(out.m_stream, value, c);
        },
        std::move(description)};
}
/// An independent Boolean representation (also usable as an optional-value marker).
inline CStreamRecordValue<bool>
record_boolean(std::shared_ptr<const CStreamBooleanCodec> codec_ptr) {
    stream_detail::require_record_codec(codec_ptr);
    return {
        [codec_ptr](auto& in, bool& value, const auto&) { value = codec_ptr->read(in.m_stream); },
        [codec_ptr](auto& out, const bool& value, const auto&) {
            codec_ptr->write(out.m_stream, value);
        }};
}
/// A string representation independent of document pools and external sections.
/// Assignment preserves the destination string's allocator.
template <class String = std::string>
CStreamRecordValue<String> record_string(std::shared_ptr<const CStreamStringCodec> codec_ptr) {
    stream_detail::require_record_codec(codec_ptr);
    if (codec_ptr->poolRequirement() != StreamPoolRequirement::NONE ||
        !codec_ptr->sectionDependencies().empty())
        throw CLegacyException("record string requires an independent codec");
    return {[codec_ptr](auto& in, String& value, const CContext& c) {
                auto options = c;
                options.limits().m_maxGraphBytes = in.remaining();
                auto data = codec_ptr->read(in.m_stream, options, {});
                if (data.size() > c.limits().m_maxString)
                    throw CLegacyException("record string exceeds limit");
                value.assign(data.data(), data.size());
            },
            [codec_ptr](auto& out, const String& value, const CContext& c) {
                if (value.size() > c.limits().m_maxString)
                    throw CLegacyException("record string exceeds limit");
                auto options = c;
                options.limits().m_maxGraphBytes = out.remaining();
                codec_ptr->write(out.m_stream, std::string_view(value), options, {});
            }};
}
/// Unprefixed bytes with a fixed physical extent; no independent length field.
template <class String = std::string> CStreamRecordValue<String> record_bytes(std::size_t size) {
    return {[size](auto& in, String& value, const CContext& c) {
                stream_detail::read_record_bytes(in, value, size, c);
            },
            [size](auto& out, const String& value, const CContext& c) {
                stream_detail::write_record_bytes(out, value, size, c);
            }};
}
/// Compose nullability independently of the element representation or its containing collection.
template <class T>
CStreamRecordValue<std::optional<T>> record_optional(CStreamRecordValue<T> element,
                                                     CStreamRecordValue<bool> presence) {
    return {[element, presence](auto& in, std::optional<T>& value, const CContext& c) {
                bool present = false;
                presence.read(in, present, c);
                if (!present) {
                    value.reset();
                    return;
                }
                if (!c.limits().m_maxCollection)
                    throw CLegacyException("record optional exceeds collection limit");
                element.read(in, value.emplace(), c);
            },
            [element, presence](auto& out, const std::optional<T>& value, const CContext& c) {
                if (value && !c.limits().m_maxCollection)
                    throw CLegacyException("record optional exceeds collection limit");
                presence.write(out, value.has_value(), c);
                if (value)
                    element.write(out, *value, c);
            }};
}
/// Nullable owning storage with a caller-selected presence representation.
/// The nonnull codec constructs a fresh privately owned value; it must not
/// resolve an existing identity. No implicit graph reference is introduced.
template <class T>
CStreamRecordValue<std::shared_ptr<T>>
record_nullable_shared(CStreamRecordValue<std::shared_ptr<T>> element,
                       CStreamRecordValue<bool> presence) {
    return {[element, presence](auto& in, std::shared_ptr<T>& value, const CContext& c) {
                bool present = false;
                presence.read(in, present, c);
                if (!present) {
                    value.reset();
                    return;
                }
                std::shared_ptr<T> next;
                element.read(in, next, c);
                if (!next)
                    throw CLegacyException("nonnull shared record body returned null");
                value = std::move(next);
            },
            [element, presence](auto& out, const std::shared_ptr<T>& value, const CContext& c) {
                presence.write(out, static_cast<bool>(value), c);
                if (value)
                    element.write(out, value, c);
            }};
}
namespace stream_detail {
template <class Container, class T>
void read_record_element(CRecordInput& in, Container& values, const CStreamRecordValue<T>& element,
                         const CContext& c) {
    static_assert(std::same_as<typename Container::value_type, T>);
    if constexpr (std::same_as<decltype(values.back()), T&>) {
        // Construct allocator-aware elements directly in their destination.
        values.emplace_back();
        element.read(in, values.back(), c);
    } else {
        // Proxy storage such as vector<bool> cannot supply a T&.
        T value{};
        element.read(in, value, c);
        values.emplace_back(std::move(value));
    }
}
template <class Container, class T>
void read_record_sequence(CRecordInput& in, Container& values, std::size_t count,
                          const CStreamRecordValue<T>& element, const CContext& c) {
    static_assert(std::same_as<typename Container::value_type, T>);
    if (count > c.limits().m_maxCollection)
        throw CLegacyException("record collection exceeds limit");
    values.clear();
    // Do not reserve an unverified count. Populate one element at a time.
    for (std::size_t i = 0; i < count; ++i)
        read_record_element(in, values, element, c);
}
template <class Container, class T>
void write_record_sequence(CRecordOutput& out, const Container& values, std::size_t count,
                           const CStreamRecordValue<T>& element, const CContext& c) {
    static_assert(std::same_as<typename Container::value_type, T>);
    if (count > c.limits().m_maxCollection || count != values.size())
        throw CLegacyException("record collection count mismatch or limit exceeded");
    for (const auto& value : values)
        element.write(out, value, c);
}
// Only call the reader with an independently established exact byte extent,
// never a budget that merely caps the possible size of a consecutive record.
template <class Container, class T>
void read_extent_elements(CRecordInput& in, Container& values, const CStreamRecordValue<T>& element,
                          std::size_t minimum, std::size_t maximum, const CContext& c) {
    maximum = std::min(maximum, c.limits().m_maxCollection);
    if (minimum > maximum)
        throw CLegacyException("record sequence cardinality exceeds limit");
    values.clear();
    while (in.remaining()) {
        if (values.size() >= maximum)
            throw CLegacyException("record sequence cardinality exceeds limit");
        const auto before = in.remaining();
        read_record_element(in, values, element, c);
        if (in.remaining() == before)
            throw CLegacyException("count-free record element consumed no bytes");
    }
    if (values.size() < minimum)
        throw CLegacyException("record sequence has too few elements");
}
template <class Container, class T>
void write_extent_elements(CRecordOutput& out, const Container& values,
                           const CStreamRecordValue<T>& element, std::size_t minimum,
                           std::size_t maximum, const CContext& c) {
    if (values.size() < minimum || values.size() > std::min(maximum, c.limits().m_maxCollection))
        throw CLegacyException("record sequence cardinality exceeds limit");
    for (const auto& value : values) {
        const auto before = out.remaining();
        element.write(out, value, c);
        if (out.remaining() == before)
            throw CLegacyException("count-free record element emitted no bytes");
    }
}
} // namespace stream_detail
/// Consecutive fixed array elements, with no count or additional framing.
/// The exact cardinality is part of the type and of stable physical evidence.
template <std::size_t N, class T>
CStreamRecordValue<std::array<T, N>> record_array(CStreamRecordValue<T> element) {
    std::optional<CBinaryTypeLayout> description;
    if (element.binaryDescription())
        description = CBinaryTypeLayout{
            "record-fixed-array", {std::to_string(N)}, {*element.binaryDescription()}};
    return {[element](auto& in, std::array<T, N>& values, const CContext& c) {
                if (N > c.limits().m_maxCollection)
                    throw CLegacyException("record array exceeds collection limit");
                for (auto& value : values)
                    element.read(in, value, c);
            },
            [element](auto& out, const std::array<T, N>& values, const CContext& c) {
                stream_detail::write_record_sequence(out, values, N, element, c);
            },
            std::move(description)};
}
/// A fixed-count sequence of any composed value, without an encoded count.
template <class Container, class T>
CStreamRecordValue<Container> record_sequence(std::size_t count, CStreamRecordValue<T> element) {
    return {[count, element](auto& in, Container& values, const CContext& c) {
                stream_detail::read_record_sequence(in, values, count, element, c);
            },
            [count, element](auto& out, const Container& values, const CContext& c) {
                stream_detail::write_record_sequence(out, values, count, element, c);
            }};
}
/// A count-free sequence occupying exactly the supplied byte extent, without
/// emitting a count or length. Each element must consume and emit at least one
/// byte. A partial final element is an error, not an end-of-sequence marker.
/// The application may select the extent from a preceding typed local.
template <class Container, class T>
CStreamRecordValue<Container>
record_extent_sequence(std::size_t extent, CStreamRecordValue<T> element, std::size_t minimum = 0,
                       std::size_t maximum = std::numeric_limits<std::size_t>::max()) {
    if (minimum > maximum)
        throw CLegacyException("invalid record sequence cardinality");
    return {
        [extent, element, minimum, maximum](auto& in, Container& values, const CContext& c) {
            if (extent > std::min(in.remaining(), c.limits().m_maxGraphBytes))
                throw CLegacyException("record sequence extent exceeds byte budget");
            detail::CLimitedInput bound(in.m_stream.rdbuf(), extent);
            std::istream input(&bound);
            stream_detail::CRecordInput operation{input, bound};
            auto options = c;
            options.limits().m_maxGraphBytes = extent;
            stream_detail::read_extent_elements(operation, values, element, minimum, maximum,
                                                options);
        },
        [extent, element, minimum, maximum](auto& out, const Container& values, const CContext& c) {
            if (extent > std::min(out.remaining(), c.limits().m_maxGraphBytes))
                throw CLegacyException("record sequence extent exceeds byte budget");
            auto remaining = extent;
            detail::CLimitedOutput bound(out.m_stream.rdbuf(), remaining);
            std::ostream output(&bound);
            stream_detail::CRecordOutput operation{output, remaining};
            auto options = c;
            options.limits().m_maxGraphBytes = extent;
            stream_detail::write_extent_elements(operation, values, element, minimum, maximum,
                                                 options);
            if (remaining)
                throw CLegacyException("record sequence extent mismatch");
        }};
}
/// A sequence using an existing count or item-marker boundary codec.
/// The structural element representation remains independent of that boundary.
template <class Container, class T>
CStreamRecordValue<Container>
record_sequence(std::shared_ptr<const CStreamCollectionCodec> codec_ptr,
                CStreamRecordValue<T> element) {
    stream_detail::require_record_codec(codec_ptr);
    static_assert(std::same_as<typename Container::value_type, T>);
    std::optional<CBinaryTypeLayout> description;
    if (const auto count = codec_ptr->countCodec()) {
        const char* encoding = count == little_endian_index32() ? "uint32-le"
                               : count == varuint_index()       ? "uint32-varuint"
                               : count == network_index32()     ? "uint32-be"
                                                                : nullptr;
        if (encoding && element.binaryDescription())
            description = CBinaryTypeLayout{
                "record-counted-sequence", {encoding}, {*element.binaryDescription()}};
    }
    return {[codec_ptr, element](auto& in, Container& values, const CContext& c) {
                const auto count = codec_ptr->beginRead(in.m_stream, c);
                if (count && *count > c.limits().m_maxCollection)
                    throw CLegacyException("record collection exceeds limit");
                values.clear();
                for (std::size_t i = 0; count ? i < *count : codec_ptr->hasItem(in.m_stream, c);
                     ++i) {
                    if (i >= c.limits().m_maxCollection)
                        throw CLegacyException("record collection exceeds limit");
                    codec_ptr->itemBeginRead(in.m_stream, c, i);
                    stream_detail::read_record_element(in, values, element, c);
                    codec_ptr->itemEndRead(in.m_stream, c);
                }
                codec_ptr->endRead(in.m_stream, c);
            },
            [codec_ptr, element](auto& out, const Container& values, const CContext& c) {
                if (values.size() > c.limits().m_maxCollection)
                    throw CLegacyException("record collection exceeds limit");
                codec_ptr->beginWrite(out.m_stream, values.size(), c);
                std::size_t index = 0;
                for (const auto& value : values) {
                    codec_ptr->itemBeginWrite(out.m_stream, c, index++);
                    element.write(out, value, c);
                    codec_ptr->itemEndWrite(out.m_stream, c);
                }
                codec_ptr->endWrite(out.m_stream, c);
            },
            std::move(description)};
}
} // namespace lo6rs::serialization
