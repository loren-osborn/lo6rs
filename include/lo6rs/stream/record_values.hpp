/** @file
 * @brief Composable byte-oriented values for ordered structural layouts.
 */
#pragma once
#include <lo6rs/stream/record_value.hpp>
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
        }
    }
    bool valid() const noexcept {
        return m_options.m_pRecordTreeWrite->m_bActive;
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
template <class Codec>
RecordStatus validate_record_codec(const std::shared_ptr<const Codec>& codec_ptr,
                                   CCallStackDebugContext& ctx) {
    if (!codec_ptr)
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION, "missing record codec"));
    const auto boundary = require_boundary_impl(codec_ptr->boundaryContract(),
                                                StreamBoundaryContext::CONSECUTIVE_VALUES, ctx);
    if (boundary.encounteredError())
        return boundary;
    return require_representation_impl(codec_ptr->representation(), StreamDocumentKind::BINARY,
                                       ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <class Codec> void require_record_codec(const std::shared_ptr<const Codec>& codec_ptr) {
    CCallStackDebugContext ctx;
    (void)detail::legacy_result_value(validate_record_codec(codec_ptr, ctx));
}
#endif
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
RecordStatus read_record_bytes_impl(CRecordInput& in, String& value, std::size_t size,
                                    const CContext& c, CCallStackDebugContext& ctx) {
    if (size > record_blob_limit(in.remaining(), c))
        LO6RS_FAIL(ctx, CError("record byte extent exceeds remaining budget or blob limit"));
    value.resize(size);
    if (size && !in.m_stream.read(value.data(), static_cast<std::streamsize>(size)))
        LO6RS_FAIL(ctx, CError(ErrorCode::UNEXPECTED_END_OF_INPUT, "truncated record bytes"));
    return std::monostate{};
}
template <class String>
RecordStatus write_record_bytes_impl(CRecordOutput& out, const String& value, std::size_t size,
                                     const CContext& c, CCallStackDebugContext& ctx) {
    if (size > record_blob_limit(out.remaining(), c) || value.size() != size)
        LO6RS_FAIL(ctx, CError("record byte extent mismatch or limit exceeded"));
    return detail::write_bytes_impl(out.m_stream, std::string_view(value), ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <class String>
void read_record_bytes(CRecordInput& in, String& value, std::size_t size, const CContext& c) {
    CCallStackDebugContext ctx;
    (void)legacy_record_value(read_record_bytes_impl(in, value, size, c, ctx));
}
/// @exceptionsonly
template <class String>
void write_record_bytes(CRecordOutput& out, const String& value, std::size_t size,
                        const CContext& c) {
    CCallStackDebugContext ctx;
    (void)legacy_record_value(write_record_bytes_impl(out, value, size, c, ctx));
}
#endif
} // namespace stream_detail

/// Compose an arbitrary typed value with an independently bounded payload
/// frame, including consumer-owned transforming frames. The decoded payload
/// has a separate explicit maximum; the outer record retains its byte budget.
/// Frame callbacks must enforce their own staging limits and consume exactly
/// one payload. No automatic stable Binary description is inferred.
template <class T>
CResult<CStreamRecordValue<T>> tryRecordFramed(CStreamRecordValue<T> inner,
                                               std::shared_ptr<const CStreamFieldCodec> frame_ptr,
                                               std::size_t maximum_decoded_bytes) {
    CCallStackDebugContext ctx;
    using Result = CResult<CStreamRecordValue<T>>;
    const auto frame = stream_detail::require_payload_frame_impl(frame_ptr, ctx);
    if (frame.encounteredError())
        return Result::propagateFailure(frame);
    const auto valid = stream_detail::require_representation_impl(frame_ptr->representation(),
                                                                  StreamDocumentKind::BINARY, ctx);
    if (valid.encounteredError())
        return Result::propagateFailure(valid);
    return CStreamRecordValue<T>{
        [inner, frame_ptr,
         maximum_decoded_bytes](auto& in, T& value, const CContext& c,
                                CCallStackDebugContext& ctx) -> stream_detail::RecordStatus {
            auto nested = c.nestedImpl(ctx);
            if (nested.encounteredError())
                return stream_detail::RecordStatus::propagateFailure(nested);
            auto child = ::lo6rs::detail::take_fresh_success(std::move(nested));
            child.limits().m_maxGraphBytes =
                std::min(c.limits().m_maxGraphBytes, maximum_decoded_bytes);
            auto framed = c;
            framed.limits().m_maxGraphBytes =
                std::min({c.limits().m_maxGraphBytes, in.remaining(),
                          frame_ptr->payloadByteBudget(child.limits().m_maxGraphBytes)});
            return stream_detail::read_framed_value_impl(
                *frame_ptr, in.m_stream, framed,
                [&](std::istream& payload) -> stream_detail::RecordStatus {
                    detail::CLimitedInput bound(payload.rdbuf(), child.limits().m_maxGraphBytes);
                    std::istream decoded(&bound);
                    stream_detail::CRecordInput operation{decoded, bound};
                    const auto status = inner.readImpl(operation, value, child, ctx);
                    if (status.encounteredError())
                        return status;
                    if (payload.rdbuf()->sgetc() != EOF)
                        LO6RS_FAIL(ctx, CError("unconsumed or oversized decoded record payload"));
                    return std::monostate{};
                },
                ctx);
        },
        [inner, frame_ptr,
         maximum_decoded_bytes](auto& out, const T& value, const CContext& c,
                                CCallStackDebugContext& ctx) -> stream_detail::RecordStatus {
            auto nested = c.nestedImpl(ctx);
            if (nested.encounteredError())
                return stream_detail::RecordStatus::propagateFailure(nested);
            auto child = ::lo6rs::detail::take_fresh_success(std::move(nested));
            child.limits().m_maxGraphBytes =
                std::min(c.limits().m_maxGraphBytes, maximum_decoded_bytes);
            auto framed = c;
            framed.limits().m_maxGraphBytes =
                std::min({c.limits().m_maxGraphBytes, out.remaining(),
                          frame_ptr->payloadByteBudget(child.limits().m_maxGraphBytes)});
            return stream_detail::write_framed_value_impl(
                *frame_ptr, out.m_stream, framed,
                [&](std::ostream& payload) {
                    auto remaining = child.limits().m_maxGraphBytes;
                    detail::CLimitedOutput bound(payload.rdbuf(), remaining);
                    std::ostream decoded(&bound);
                    stream_detail::CRecordOutput operation{decoded, remaining};
                    return inner.writeImpl(operation, value, child, ctx);
                },
                ctx);
        }};
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <class T>
CStreamRecordValue<T> record_framed(CStreamRecordValue<T> inner,
                                    std::shared_ptr<const CStreamFieldCodec> frame_ptr,
                                    std::size_t maximum_decoded_bytes) {
    return detail::legacy_result_value(
        tryRecordFramed<T>(std::move(inner), std::move(frame_ptr), maximum_decoded_bytes));
}
#endif

/// Bind an integral semantic value to a consecutive physical integer codec.
template <std::integral T>
CResult<CStreamRecordValue<T>>
tryRecordInteger(std::shared_ptr<const CStreamIntegerCodec> codec_ptr) {
    CCallStackDebugContext ctx;
    const auto valid = stream_detail::validate_record_codec(codec_ptr, ctx);
    if (valid.encounteredError())
        return CResult<CStreamRecordValue<T>>::propagateFailure(valid);
    constexpr auto shape = stream_detail::record_integer_shape<T>();
    return CStreamRecordValue<T>{
        [codec_ptr, shape](auto& in, T& value, const auto&,
                           CCallStackDebugContext& ctx) -> stream_detail::RecordStatus {
            const auto bits = codec_ptr->readImpl(in.m_stream, shape, ctx);
            if (bits.encounteredError())
                return stream_detail::RecordStatus::propagateFailure(bits);
            using U = std::make_unsigned_t<T>;
            if (bits.value() > std::numeric_limits<U>::max())
                LO6RS_FAIL(ctx, CError("record integer exceeds native width"));
            value = std::bit_cast<T>(static_cast<U>(bits.value()));
            return std::monostate{};
        },
        [codec_ptr, shape](auto& out, const T& value, const auto&, CCallStackDebugContext& ctx) {
            return codec_ptr->writeImpl(out.m_stream, std::bit_cast<std::make_unsigned_t<T>>(value),
                                        shape, ctx);
        }};
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <std::integral T>
CStreamRecordValue<T> record_integer(std::shared_ptr<const CStreamIntegerCodec> codec_ptr) {
    return detail::legacy_result_value(tryRecordInteger<T>(std::move(codec_ptr)));
}
#endif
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
    if constexpr (requires(std::istream& in, std::ostream& out, const T& value, const CContext& c,
                           CCallStackDebugContext& ctx) {
                      CCodec<T, F>::readImpl(in, c, ctx);
                      CCodec<T, F>::writeImpl(out, value, c, ctx);
                  }) {
        return {[](auto& in, T& value, const CContext& c,
                   CCallStackDebugContext& ctx) -> stream_detail::RecordStatus {
                    const auto decoded = CCodec<T, F>::readImpl(in.m_stream, c, ctx);
                    if (decoded.encounteredError())
                        return stream_detail::RecordStatus::propagateFailure(decoded);
                    value = decoded.value();
                    return std::monostate{};
                },
                [](auto& out, const T& value, const CContext& c, CCallStackDebugContext& ctx) {
                    return CCodec<T, F>::writeImpl(out.m_stream, value, c, ctx);
                },
                std::move(description)};
    } else {
        return {[](auto& in, T& value, const CContext& c) {
                    value = CCodec<T, F>::read(in.m_stream, c);
                },
                [](auto& out, const T& value, const CContext& c) {
                    CCodec<T, F>::write(out.m_stream, value, c);
                },
                std::move(description)};
    }
}
/// An independent Boolean representation (also usable as an optional-value marker).
inline CResult<CStreamRecordValue<bool>>
tryRecordBoolean(std::shared_ptr<const CStreamBooleanCodec> codec_ptr) {
    CCallStackDebugContext ctx;
    const auto valid = stream_detail::validate_record_codec(codec_ptr, ctx);
    if (valid.encounteredError())
        return CResult<CStreamRecordValue<bool>>::propagateFailure(valid);
    return CStreamRecordValue<bool>{
        [codec_ptr](auto& in, bool& value, const auto&,
                    CCallStackDebugContext& ctx) -> stream_detail::RecordStatus {
            const auto result = codec_ptr->readImpl(in.m_stream, ctx);
            if (result.encounteredError())
                return stream_detail::RecordStatus::propagateFailure(result);
            value = result.value();
            return std::monostate{};
        },
        [codec_ptr](auto& out, const bool& value, const auto&, CCallStackDebugContext& ctx) {
            return codec_ptr->writeImpl(out.m_stream, value, ctx);
        }};
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline CStreamRecordValue<bool>
record_boolean(std::shared_ptr<const CStreamBooleanCodec> codec_ptr) {
    return detail::legacy_result_value(tryRecordBoolean(std::move(codec_ptr)));
}
#endif
/// A string representation independent of document pools and external sections.
/// Assignment preserves the destination string's allocator.
template <class String = std::string>
CResult<CStreamRecordValue<String>>
tryRecordString(std::shared_ptr<const CStreamStringCodec> codec_ptr) {
    CCallStackDebugContext ctx;
    const auto valid = stream_detail::validate_record_codec(codec_ptr, ctx);
    if (valid.encounteredError())
        return CResult<CStreamRecordValue<String>>::propagateFailure(valid);
    if (codec_ptr->poolRequirement() != StreamPoolRequirement::NONE ||
        !codec_ptr->sectionDependencies().empty())
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                               "record string requires an independent codec"));
    return CStreamRecordValue<String>{
        [codec_ptr](auto& in, String& value, const CContext& c,
                    CCallStackDebugContext& ctx) -> stream_detail::RecordStatus {
            auto options = c;
            options.limits().m_maxGraphBytes = in.remaining();
            const auto data = codec_ptr->readImpl(in.m_stream, options, {}, ctx);
            if (data.encounteredError())
                return stream_detail::RecordStatus::propagateFailure(data);
            if (data.value().size() > c.limits().m_maxString)
                LO6RS_FAIL(ctx,
                           CError(ErrorCode::STRING_LIMIT_EXCEEDED, "record string exceeds limit"));
            value.assign(data.value().data(), data.value().size());
            return std::monostate{};
        },
        [codec_ptr](auto& out, const String& value, const CContext& c,
                    CCallStackDebugContext& ctx) -> stream_detail::RecordStatus {
            if (value.size() > c.limits().m_maxString)
                LO6RS_FAIL(ctx,
                           CError(ErrorCode::STRING_LIMIT_EXCEEDED, "record string exceeds limit"));
            auto options = c;
            options.limits().m_maxGraphBytes = out.remaining();
            return codec_ptr->writeImpl(out.m_stream, std::string_view(value), options, {}, ctx);
        }};
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <class String = std::string>
CStreamRecordValue<String> record_string(std::shared_ptr<const CStreamStringCodec> codec_ptr) {
    return detail::legacy_result_value(tryRecordString<String>(std::move(codec_ptr)));
}
#endif
/// Unprefixed bytes with a fixed physical extent; no independent length field.
template <class String = std::string> CStreamRecordValue<String> record_bytes(std::size_t size) {
    return {[size](auto& in, String& value, const CContext& c, CCallStackDebugContext& ctx) {
                return stream_detail::read_record_bytes_impl(in, value, size, c, ctx);
            },
            [size](auto& out, const String& value, const CContext& c, CCallStackDebugContext& ctx) {
                return stream_detail::write_record_bytes_impl(out, value, size, c, ctx);
            }};
}
/// Compose nullability independently of the element representation or its containing collection.
template <class T>
CStreamRecordValue<std::optional<T>> record_optional(CStreamRecordValue<T> element,
                                                     CStreamRecordValue<bool> presence) {
    return {[element, presence](auto& in, std::optional<T>& value, const CContext& c,
                                CCallStackDebugContext& ctx) -> stream_detail::RecordStatus {
                bool present = false;
                const auto status = presence.readImpl(in, present, c, ctx);
                if (status.encounteredError())
                    return status;
                if (!present) {
                    value.reset();
                    return std::monostate{};
                }
                if (!c.limits().m_maxCollection)
                    LO6RS_FAIL(ctx, CError("record optional exceeds collection limit"));
                return element.readImpl(in, value.emplace(), c, ctx);
            },
            [element, presence](auto& out, const std::optional<T>& value, const CContext& c,
                                CCallStackDebugContext& ctx) -> stream_detail::RecordStatus {
                if (value && !c.limits().m_maxCollection)
                    LO6RS_FAIL(ctx, CError("record optional exceeds collection limit"));
                const auto status = presence.writeImpl(out, value.has_value(), c, ctx);
                if (status.encounteredError() || !value)
                    return status;
                return element.writeImpl(out, *value, c, ctx);
            }};
}
/// Nullable owning storage with a caller-selected presence representation.
/// The nonnull codec constructs a fresh privately owned value; it must not
/// resolve an existing identity. No implicit graph reference is introduced.
template <class T>
CStreamRecordValue<std::shared_ptr<T>>
record_nullable_shared(CStreamRecordValue<std::shared_ptr<T>> element,
                       CStreamRecordValue<bool> presence) {
    return {[element, presence](auto& in, std::shared_ptr<T>& value, const CContext& c,
                                CCallStackDebugContext& ctx) -> stream_detail::RecordStatus {
                bool present = false;
                const auto status = presence.readImpl(in, present, c, ctx);
                if (status.encounteredError())
                    return status;
                if (!present) {
                    value.reset();
                    return std::monostate{};
                }
                std::shared_ptr<T> next;
                const auto decoded = element.readImpl(in, next, c, ctx);
                if (decoded.encounteredError())
                    return decoded;
                if (!next)
                    LO6RS_FAIL(ctx, CError("nonnull shared record body returned null"));
                value = std::move(next);
                return std::monostate{};
            },
            [element, presence](auto& out, const std::shared_ptr<T>& value, const CContext& c,
                                CCallStackDebugContext& ctx) -> stream_detail::RecordStatus {
                const auto status = presence.writeImpl(out, static_cast<bool>(value), c, ctx);
                if (status.encounteredError() || !value)
                    return status;
                return element.writeImpl(out, value, c, ctx);
            }};
}
namespace stream_detail {
template <class Container, class T>
RecordStatus read_record_element_impl(CRecordInput& in, Container& values,
                                      const CStreamRecordValue<T>& element, const CContext& c,
                                      CCallStackDebugContext& ctx) {
    static_assert(std::same_as<typename Container::value_type, T>);
    if constexpr (std::same_as<decltype(values.back()), T&>) {
        values.emplace_back();
        return element.readImpl(in, values.back(), c, ctx);
    } else {
        T value{};
        const auto status = element.readImpl(in, value, c, ctx);
        if (status.encounteredError())
            return status;
        values.emplace_back(std::move(value));
        return std::monostate{};
    }
}
template <class Container, class T>
RecordStatus read_record_sequence_impl(CRecordInput& in, Container& values, std::size_t count,
                                       const CStreamRecordValue<T>& element, const CContext& c,
                                       CCallStackDebugContext& ctx) {
    if (count > c.limits().m_maxCollection)
        LO6RS_FAIL(ctx, CError("record collection exceeds limit"));
    values.clear();
    for (std::size_t i = 0; i < count; ++i) {
        const auto status = read_record_element_impl(in, values, element, c, ctx);
        if (status.encounteredError())
            return status;
    }
    return std::monostate{};
}
template <class Container, class T>
RecordStatus write_record_sequence_impl(CRecordOutput& out, const Container& values,
                                        std::size_t count, const CStreamRecordValue<T>& element,
                                        const CContext& c, CCallStackDebugContext& ctx) {
    static_assert(std::same_as<typename Container::value_type, T>);
    if (count > c.limits().m_maxCollection || count != values.size())
        LO6RS_FAIL(ctx, CError("record collection count mismatch or limit exceeded"));
    for (const auto& value : values) {
        const auto status = element.writeImpl(out, value, c, ctx);
        if (status.encounteredError())
            return status;
    }
    return std::monostate{};
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <class Container, class T>
void read_record_element(CRecordInput& in, Container& values, const CStreamRecordValue<T>& element,
                         const CContext& c) {
    CCallStackDebugContext ctx;
    (void)legacy_record_value(read_record_element_impl(in, values, element, c, ctx));
}
/// @exceptionsonly
template <class Container, class T>
void read_record_sequence(CRecordInput& in, Container& values, std::size_t count,
                          const CStreamRecordValue<T>& element, const CContext& c) {
    CCallStackDebugContext ctx;
    (void)legacy_record_value(read_record_sequence_impl(in, values, count, element, c, ctx));
}
/// @exceptionsonly
template <class Container, class T>
void write_record_sequence(CRecordOutput& out, const Container& values, std::size_t count,
                           const CStreamRecordValue<T>& element, const CContext& c) {
    CCallStackDebugContext ctx;
    (void)legacy_record_value(write_record_sequence_impl(out, values, count, element, c, ctx));
}
#endif
// Only call the reader with an independently established exact byte extent,
// never a budget that merely caps the possible size of a consecutive record.
template <class Container, class T>
RecordStatus read_extent_elements_impl(CRecordInput& in, Container& values,
                                       const CStreamRecordValue<T>& element, std::size_t minimum,
                                       std::size_t maximum, const CContext& c,
                                       CCallStackDebugContext& ctx) {
    maximum = std::min(maximum, c.limits().m_maxCollection);
    if (minimum > maximum)
        LO6RS_FAIL(ctx, CError("record sequence cardinality exceeds limit"));
    values.clear();
    while (in.remaining()) {
        if (values.size() >= maximum)
            LO6RS_FAIL(ctx, CError("record sequence cardinality exceeds limit"));
        const auto before = in.remaining();
        const auto status = read_record_element_impl(in, values, element, c, ctx);
        if (status.encounteredError())
            return status;
        if (in.remaining() == before)
            LO6RS_FAIL(ctx, CError("count-free record element consumed no bytes"));
    }
    if (values.size() < minimum)
        LO6RS_FAIL(ctx, CError("record sequence has too few elements"));
    return std::monostate{};
}
template <class Container, class T>
RecordStatus write_extent_elements_impl(CRecordOutput& out, const Container& values,
                                        const CStreamRecordValue<T>& element, std::size_t minimum,
                                        std::size_t maximum, const CContext& c,
                                        CCallStackDebugContext& ctx) {
    if (values.size() < minimum || values.size() > std::min(maximum, c.limits().m_maxCollection))
        LO6RS_FAIL(ctx, CError("record sequence cardinality exceeds limit"));
    for (const auto& value : values) {
        const auto before = out.remaining();
        const auto status = element.writeImpl(out, value, c, ctx);
        if (status.encounteredError())
            return status;
        if (out.remaining() == before)
            LO6RS_FAIL(ctx, CError("count-free record element emitted no bytes"));
    }
    return std::monostate{};
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <class Container, class T>
void read_extent_elements(CRecordInput& in, Container& values, const CStreamRecordValue<T>& element,
                          std::size_t minimum, std::size_t maximum, const CContext& c) {
    CCallStackDebugContext ctx;
    (void)legacy_record_value(
        read_extent_elements_impl(in, values, element, minimum, maximum, c, ctx));
}
/// @exceptionsonly
template <class Container, class T>
void write_extent_elements(CRecordOutput& out, const Container& values,
                           const CStreamRecordValue<T>& element, std::size_t minimum,
                           std::size_t maximum, const CContext& c) {
    CCallStackDebugContext ctx;
    (void)legacy_record_value(
        write_extent_elements_impl(out, values, element, minimum, maximum, c, ctx));
}
#endif
} // namespace stream_detail
/// Consecutive fixed array elements, with no count or additional framing.
/// The exact cardinality is part of the type and of stable physical evidence.
template <std::size_t N, class T>
CStreamRecordValue<std::array<T, N>> record_array(CStreamRecordValue<T> element) {
    std::optional<CBinaryTypeLayout> description;
    if (element.binaryDescription())
        description = CBinaryTypeLayout{
            "record-fixed-array", {std::to_string(N)}, {*element.binaryDescription()}};
    return {[element](auto& in, std::array<T, N>& values, const CContext& c,
                      CCallStackDebugContext& ctx) -> stream_detail::RecordStatus {
                if (N > c.limits().m_maxCollection)
                    LO6RS_FAIL(ctx, CError("record array exceeds collection limit"));
                for (auto& value : values) {
                    const auto status = element.readImpl(in, value, c, ctx);
                    if (status.encounteredError())
                        return status;
                }
                return std::monostate{};
            },
            [element](auto& out, const std::array<T, N>& values, const CContext& c,
                      CCallStackDebugContext& ctx) {
                return stream_detail::write_record_sequence_impl(out, values, N, element, c, ctx);
            },
            std::move(description)};
}
/// A fixed-count sequence of any composed value, without an encoded count.
template <class Container, class T>
CStreamRecordValue<Container> record_sequence(std::size_t count, CStreamRecordValue<T> element) {
    return {[count, element](auto& in, Container& values, const CContext& c,
                             CCallStackDebugContext& ctx) {
                return stream_detail::read_record_sequence_impl(in, values, count, element, c, ctx);
            },
            [count, element](auto& out, const Container& values, const CContext& c,
                             CCallStackDebugContext& ctx) {
                return stream_detail::write_record_sequence_impl(out, values, count, element, c,
                                                                 ctx);
            }};
}
/// A count-free sequence occupying exactly the supplied byte extent, without
/// emitting a count or length. Each element must consume and emit at least one
/// byte. A partial final element is an error, not an end-of-sequence marker.
/// The application may select the extent from a preceding typed local.
template <class Container, class T>
CResult<CStreamRecordValue<Container>>
tryRecordExtentSequence(std::size_t extent, CStreamRecordValue<T> element, std::size_t minimum = 0,
                        std::size_t maximum = std::numeric_limits<std::size_t>::max()) {
    CCallStackDebugContext ctx;
    if (minimum > maximum)
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                               "invalid record sequence cardinality"));
    return CStreamRecordValue<Container>{
        [extent, element, minimum,
         maximum](auto& in, Container& values, const CContext& c,
                  CCallStackDebugContext& ctx) -> stream_detail::RecordStatus {
            if (extent > std::min(in.remaining(), c.limits().m_maxGraphBytes))
                LO6RS_FAIL(ctx, CError("record sequence extent exceeds byte budget"));
            detail::CLimitedInput bound(in.m_stream.rdbuf(), extent);
            std::istream input(&bound);
            stream_detail::CRecordInput operation{input, bound};
            auto options = c;
            options.limits().m_maxGraphBytes = extent;
            return stream_detail::read_extent_elements_impl(operation, values, element, minimum,
                                                            maximum, options, ctx);
        },
        [extent, element, minimum,
         maximum](auto& out, const Container& values, const CContext& c,
                  CCallStackDebugContext& ctx) -> stream_detail::RecordStatus {
            if (extent > std::min(out.remaining(), c.limits().m_maxGraphBytes))
                LO6RS_FAIL(ctx, CError("record sequence extent exceeds byte budget"));
            auto remaining = extent;
            detail::CLimitedOutput bound(out.m_stream.rdbuf(), remaining);
            std::ostream output(&bound);
            stream_detail::CRecordOutput operation{output, remaining};
            auto options = c;
            options.limits().m_maxGraphBytes = extent;
            const auto status = stream_detail::write_extent_elements_impl(
                operation, values, element, minimum, maximum, options, ctx);
            if (status.encounteredError())
                return status;
            if (remaining)
                LO6RS_FAIL(ctx, CError("record sequence extent mismatch"));
            return std::monostate{};
        }};
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <class Container, class T>
CStreamRecordValue<Container>
record_extent_sequence(std::size_t extent, CStreamRecordValue<T> element, std::size_t minimum = 0,
                       std::size_t maximum = std::numeric_limits<std::size_t>::max()) {
    return detail::legacy_result_value(
        tryRecordExtentSequence<Container>(extent, std::move(element), minimum, maximum));
}
#endif
/// A sequence using an existing count or item-marker boundary codec.
/// The structural element representation remains independent of that boundary.
template <class Container, class T>
CResult<CStreamRecordValue<Container>>
tryRecordSequence(std::shared_ptr<const CStreamCollectionCodec> codec_ptr,
                  CStreamRecordValue<T> element) {
    CCallStackDebugContext ctx;
    const auto valid = stream_detail::validate_record_codec(codec_ptr, ctx);
    if (valid.encounteredError())
        return CResult<CStreamRecordValue<Container>>::propagateFailure(valid);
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
    using Status = stream_detail::RecordStatus;
    return CStreamRecordValue<Container>{
        [codec_ptr, element](auto& in, Container& values, const CContext& c,
                             CCallStackDebugContext& ctx) -> Status {
            const auto count = codec_ptr->beginReadImpl(in.m_stream, c, ctx);
            if (count.encounteredError())
                return Status::propagateFailure(count);
            if (count.value() && *count.value() > c.limits().m_maxCollection)
                LO6RS_FAIL(ctx, CError("record collection exceeds limit"));
            values.clear();
            for (std::size_t i = 0;; ++i) {
                if (count.value()) {
                    if (i == *count.value())
                        break;
                } else {
                    const auto more = codec_ptr->hasItemImpl(in.m_stream, c, ctx);
                    if (more.encounteredError())
                        return Status::propagateFailure(more);
                    if (!more.value())
                        break;
                }
                if (i >= c.limits().m_maxCollection)
                    LO6RS_FAIL(ctx, CError("record collection exceeds limit"));
                const auto begin = codec_ptr->itemBeginReadImpl(in.m_stream, c, i, ctx);
                if (begin.encounteredError())
                    return begin;
                const auto status =
                    stream_detail::read_record_element_impl(in, values, element, c, ctx);
                if (status.encounteredError())
                    return status;
                const auto end = codec_ptr->itemEndReadImpl(in.m_stream, c, ctx);
                if (end.encounteredError())
                    return end;
            }
            return codec_ptr->endReadImpl(in.m_stream, c, ctx);
        },
        [codec_ptr, element](auto& out, const Container& values, const CContext& c,
                             CCallStackDebugContext& ctx) -> Status {
            if (values.size() > c.limits().m_maxCollection)
                LO6RS_FAIL(ctx, CError("record collection exceeds limit"));
            const auto begin = codec_ptr->beginWriteImpl(out.m_stream, values.size(), c, ctx);
            if (begin.encounteredError())
                return begin;
            std::size_t index = 0;
            for (const auto& value : values) {
                const auto item_begin =
                    codec_ptr->itemBeginWriteImpl(out.m_stream, c, index++, ctx);
                if (item_begin.encounteredError())
                    return item_begin;
                const auto status = element.writeImpl(out, value, c, ctx);
                if (status.encounteredError())
                    return status;
                const auto end = codec_ptr->itemEndWriteImpl(out.m_stream, c, ctx);
                if (end.encounteredError())
                    return end;
            }
            return codec_ptr->endWriteImpl(out.m_stream, c, ctx);
        },
        std::move(description)};
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <class Container, class T>
CStreamRecordValue<Container>
record_sequence(std::shared_ptr<const CStreamCollectionCodec> codec_ptr,
                CStreamRecordValue<T> element) {
    return detail::legacy_result_value(
        tryRecordSequence<Container>(std::move(codec_ptr), std::move(element)));
}
#endif
} // namespace lo6rs::serialization
