/** @file
 * @brief Payload framing, independent skipping and checked continuations.
 */
#pragma once
#include <lo6rs/detail/bounded_stream.hpp>
#include <lo6rs/detail/checked_continuation.hpp>
#include <lo6rs/formats/context.hpp>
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
    virtual void write(std::ostream&, const CContext&,
                       const std::function<void(std::ostream&)>&) const = 0;
    virtual void read(std::istream&, const CContext&,
                      const std::function<void(std::istream&)>&) const = 0;
    virtual void skip(std::istream&, const CContext&) const = 0;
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
class CPositionalField final : public CStreamFieldCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::TEXT_COMPATIBLE;
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::UNSUPPORTED;
    }
    void write(std::ostream& out, const CContext&,
               const std::function<void(std::ostream&)>& value) const override {
        value(out);
    }
    void read(std::istream& in, const CContext&,
              const std::function<void(std::istream&)>& value) const override {
        value(in);
    }
    void skip(std::istream&, const CContext&) const override {
        throw CLegacyException("cannot skip positional stream field");
    }
};
// Frame helpers are semantic-type agnostic. A bounded continuation is allowed
// to observe EOF, but must not fail or leave unused payload bytes.
inline std::string stage_payload(const CContext& c,
                                 const std::function<void(std::ostream&)>& value) {
    std::stringbuf buffer;
    auto remaining = c.limits().m_maxGraphBytes;
    detail::CLimitedOutput bounded(&buffer, remaining);
    std::ostream staged(&bounded);
    value(staged);
    if (!staged)
        throw CLegacyException("stream payload write budget exceeded");
    return std::move(buffer).str();
}
inline void read_payload(std::istream& in, std::size_t size,
                         const std::function<void(std::istream&)>& value) {
    detail::CLimitedInput bounded(in.rdbuf(), size);
    std::istream field(&bounded);
    value(field);
    if (!field || bounded.remaining())
        throw CLegacyException("stream payload extent mismatch");
}
inline void skip_payload(std::istream& in, std::size_t n) {
    std::array<char, 4096> scratch{};
    while (n) {
        auto chunk = std::min(n, scratch.size());
        if (!in.read(scratch.data(), static_cast<std::streamsize>(chunk)))
            throw CLegacyException("truncated stream payload");
        n -= chunk;
    }
}
class CLengthField final : public CStreamFieldCodec {
    std::shared_ptr<const CStreamIndexCodec> m_pLength;
    std::size_t m_prefixBytes = 0;
    std::size_t size(std::istream& in, const CContext& c) const {
        std::size_t n = 0;
        if (m_prefixBytes) {
            read_payload(in, m_prefixBytes,
                         [&](std::istream& prefix) { n = m_pLength->read(prefix); });
            if (n < m_prefixBytes)
                throw CLegacyException("inclusive stream length smaller than its prefix");
            n -= m_prefixBytes;
        } else {
            n = m_pLength->read(in);
        }
        if (n > c.limits().m_maxGraphBytes)
            throw CLegacyException("stream field byte limit exceeded");
        return n;
    }

public:
    explicit CLengthField(std::shared_ptr<const CStreamIndexCodec> length_ptr,
                          bool inclusive = false)
        : m_pLength(std::move(length_ptr)) {
        if (!m_pLength)
            throw CLegacyException("missing field length codec");
        const auto boundary = m_pLength->boundaryContract();
        require_stream_index_boundary(boundary);
        if (inclusive) {
            if (boundary.m_kind != StreamBoundaryKind::FIXED_BYTES)
                throw CLegacyException("inclusive stream length requires fixed-width prefix");
            m_prefixBytes = *boundary.m_fixedBytes;
        }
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
    void write(std::ostream& out, const CContext& c,
               const std::function<void(std::ostream&)>& value) const override {
        auto bytes = stage_payload(c, value);
        if (m_prefixBytes) {
            if (bytes.size() > std::numeric_limits<std::size_t>::max() - m_prefixBytes)
                throw CLegacyException("inclusive stream length overflow");
            auto limit = c;
            limit.limits().m_maxGraphBytes = m_prefixBytes;
            const auto prefix = stage_payload(limit, [&](std::ostream& encoded) {
                m_pLength->write(encoded, bytes.size() + m_prefixBytes);
            });
            if (prefix.size() != m_prefixBytes)
                throw CLegacyException("inclusive stream length prefix extent mismatch");
            detail::literal(out, prefix);
        } else {
            m_pLength->write(out, bytes.size());
        }
        detail::literal(out, bytes);
    }
    void read(std::istream& in, const CContext& c,
              const std::function<void(std::istream&)>& value) const override {
        read_payload(in, size(in, c), value);
    }
    void skip(std::istream& in, const CContext& c) const override {
        skip_payload(in, size(in, c));
    }
};
class CFixedField final : public CStreamFieldCodec {
    std::size_t m_bytes;
    void check(const CContext& c) const {
        if (m_bytes > c.limits().m_maxGraphBytes)
            throw CLegacyException("fixed stream payload exceeds byte limit");
    }

public:
    explicit CFixedField(std::size_t bytes) : m_bytes(bytes) {
        validate_stream_boundary(boundaryContract());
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
    void write(std::ostream& out, const CContext& c,
               const std::function<void(std::ostream&)>& value) const override {
        check(c);
        auto limit = c;
        limit.limits().m_maxGraphBytes = m_bytes;
        auto bytes = stage_payload(limit, value);
        if (bytes.size() != m_bytes)
            throw CLegacyException("fixed stream payload extent mismatch");
        detail::literal(out, bytes);
    }
    void read(std::istream& in, const CContext& c,
              const std::function<void(std::istream&)>& value) const override {
        check(c);
        read_payload(in, m_bytes, value);
    }
    void skip(std::istream& in, const CContext& c) const override {
        check(c);
        skip_payload(in, m_bytes);
    }
};
class CTerminatorField final : public CStreamFieldCodec {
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
    void add_mapping(char decoded, char code) {
        auto& encoded = m_encode[byte_index(decoded)];
        auto& original = m_decode[byte_index(code)];
        if (encoded || original)
            throw CLegacyException("duplicate stream escape mapping");
        encoded = code;
        original = decoded;
        if (!printable(code))
            m_representation = StreamRepresentation::BINARY_ONLY;
    }
    template <class Consume> void scan(std::istream& in, const CContext& c, Consume consume) const {
        if (m_open && detail::get(in) != *m_open)
            throw CLegacyException("unexpected stream opening delimiter");
        std::size_t decoded = 0;
        for (;;) {
            char b = detail::get(in);
            if (b == m_end)
                return;
            if (m_escape && b == *m_escape) {
                const auto original = m_decode[byte_index(detail::get(in))];
                if (!original)
                    throw CLegacyException("invalid stream payload escape");
                b = *original;
            }
            if (decoded >= c.limits().m_maxGraphBytes)
                throw CLegacyException("stream payload byte limit exceeded");
            ++decoded;
            consume(b);
        }
    }

public:
    explicit CTerminatorField(const CFieldDelimiterOptions& options, bool legacy = false)
        : m_open(options.m_open), m_end(options.m_close), m_escape(options.m_escape) {
        if (m_escape && *m_escape == m_end)
            throw CLegacyException("stream escape equals terminator");
        if (!m_escape && !options.m_mappings.empty())
            throw CLegacyException("stream escape mappings require an escape prefix");
        if (!legacy && printable(m_end) && (!m_open || printable(*m_open)) &&
            (!m_escape || printable(*m_escape)))
            m_representation = StreamRepresentation::TEXT_COMPATIBLE;
        for (const auto& mapping : options.m_mappings)
            add_mapping(mapping.m_decoded, mapping.m_code);
        if (m_escape) {
            // Both reserved bytes must have an encoding. Explicit replacements
            // take precedence, including when they swap the default codes.
            if (!m_encode[byte_index(m_end)])
                add_mapping(m_end, m_end);
            if (!m_encode[byte_index(*m_escape)])
                add_mapping(*m_escape, *m_escape);
        }
    }
    CTerminatorField(char end, std::optional<char> escape)
        : CTerminatorField({std::nullopt, end, escape, {}}, true) {}
    StreamRepresentation representation() const noexcept override {
        return m_representation;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {m_open ? StreamBoundaryKind::ENCLOSURE : StreamBoundaryKind::TERMINATOR};
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::SUPPORTED;
    }
    void write(std::ostream& out, const CContext& c,
               const std::function<void(std::ostream&)>& value) const override {
        auto bytes = stage_payload(c, value);
        if (!m_escape && bytes.find(m_end) != std::string::npos)
            throw CLegacyException("terminator occurs in unescaped stream payload");
        if (m_open)
            detail::put(out, *m_open);
        for (char b : bytes) {
            const auto code = m_encode[byte_index(b)];
            if (m_escape && code) {
                detail::put(out, *m_escape);
                detail::put(out, *code);
            } else
                detail::put(out, b);
        }
        detail::put(out, m_end);
    }
    void read(std::istream& in, const CContext& c,
              const std::function<void(std::istream&)>& value) const override {
        std::string bytes;
        scan(in, c, [&](char b) { bytes.push_back(b); });
        std::istringstream field(std::move(bytes));
        value(field);
        if (!field || field.rdbuf()->sgetc() != EOF)
            throw CLegacyException("unconsumed stream payload");
    }
    void skip(std::istream& in, const CContext& c) const override {
        scan(in, c, [](char) {});
    }
};
class CQuotedField final : public CStreamFieldCodec {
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
    void write(std::ostream& out, const CContext& c,
               const std::function<void(std::ostream&)>& value) const override {
        detail::quoted_write(out, stage_payload(c, value));
    }
    void read(std::istream& in, const CContext& c,
              const std::function<void(std::istream&)>& value) const override {
        std::istringstream field(detail::quoted_read(in, c.limits().m_maxGraphBytes));
        value(field);
        if (!field || field.rdbuf()->sgetc() != EOF)
            throw CLegacyException("unconsumed quoted payload");
    }
    void skip(std::istream& in, const CContext& c) const override {
        (void)detail::quoted_read(in, c.limits().m_maxGraphBytes);
    }
};
inline void require_payload_frame(const std::shared_ptr<const CStreamFieldCodec>& frame) {
    if (!frame)
        throw CLegacyException("missing stream payload framing");
    require_stream_boundary(frame->boundaryContract(), StreamBoundaryContext::CONSECUTIVE_VALUES);
    if (frame->skipping() != StreamFieldSkipping::SUPPORTED)
        throw CLegacyException("payload frame requires independent extent");
}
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
inline void read_framed_value(const CStreamFieldCodec& frame, std::istream& in, const CContext& c,
                              const std::function<void(std::istream&)>& read) {
    detail::checked_continuation<std::istream&>([&](const auto& next) { frame.read(in, c, next); },
                                                [&](std::istream& payload) {
                                                    read(payload);
                                                    if (!payload)
                                                        throw CLegacyException("stream payload read failed");
                                                });
    if (!in)
        throw CLegacyException("stream frame failed to read value");
}
} // namespace stream_detail
inline std::shared_ptr<const CStreamFieldCodec> positional_field() {
    static const auto v_ptr = std::make_shared<stream_detail::CPositionalField>();
    return v_ptr;
}
inline std::shared_ptr<const CStreamFieldCodec>
length_framed_field(std::shared_ptr<const CStreamIndexCodec> length_ptr) {
    return std::make_shared<stream_detail::CLengthField>(std::move(length_ptr));
}
/// A length prefix counts both its own fixed encoded width and payload bytes.
/// Variable-width self-inclusive prefixes are deliberately unsupported.
inline std::shared_ptr<const CStreamFieldCodec>
inclusive_length_framed_field(std::shared_ptr<const CStreamIndexCodec> length_ptr) {
    return std::make_shared<stream_detail::CLengthField>(std::move(length_ptr), true);
}
inline std::shared_ptr<const CStreamFieldCodec> fixed_byte_field(std::size_t bytes) {
    return std::make_shared<stream_detail::CFixedField>(bytes);
}
inline std::shared_ptr<const CStreamFieldCodec> terminator_field(char end) {
    return std::make_shared<stream_detail::CTerminatorField>(end, std::nullopt);
}
inline std::shared_ptr<const CStreamFieldCodec> escaped_terminator_field(char end, char escape) {
    return std::make_shared<stream_detail::CTerminatorField>(end, escape);
}
/** Configurable single-byte enclosure or terminator with prefix escaping.
 * The optional opening byte is matched exactly. The closing and escape bytes
 * must differ; absent explicit mappings, each is escaped as itself. All
 * configured mappings are copied and must be one-to-one. An absent escape
 * prefix rejects payloads containing the closing byte before publication.
 * Read and skip reject unknown escape codes and enforce the decoded byte limit.
 * Printable ASCII framing markers and escape codes are text-compatible, but
 * the frame does not transcode or validate the remaining payload bytes.
 */
inline std::shared_ptr<const CStreamFieldCodec>
delimited_field(const CFieldDelimiterOptions& options) {
    return std::make_shared<stream_detail::CTerminatorField>(options);
}
inline std::shared_ptr<const CStreamFieldCodec> quoted_field() {
    static const auto v_ptr = std::make_shared<stream_detail::CQuotedField>();
    return v_ptr;
}
} // namespace lo6rs::serialization
