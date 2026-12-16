/** @file
 * @brief Payload framing, independent skipping and checked continuations.
 */
#pragma once
#include <lo6rs/detail/bounded_stream.hpp>
#include <lo6rs/detail/checked_continuation.hpp>
#include <lo6rs/formats/context.hpp>
#include <lo6rs/formats/byte_io.hpp>
#include <lo6rs/formats/primitive_write.hpp>
#include <lo6rs/stream/indices.hpp>
#include <algorithm>
#include <array>
#include <limits>
#include <sstream>

namespace lo6rs::serialization {
enum class StreamFieldSkipping { UNSUPPORTED, SUPPORTED };
/// Delimit one arbitrary payload. Read/write invoke the supplied continuation
/// synchronously exactly once; a skippable frame can consume a payload without
/// invoking a semantic decoder. The continuation and stream must not be retained.
/// A frame must propagate continuation failure rather than treating it as success.
using FieldStatus = CResult<std::monostate>;
using FieldWriter = std::function<FieldStatus(std::ostream&)>;
using FieldReader = std::function<FieldStatus(std::istream&)>;
class CStreamFieldCodec {
public:
    virtual ~CStreamFieldCodec() = default;
    virtual StreamRepresentation representation() const noexcept = 0;
    /// Representation of the complete framed payload. Ordinary framing cannot
    /// make arbitrary binary bytes text-compatible; transforming frames may
    /// override this to describe the representation they actually expose.
    virtual StreamRepresentation
    payloadRepresentation(StreamRepresentation payload) const noexcept {
        return representation() == StreamRepresentation::TEXT_COMPATIBLE &&
                       payload == StreamRepresentation::TEXT_COMPATIBLE
                   ? StreamRepresentation::TEXT_COMPATIBLE
                   : StreamRepresentation::BINARY_ONLY;
    }
    /// Staging budget sufficient for a decoded payload of at most this size.
    /// Transforming frames account for expansion; framing metadata is excluded.
    /// Saturate at the maximum size_t when the bound cannot be represented.
    virtual std::size_t payloadByteBudget(std::size_t decoded_limit) const noexcept {
        return decoded_limit;
    }
    virtual StreamFieldSkipping skipping() const noexcept = 0;
    // Existing third-party framing components retain their former contract.
    virtual CStreamBoundary boundaryContract() const noexcept {
        return {skipping() == StreamFieldSkipping::SUPPORTED ? StreamBoundaryKind::INTRINSIC
                                                             : StreamBoundaryKind::DELEGATED};
    }
#if LO6RS_HAS_EXCEPTIONS
    // Transitional contract for existing application-defined frames. New
    // implementations override the result contract via CNativeFieldCodec.
    /// @exceptionsonly
    virtual void write(std::ostream&, const CContext&,
                       const std::function<void(std::ostream&)>&) const = 0;
    /// @exceptionsonly
    virtual void read(std::istream&, const CContext&,
                      const std::function<void(std::istream&)>&) const = 0;
    /// @exceptionsonly
    virtual void skip(std::istream&, const CContext&) const = 0;
    /// @exceptionsonly
    virtual FieldStatus writeImpl(std::ostream& out, const CContext& c, const FieldWriter& value,
                                  CCallStackDebugContext& ctx) const {
        std::optional<FieldStatus> failure;
        try {
            write(out, c, [&](std::ostream& payload) {
                const auto status = value(payload);
                if (status.encounteredError() && !failure)
                    failure.emplace(status);
                (void)detail::legacy_result_value(status);
            });
        } catch (const CLegacyException& error) {
            if (failure)
                return *failure;
            LO6RS_FAIL(ctx, error.diagnostic());
        }
        if (failure)
            return *failure;
        return std::monostate{};
    }
    /// @exceptionsonly
    virtual FieldStatus readImpl(std::istream& in, const CContext& c, const FieldReader& value,
                                 CCallStackDebugContext& ctx) const {
        std::optional<FieldStatus> failure;
        try {
            read(in, c, [&](std::istream& payload) {
                const auto status = value(payload);
                if (status.encounteredError() && !failure)
                    failure.emplace(status);
                (void)detail::legacy_result_value(status);
            });
        } catch (const CLegacyException& error) {
            if (failure)
                return *failure;
            LO6RS_FAIL(ctx, error.diagnostic());
        }
        if (failure)
            return *failure;
        return std::monostate{};
    }
    /// @exceptionsonly
    virtual FieldStatus skipImpl(std::istream& in, const CContext& c,
                                 CCallStackDebugContext& ctx) const {
        try {
            skip(in, c);
            return std::monostate{};
        } catch (const CLegacyException& error) {
            LO6RS_FAIL(ctx, error.diagnostic());
        }
    }
#else
    virtual FieldStatus writeImpl(std::ostream&, const CContext&, const FieldWriter&,
                                  CCallStackDebugContext&) const = 0;
    virtual FieldStatus readImpl(std::istream&, const CContext&, const FieldReader&,
                                 CCallStackDebugContext&) const = 0;
    virtual FieldStatus skipImpl(std::istream&, const CContext&, CCallStackDebugContext&) const = 0;
#endif
};
/// Base for result-native frame implementations. Legacy callbacks are only
/// adapters on exception-capable builds, never part of the native call chain.
class CNativeFieldCodec : public CStreamFieldCodec {
public:
    virtual FieldStatus writeImpl(std::ostream&, const CContext&, const FieldWriter&,
                                  CCallStackDebugContext&) const override = 0;
    virtual FieldStatus readImpl(std::istream&, const CContext&, const FieldReader&,
                                 CCallStackDebugContext&) const override = 0;
    virtual FieldStatus skipImpl(std::istream&, const CContext&,
                                 CCallStackDebugContext&) const override = 0;
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void write(std::ostream& out, const CContext& c,
               const std::function<void(std::ostream&)>& value) const final {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(writeImpl(
            out, c,
            [&](std::ostream& payload) -> FieldStatus {
                value(payload);
                return std::monostate{};
            },
            ctx));
    }
    /// @exceptionsonly
    void read(std::istream& in, const CContext& c,
              const std::function<void(std::istream&)>& value) const final {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(readImpl(
            in, c,
            [&](std::istream& payload) -> FieldStatus {
                value(payload);
                return std::monostate{};
            },
            ctx));
    }
    /// @exceptionsonly
    void skip(std::istream& in, const CContext& c) const final {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(skipImpl(in, c, ctx));
    }
#endif
};
/// One decoded byte and the byte following the configured escape prefix.
struct CFieldEscapeMapping {
    char m_decoded;
    char m_code;
};
/// Exact single-byte delimiter framing; no implicit whitespace consumption.
/// Explicit mappings override the default identity escapes for the closing
/// delimiter and the escape prefix. Encoded escape codes must be unique.
struct CFieldDelimiterOptions {
    std::optional<char> m_open;
    char m_close = '\0';
    std::optional<char> m_escape;
    memory::Vector<CFieldEscapeMapping> m_mappings;
};
namespace stream_detail {
using FrameResult = CResult<std::shared_ptr<const CStreamFieldCodec>>;
class CPositionalField final : public CNativeFieldCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::TEXT_COMPATIBLE;
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::UNSUPPORTED;
    }
    FieldStatus writeImpl(std::ostream& out, const CContext&, const FieldWriter& value,
                          CCallStackDebugContext&) const override {
        return value(out);
    }
    FieldStatus readImpl(std::istream& in, const CContext&, const FieldReader& value,
                         CCallStackDebugContext&) const override {
        return value(in);
    }
    FieldStatus skipImpl(std::istream&, const CContext&,
                         CCallStackDebugContext& ctx) const override {
        LO6RS_FAIL(ctx, CError("cannot skip positional stream field"));
    }
};
// A bounded continuation may observe EOF, but must consume the whole payload.
inline CResult<std::string> stage_payload_impl(const CContext& c, const FieldWriter& value,
                                               CCallStackDebugContext& ctx) {
    std::stringbuf buffer;
    auto remaining = c.limits().m_maxGraphBytes;
    detail::CLimitedOutput bounded(&buffer, remaining);
    std::ostream staged(&bounded);
    const auto status = value(staged);
    if (status.encounteredError())
        return CResult<std::string>::propagateFailure(status);
    if (!staged)
        LO6RS_FAIL(ctx, CError("stream payload write budget exceeded"));
    return std::move(buffer).str();
}
inline FieldStatus read_payload_impl(std::istream& in, std::size_t size, const FieldReader& value,
                                     CCallStackDebugContext& ctx) {
    if (!in || !in.rdbuf() || !detail::input_configuration_supported(in))
        LO6RS_FAIL(ctx, detail::byte_read_error(in));
    detail::CLimitedInput bounded(in.rdbuf(), size);
    std::istream field(&bounded);
    const auto status = value(field);
    if (status.encounteredError())
        return status;
    if (!field || bounded.remaining())
        LO6RS_FAIL(ctx, CError("stream payload extent mismatch"));
    return std::monostate{};
}
inline FieldStatus skip_payload_impl(std::istream& in, std::size_t n, CCallStackDebugContext& ctx) {
    if (!detail::input_configuration_supported(in))
        LO6RS_FAIL(ctx, detail::byte_read_error(in));
    std::array<char, 4096> scratch{};
    while (n) {
        const auto chunk = std::min(n, scratch.size());
        bool read_bool = false;
#if LO6RS_HAS_EXCEPTIONS
        try {
            read_bool =
                static_cast<bool>(in.read(scratch.data(), static_cast<std::streamsize>(chunk)));
        } catch (const std::ios_base::failure&) {
        }
#else
        read_bool = static_cast<bool>(in.read(scratch.data(), static_cast<std::streamsize>(chunk)));
#endif
        if (!read_bool)
            LO6RS_FAIL(ctx, detail::byte_read_error(in));
        n -= chunk;
    }
    return std::monostate{};
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::string stage_payload(const CContext& c,
                                 const std::function<void(std::ostream&)>& value) {
    CCallStackDebugContext ctx;
    return detail::legacy_result_value(stage_payload_impl(
        c,
        [&](std::ostream& out) -> FieldStatus {
            value(out);
            return std::monostate{};
        },
        ctx));
}
/// @exceptionsonly
inline void read_payload(std::istream& in, std::size_t size,
                         const std::function<void(std::istream&)>& value) {
    CCallStackDebugContext ctx;
    (void)detail::legacy_result_value(read_payload_impl(
        in, size,
        [&](std::istream& payload) -> FieldStatus {
            value(payload);
            return std::monostate{};
        },
        ctx));
}
/// @exceptionsonly
inline void skip_payload(std::istream& in, std::size_t n) {
    CCallStackDebugContext ctx;
    (void)detail::legacy_result_value(skip_payload_impl(in, n, ctx));
}
#endif
class CLengthField final : public CNativeFieldCodec {
    std::shared_ptr<const CStreamIndexCodec> m_pLength;
    std::size_t m_prefixBytes;
    CLengthField(std::shared_ptr<const CStreamIndexCodec> length_ptr, std::size_t prefix)
        : m_pLength(std::move(length_ptr)), m_prefixBytes(prefix) {}
    CResult<std::size_t> size(std::istream& in, const CContext& c,
                              CCallStackDebugContext& ctx) const {
        std::size_t n = 0;
        if (m_prefixBytes) {
            const auto status = read_payload_impl(
                in, m_prefixBytes,
                [&](std::istream& prefix) -> FieldStatus {
                    const auto result = m_pLength->readImpl(prefix, ctx);
                    if (result.encounteredError())
                        return FieldStatus::propagateFailure(result);
                    n = result.value();
                    return std::monostate{};
                },
                ctx);
            if (status.encounteredError())
                return CResult<std::size_t>::propagateFailure(status);
            if (n < m_prefixBytes)
                LO6RS_FAIL(ctx, CError("inclusive stream length smaller than its prefix"));
            n -= m_prefixBytes;
        } else {
            const auto result = m_pLength->readImpl(in, ctx);
            if (result.encounteredError())
                return result;
            n = result.value();
        }
        if (n > c.limits().m_maxGraphBytes)
            LO6RS_FAIL(ctx, CError("stream field byte limit exceeded"));
        return n;
    }

public:
    static FrameResult createImpl(std::shared_ptr<const CStreamIndexCodec> length_ptr,
                                  bool inclusive, CCallStackDebugContext& ctx) {
        if (!length_ptr)
            LO6RS_FAIL(ctx, CError("missing field length codec"));
        const auto boundary = length_ptr->boundaryContract();
        const auto valid = require_index_boundary_impl(boundary, ctx);
        if (valid.encounteredError())
            return FrameResult::propagateFailure(valid);
        if (inclusive && boundary.m_kind != StreamBoundaryKind::FIXED_BYTES)
            LO6RS_FAIL(ctx, CError("inclusive stream length requires fixed-width prefix"));
        const auto prefix = inclusive ? *boundary.m_fixedBytes : 0;
        return std::shared_ptr<const CStreamFieldCodec>(
            new CLengthField(std::move(length_ptr), prefix));
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::BYTE_LENGTH_PREFIX};
    }
    StreamRepresentation representation() const noexcept override {
        return m_pLength->representation();
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::SUPPORTED;
    }
    FieldStatus writeImpl(std::ostream& out, const CContext& c, const FieldWriter& value,
                          CCallStackDebugContext& ctx) const override {
        const auto bytes = stage_payload_impl(c, value, ctx);
        if (bytes.encounteredError())
            return FieldStatus::propagateFailure(bytes);
        if (m_prefixBytes) {
            if (bytes.value().size() > std::numeric_limits<std::size_t>::max() - m_prefixBytes)
                LO6RS_FAIL(ctx, CError("inclusive stream length overflow"));
            auto limit = c;
            limit.limits().m_maxGraphBytes = m_prefixBytes;
            const auto prefix = stage_payload_impl(
                limit,
                [&](std::ostream& encoded) {
                    return m_pLength->writeImpl(encoded, bytes.value().size() + m_prefixBytes, ctx);
                },
                ctx);
            if (prefix.encounteredError())
                return FieldStatus::propagateFailure(prefix);
            if (prefix.value().size() != m_prefixBytes)
                LO6RS_FAIL(ctx, CError("inclusive stream length prefix extent mismatch"));
            const auto status = detail::write_bytes_impl(out, prefix.value(), ctx);
            if (status.encounteredError())
                return status;
        } else {
            const auto status = m_pLength->writeImpl(out, bytes.value().size(), ctx);
            if (status.encounteredError())
                return status;
        }
        return detail::write_bytes_impl(out, bytes.value(), ctx);
    }
    FieldStatus readImpl(std::istream& in, const CContext& c, const FieldReader& value,
                         CCallStackDebugContext& ctx) const override {
        const auto n = size(in, c, ctx);
        if (n.encounteredError())
            return FieldStatus::propagateFailure(n);
        return read_payload_impl(in, n.value(), value, ctx);
    }
    FieldStatus skipImpl(std::istream& in, const CContext& c,
                         CCallStackDebugContext& ctx) const override {
        const auto n = size(in, c, ctx);
        if (n.encounteredError())
            return FieldStatus::propagateFailure(n);
        return skip_payload_impl(in, n.value(), ctx);
    }
};
class CFixedField final : public CNativeFieldCodec {
    std::size_t m_bytes;
    explicit CFixedField(std::size_t bytes) : m_bytes(bytes) {}
    FieldStatus check(const CContext& c, CCallStackDebugContext& ctx) const {
        if (m_bytes > c.limits().m_maxGraphBytes)
            LO6RS_FAIL(ctx, CError("fixed stream payload exceeds byte limit"));
        return std::monostate{};
    }

public:
    static FrameResult createImpl(std::size_t bytes, CCallStackDebugContext& ctx) {
        const auto valid = validate_boundary_impl({StreamBoundaryKind::FIXED_BYTES, bytes}, ctx);
        if (valid.encounteredError())
            return FrameResult::propagateFailure(valid);
        return std::shared_ptr<const CStreamFieldCodec>(new CFixedField(bytes));
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::TEXT_COMPATIBLE;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::FIXED_BYTES, m_bytes};
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::SUPPORTED;
    }
    FieldStatus writeImpl(std::ostream& out, const CContext& c, const FieldWriter& value,
                          CCallStackDebugContext& ctx) const override {
        const auto valid = check(c, ctx);
        if (valid.encounteredError())
            return valid;
        auto limit = c;
        limit.limits().m_maxGraphBytes = m_bytes;
        const auto bytes = stage_payload_impl(limit, value, ctx);
        if (bytes.encounteredError())
            return FieldStatus::propagateFailure(bytes);
        if (bytes.value().size() != m_bytes)
            LO6RS_FAIL(ctx, CError("fixed stream payload extent mismatch"));
        return detail::write_bytes_impl(out, bytes.value(), ctx);
    }
    FieldStatus readImpl(std::istream& in, const CContext& c, const FieldReader& value,
                         CCallStackDebugContext& ctx) const override {
        const auto valid = check(c, ctx);
        if (valid.encounteredError())
            return valid;
        return read_payload_impl(in, m_bytes, value, ctx);
    }
    FieldStatus skipImpl(std::istream& in, const CContext& c,
                         CCallStackDebugContext& ctx) const override {
        const auto valid = check(c, ctx);
        if (valid.encounteredError())
            return valid;
        return skip_payload_impl(in, m_bytes, ctx);
    }
};
class CTerminatorField final : public CNativeFieldCodec {
    std::optional<char> m_open;
    char m_end;
    std::optional<char> m_escape;
    std::array<std::optional<char>, 256> m_encode{};
    std::array<std::optional<char>, 256> m_decode{};
    StreamRepresentation m_representation = StreamRepresentation::BINARY_ONLY;

    static unsigned byte_index(char b) noexcept {
        return static_cast<unsigned char>(b);
    }
    static bool printable(char b) noexcept {
        return byte_index(b) >= 32 && byte_index(b) <= 126;
    }
    explicit CTerminatorField(const CFieldDelimiterOptions& options)
        : m_open(options.m_open), m_end(options.m_close), m_escape(options.m_escape) {}
    FieldStatus add_mapping(char decoded, char code, CCallStackDebugContext& ctx) {
        auto& encoded = m_encode[byte_index(decoded)];
        auto& original = m_decode[byte_index(code)];
        if (encoded || original)
            LO6RS_FAIL(ctx, CError("duplicate stream escape mapping"));
        encoded = code;
        original = decoded;
        if (!printable(code))
            m_representation = StreamRepresentation::BINARY_ONLY;
        return std::monostate{};
    }
    template <class Consume>
    FieldStatus scan(std::istream& in, const CContext& c, Consume consume,
                     CCallStackDebugContext& ctx) const {
        if (m_open) {
            const auto opening = detail::read_byte_impl(in, ctx);
            if (opening.encounteredError())
                return FieldStatus::propagateFailure(opening);
            if (opening.value() != *m_open)
                LO6RS_FAIL(ctx, CError("unexpected stream opening delimiter"));
        }
        std::size_t decoded = 0;
        for (;;) {
            const auto byte = detail::read_byte_impl(in, ctx);
            if (byte.encounteredError())
                return FieldStatus::propagateFailure(byte);
            char b = byte.value();
            if (b == m_end)
                return std::monostate{};
            if (m_escape && b == *m_escape) {
                const auto code = detail::read_byte_impl(in, ctx);
                if (code.encounteredError())
                    return FieldStatus::propagateFailure(code);
                const auto original = m_decode[byte_index(code.value())];
                if (!original)
                    LO6RS_FAIL(ctx, CError("invalid stream payload escape"));
                b = *original;
            }
            if (decoded >= c.limits().m_maxGraphBytes)
                LO6RS_FAIL(ctx, CError("stream payload byte limit exceeded"));
            ++decoded;
            consume(b);
        }
    }

public:
    static FrameResult createImpl(const CFieldDelimiterOptions& options, bool legacy,
                                  CCallStackDebugContext& ctx) {
        std::unique_ptr<CTerminatorField> frame_ptr(new CTerminatorField(options));
        auto& frame = *frame_ptr;
        if (frame.m_escape && *frame.m_escape == frame.m_end)
            LO6RS_FAIL(ctx, CError("stream escape equals terminator"));
        if (!frame.m_escape && !options.m_mappings.empty())
            LO6RS_FAIL(ctx, CError("stream escape mappings require an escape prefix"));
        if (!legacy && printable(frame.m_end) && (!frame.m_open || printable(*frame.m_open)) &&
            (!frame.m_escape || printable(*frame.m_escape)))
            frame.m_representation = StreamRepresentation::TEXT_COMPATIBLE;
        for (const auto& mapping : options.m_mappings) {
            const auto status = frame.add_mapping(mapping.m_decoded, mapping.m_code, ctx);
            if (status.encounteredError())
                return FrameResult::propagateFailure(status);
        }
        if (frame.m_escape) {
            for (char reserved : {frame.m_end, *frame.m_escape}) {
                if (!frame.m_encode[byte_index(reserved)]) {
                    const auto status = frame.add_mapping(reserved, reserved, ctx);
                    if (status.encounteredError())
                        return FrameResult::propagateFailure(status);
                }
            }
        }
        return std::shared_ptr<const CStreamFieldCodec>(std::move(frame_ptr));
    }
    StreamRepresentation representation() const noexcept override {
        return m_representation;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {m_open ? StreamBoundaryKind::ENCLOSURE : StreamBoundaryKind::TERMINATOR};
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::SUPPORTED;
    }
    FieldStatus writeImpl(std::ostream& out, const CContext& c, const FieldWriter& value,
                          CCallStackDebugContext& ctx) const override {
        const auto bytes = stage_payload_impl(c, value, ctx);
        if (bytes.encounteredError())
            return FieldStatus::propagateFailure(bytes);
        if (!m_escape && bytes.value().find(m_end) != std::string::npos)
            LO6RS_FAIL(ctx, CError("terminator occurs in unescaped stream payload"));
        if (m_open) {
            const auto status = detail::write_byte_impl(out, *m_open, ctx);
            if (status.encounteredError())
                return status;
        }
        for (char b : bytes.value()) {
            const auto code = m_encode[byte_index(b)];
            if (m_escape && code) {
                const auto status = detail::write_byte_impl(out, *m_escape, ctx);
                if (status.encounteredError())
                    return status;
                b = *code;
            }
            const auto status = detail::write_byte_impl(out, b, ctx);
            if (status.encounteredError())
                return status;
        }
        return detail::write_byte_impl(out, m_end, ctx);
    }
    FieldStatus readImpl(std::istream& in, const CContext& c, const FieldReader& value,
                         CCallStackDebugContext& ctx) const override {
        std::string bytes;
        const auto status = scan(in, c, [&](char b) { bytes.push_back(b); }, ctx);
        if (status.encounteredError())
            return status;
        std::istringstream field(std::move(bytes));
        const auto decoded = value(field);
        if (decoded.encounteredError())
            return decoded;
        if (!field || field.rdbuf()->sgetc() != EOF)
            LO6RS_FAIL(ctx, CError("unconsumed stream payload"));
        return std::monostate{};
    }
    FieldStatus skipImpl(std::istream& in, const CContext& c,
                         CCallStackDebugContext& ctx) const override {
        return scan(in, c, [](char) {}, ctx);
    }
};
class CQuotedField final : public CNativeFieldCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::TEXT_COMPATIBLE;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::ENCLOSURE};
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::SUPPORTED;
    }
    FieldStatus writeImpl(std::ostream& out, const CContext& c, const FieldWriter& value,
                          CCallStackDebugContext& ctx) const override {
        const auto bytes = stage_payload_impl(c, value, ctx);
        if (bytes.encounteredError())
            return FieldStatus::propagateFailure(bytes);
        return detail::write_quoted_string_impl(out, bytes.value(), ctx);
    }
    FieldStatus readImpl(std::istream& in, const CContext& c, const FieldReader& value,
                         CCallStackDebugContext& ctx) const override {
        auto bytes =
            detail::read_quoted_string_impl(in, c.limits().m_maxGraphBytes, std::string{}, ctx);
        if (bytes.encounteredError())
            return FieldStatus::propagateFailure(bytes);
        std::istringstream field(::lo6rs::detail::take_fresh_success(std::move(bytes)));
        const auto status = value(field);
        if (status.encounteredError())
            return status;
        if (!field || field.rdbuf()->sgetc() != EOF)
            LO6RS_FAIL(ctx, CError("unconsumed quoted payload"));
        return std::monostate{};
    }
    FieldStatus skipImpl(std::istream& in, const CContext& c,
                         CCallStackDebugContext& ctx) const override {
        const auto bytes =
            detail::read_quoted_string_impl(in, c.limits().m_maxGraphBytes, std::string{}, ctx);
        if (bytes.encounteredError())
            return FieldStatus::propagateFailure(bytes);
        return std::monostate{};
    }
};
inline FieldStatus require_payload_frame_impl(const std::shared_ptr<const CStreamFieldCodec>& frame,
                                              CCallStackDebugContext& ctx) {
    if (!frame)
        LO6RS_FAIL(ctx, CError("missing stream payload framing"));
    const auto valid = require_boundary_impl(frame->boundaryContract(),
                                             StreamBoundaryContext::CONSECUTIVE_VALUES, ctx);
    if (valid.encounteredError())
        return valid;
    if (frame->skipping() != StreamFieldSkipping::SUPPORTED)
        LO6RS_FAIL(ctx, CError("payload frame requires independent extent"));
    return std::monostate{};
}
inline FieldStatus write_framed_value_impl(const CStreamFieldCodec& frame, std::ostream& out,
                                           const CContext& c, const FieldWriter& write,
                                           CCallStackDebugContext& ctx) {
    CCallStackDebugContext::CFrame scope(ctx, {"write framed payload"});
    if (!out || !detail::output_configuration_supported(out))
        LO6RS_FAIL(ctx, detail::output_error(out));
    const auto status = detail::checked_continuation_impl<std::ostream&>(
        [&](const auto& next) { return frame.writeImpl(out, c, next, ctx); },
        [&](std::ostream& payload) -> FieldStatus {
            const auto next = write(payload);
            if (next.encounteredError())
                return next;
            if (!payload)
                LO6RS_FAIL(ctx, CError("stream payload write failed"));
            return std::monostate{};
        },
        ctx);
    if (status.encounteredError())
        return status;
    if (!out)
        LO6RS_FAIL(ctx, CError("stream frame failed to write value"));
    return std::monostate{};
}
inline FieldStatus read_framed_value_impl(const CStreamFieldCodec& frame, std::istream& in,
                                          const CContext& c, const FieldReader& read,
                                          CCallStackDebugContext& ctx) {
    CCallStackDebugContext::CFrame scope(ctx, {"read framed payload"});
    if (!in || !detail::input_configuration_supported(in))
        LO6RS_FAIL(ctx, detail::byte_read_error(in));
    const auto status = detail::checked_continuation_impl<std::istream&>(
        [&](const auto& next) { return frame.readImpl(in, c, next, ctx); },
        [&](std::istream& payload) -> FieldStatus {
            const auto next = read(payload);
            if (next.encounteredError())
                return next;
            if (!payload)
                LO6RS_FAIL(ctx, CError("stream payload read failed"));
            return std::monostate{};
        },
        ctx);
    if (status.encounteredError())
        return status;
    if (!in)
        LO6RS_FAIL(ctx, CError("stream frame failed to read value"));
    return std::monostate{};
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline void require_payload_frame(const std::shared_ptr<const CStreamFieldCodec>& frame) {
    CCallStackDebugContext ctx;
    (void)detail::legacy_result_value(require_payload_frame_impl(frame, ctx));
}
/// @exceptionsonly
inline void write_framed_value(const CStreamFieldCodec& frame, std::ostream& out, const CContext& c,
                               const std::function<void(std::ostream&)>& write) {
    detail::checked_continuation<std::ostream&>(
        [&](const auto& next) { frame.write(out, c, next); },
        [&](std::ostream& payload) {
            write(payload);
            if (!payload)
                throw CLegacyException("stream payload write failed");
        });
    if (!out)
        throw CLegacyException("stream frame failed to write value");
}
/// @exceptionsonly
inline void read_framed_value(const CStreamFieldCodec& frame, std::istream& in, const CContext& c,
                              const std::function<void(std::istream&)>& read) {
    detail::checked_continuation<std::istream&>([&](const auto& next) { frame.read(in, c, next); },
                                                [&](std::istream& payload) {
                                                    read(payload);
                                                    if (!payload)
                                                        throw CLegacyException(
                                                            "stream payload read failed");
                                                });
    if (!in)
        throw CLegacyException("stream frame failed to read value");
}
#endif
} // namespace stream_detail
/// Checked frame factories. Invalid configuration is a recoverable error.
inline auto tryLengthFramedField(std::shared_ptr<const CStreamIndexCodec> length_ptr,
                                 bool inclusive = false) {
    CCallStackDebugContext ctx;
    return stream_detail::CLengthField::createImpl(std::move(length_ptr), inclusive, ctx);
}
inline auto tryFixedByteField(std::size_t bytes) {
    CCallStackDebugContext ctx;
    return stream_detail::CFixedField::createImpl(bytes, ctx);
}
inline auto tryDelimitedField(const CFieldDelimiterOptions& options) {
    CCallStackDebugContext ctx;
    return stream_detail::CTerminatorField::createImpl(options, false, ctx);
}
inline auto tryTerminatorField(char end, std::optional<char> escape = std::nullopt) {
    CCallStackDebugContext ctx;
    return stream_detail::CTerminatorField::createImpl({std::nullopt, end, escape, {}}, true, ctx);
}
/// Frame exactly one callback, preserving its diagnostic and rejecting omitted or repeated calls.
inline FieldStatus tryWriteFramedValue(const CStreamFieldCodec& frame, std::ostream& out,
                                       const CContext& c, const FieldWriter& value) {
    CCallStackDebugContext ctx;
    return stream_detail::write_framed_value_impl(frame, out, c, value, ctx);
}
inline FieldStatus tryReadFramedValue(const CStreamFieldCodec& frame, std::istream& in,
                                      const CContext& c, const FieldReader& value) {
    CCallStackDebugContext ctx;
    return stream_detail::read_framed_value_impl(frame, in, c, value, ctx);
}
inline FieldStatus trySkipFramedValue(const CStreamFieldCodec& frame, std::istream& in,
                                      const CContext& c) {
    CCallStackDebugContext ctx;
    return frame.skipImpl(in, c, ctx);
}
inline std::shared_ptr<const CStreamFieldCodec> positional_field() {
    static const auto v_ptr = std::make_shared<stream_detail::CPositionalField>();
    return v_ptr;
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::shared_ptr<const CStreamFieldCodec>
length_framed_field(std::shared_ptr<const CStreamIndexCodec> length_ptr) {
    return detail::legacy_result_value(tryLengthFramedField(std::move(length_ptr)));
}
/// @exceptionsonly
inline std::shared_ptr<const CStreamFieldCodec>
inclusive_length_framed_field(std::shared_ptr<const CStreamIndexCodec> length_ptr) {
    return detail::legacy_result_value(tryLengthFramedField(std::move(length_ptr), true));
}
/// @exceptionsonly
inline std::shared_ptr<const CStreamFieldCodec> fixed_byte_field(std::size_t bytes) {
    return detail::legacy_result_value(tryFixedByteField(bytes));
}
/// @exceptionsonly
inline std::shared_ptr<const CStreamFieldCodec> terminator_field(char end) {
    return detail::legacy_result_value(tryTerminatorField(end));
}
/// @exceptionsonly
inline std::shared_ptr<const CStreamFieldCodec> escaped_terminator_field(char end, char escape) {
    return detail::legacy_result_value(tryTerminatorField(end, escape));
}
/** Configurable single-byte enclosure or terminator with prefix escaping.
 * The optional opening byte is matched exactly. The closing and escape bytes
 * must differ; absent explicit mappings, each is escaped as itself. All
 * configured mappings are copied and must be one-to-one. An absent escape
 * prefix rejects payloads containing the closing byte before publication.
 * Read and skip reject unknown escape codes and enforce the decoded byte limit.
 * Printable ASCII framing markers and escape codes are text-compatible, but
 * the frame does not transcode or validate the remaining payload bytes.
 * @exceptionsonly
 */
inline std::shared_ptr<const CStreamFieldCodec>
delimited_field(const CFieldDelimiterOptions& options) {
    return detail::legacy_result_value(tryDelimitedField(options));
}
#endif
inline std::shared_ptr<const CStreamFieldCodec> quoted_field() {
    static const auto v_ptr = std::make_shared<stream_detail::CQuotedField>();
    return v_ptr;
}
} // namespace lo6rs::serialization
