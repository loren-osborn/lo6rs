/** @file
 * @brief String representation codecs and dictionary-backed string bindings.
 */
#pragma once
#include <lo6rs/detail/bounded_stream.hpp>
#include <lo6rs/formats/byte_io.hpp>
#include <lo6rs/stream/indices.hpp>
#include <lo6rs/stream/sections.hpp>
#include <limits>
#include <sstream>

namespace lo6rs::serialization {
enum class StreamPoolRequirement { NONE, STRING_POOL };
/// Whether a length-delimited string payload may itself contain NUL bytes.
enum class EmbeddedNulPolicy { REJECT, ALLOW };
/// Paired semantic string encoding and decoding. Implementations declare their
/// external section dependencies and must honor the supplied Context limits.
class CStreamStringCodec {
public:
    virtual ~CStreamStringCodec() = default;
    virtual StreamRepresentation representation() const noexcept = 0;
    virtual CStreamBoundary boundaryContract() const noexcept {
        return {};
    }
    virtual StreamPoolRequirement poolRequirement() const noexcept {
        return StreamPoolRequirement::NONE;
    }
    // Custom sections consulted by this representation, independent of the
    // document's physical ordering. These become dependencies of the caller.
    virtual memory::Vector<std::string> sectionDependencies() const {
        return {};
    }
    virtual void write(std::ostream&, std::string_view, const CContext&,
                       const CStreamStringServices&) const = 0;
    virtual std::string read(std::istream&, const CContext&,
                             const CStreamStringServices&) const = 0;
};
namespace stream_detail {
class CQuotedString final : public CStreamStringCodec {
public:
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::ENCLOSURE};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::TEXT_COMPATIBLE;
    }
    void write(std::ostream& out, std::string_view value, const CContext&,
               const CStreamStringServices&) const override {
        detail::quoted_write(out, value);
    }
    std::string read(std::istream& in, const CContext& c,
                     const CStreamStringServices&) const override {
        return detail::quoted_read(in, c.limits().m_maxString);
    }
};
class CTerminatedString final : public CStreamStringCodec {
public:
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::TERMINATOR};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    void write(std::ostream& out, std::string_view value, const CContext&,
               const CStreamStringServices&) const override {
        if (value.find('\0') != std::string_view::npos)
            throw CLegacyException("embedded NUL in terminated string");
        detail::literal(out, value);
        detail::put(out, 0);
    }
    std::string read(std::istream& in, const CContext& c,
                     const CStreamStringServices&) const override {
        std::string result;
        for (;;) {
            auto ch = detail::get(in);
            if (!ch)
                return result;
            if (result.size() >= c.limits().m_maxString)
                throw CLegacyException("stream string limit exceeded");
            result.push_back(ch);
        }
    }
};
class CLengthString final : public CStreamStringCodec {
    std::shared_ptr<const CStreamIndexCodec> m_pLength;

public:
    explicit CLengthString(std::shared_ptr<const CStreamIndexCodec> length_ptr)
        : m_pLength(std::move(length_ptr)) {
        if (!m_pLength)
            throw CLegacyException("missing string length codec");
        require_stream_index_boundary(m_pLength->boundaryContract());
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::BYTE_LENGTH_PREFIX};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    void write(std::ostream& out, std::string_view value, const CContext&,
               const CStreamStringServices&) const override {
        m_pLength->write(out, value.size());
        detail::literal(out, value);
    }
    std::string read(std::istream& in, const CContext& c,
                     const CStreamStringServices&) const override {
        return detail::sized_string_read(in, m_pLength->read(in), c.limits().m_maxString,
                                         std::string{});
    }
};
class CLengthTerminatedString final : public CStreamStringCodec {
    std::shared_ptr<const CStreamIndexCodec> m_pLength;
    EmbeddedNulPolicy m_policy;

    void validatePayload(std::string_view value) const {
        if (m_policy == EmbeddedNulPolicy::REJECT && value.find('\0') != std::string_view::npos)
            throw CLegacyException("embedded NUL in length-prefixed terminated string");
    }
    static void validateExtent(std::size_t size, std::size_t remaining, const CContext& c) {
        // Subtraction-free check: one additional byte is mandatory, even for empty strings.
        if (size >= remaining || size > c.limits().m_maxString || size > std::string{}.max_size() ||
            size > static_cast<std::size_t>(std::numeric_limits<std::streamsize>::max()))
            throw CLegacyException("length-prefixed terminated string exceeds limit");
    }

public:
    CLengthTerminatedString(std::shared_ptr<const CStreamIndexCodec> length_ptr,
                            EmbeddedNulPolicy policy)
        : m_pLength(std::move(length_ptr)), m_policy(policy) {
        if (!m_pLength)
            throw CLegacyException("missing string length codec");
        require_stream_index_boundary(m_pLength->boundaryContract());
        if (policy != EmbeddedNulPolicy::REJECT && policy != EmbeddedNulPolicy::ALLOW)
            throw CLegacyException("invalid embedded NUL policy");
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::BYTE_LENGTH_PREFIX};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    void write(std::ostream& out, std::string_view value, const CContext& c,
               const CStreamStringServices&) const override {
        if (!out)
            throw CLegacyException("invalid string output stream");
        validatePayload(value);
        auto remaining = c.limits().m_maxGraphBytes;
        validateExtent(value.size(), remaining, c);
        detail::CLimitedOutput bound(out.rdbuf(), remaining);
        std::ostream bounded(&bound);
        m_pLength->write(bounded, value.size());
        if (!bounded)
            throw CLegacyException("string length write failed");
        validateExtent(value.size(), remaining, c);
        detail::literal(bounded, value);
        detail::put(bounded, 0);
    }
    std::string read(std::istream& in, const CContext& c,
                     const CStreamStringServices&) const override {
        if (!in)
            throw CLegacyException("invalid string input stream");
        detail::CLimitedInput bound(in.rdbuf(), c.limits().m_maxGraphBytes);
        std::istream bounded(&bound);
        const auto size = m_pLength->read(bounded);
        if (!bounded)
            throw CLegacyException("string length read failed");
        validateExtent(size, bound.remaining(), c);
        auto result =
            detail::sized_string_read(bounded, size, c.limits().m_maxString, std::string{});
        validatePayload(result);
        if (detail::get(bounded) != 0)
            throw CLegacyException("missing mandatory string NUL terminator");
        return result;
    }
};
class CPooledString final : public CStreamStringCodec {
public:
    // The selected index representation supplies the actual byte domain.
    // The current pool layout is binary-only, independently of index notation.
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    StreamPoolRequirement poolRequirement() const noexcept override {
        return StreamPoolRequirement::STRING_POOL;
    }
    void write(std::ostream& out, std::string_view value, const CContext& c,
               const CStreamStringServices& s) const override {
        if (!s.m_pPool || !s.m_pIndices)
            throw CLegacyException("missing stream string pool service");
        s.m_pIndices->write(out, s.m_pPool->internString(value, c));
    }
    std::string read(std::istream& in, const CContext&,
                     const CStreamStringServices& s) const override {
        if (!s.m_pPool || !s.m_pIndices)
            throw CLegacyException("missing stream string pool service");
        return std::string(s.m_pPool->lookupString(s.m_pIndices->read(in)));
    }
};
class CHexString final : public CStreamStringCodec {
    std::shared_ptr<const CStreamStringCodec> m_pInner;

public:
    explicit CHexString(std::shared_ptr<const CStreamStringCodec> inner_ptr)
        : m_pInner(std::move(inner_ptr)) {
        if (!m_pInner)
            throw CLegacyException("missing inner stream string codec");
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::ENCLOSURE};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::TEXT_COMPATIBLE;
    }
    StreamPoolRequirement poolRequirement() const noexcept override {
        return m_pInner->poolRequirement();
    }
    memory::Vector<std::string> sectionDependencies() const override {
        return m_pInner->sectionDependencies();
    }
    void write(std::ostream& out, std::string_view value, const CContext& c,
               const CStreamStringServices& s) const override {
        std::stringbuf buffer;
        auto remaining = c.limits().m_maxGraphBytes / 2;
        detail::CLimitedOutput bounded(&buffer, remaining);
        std::ostream raw(&bounded);
        m_pInner->write(raw, value, c, s);
        if (!raw)
            throw CLegacyException("hex adapter payload limit exceeded");
        detail::put(out, '"');
        constexpr char DIGITS[] = "0123456789abcdef";
        for (unsigned char b : buffer.view()) {
            detail::put(out, DIGITS[b >> 4]);
            detail::put(out, DIGITS[b & 15]);
        }
        detail::put(out, '"');
    }
    std::string read(std::istream& in, const CContext& c,
                     const CStreamStringServices& s) const override {
        auto hex = detail::quoted_read(in, c.limits().m_maxGraphBytes);
        if (hex.size() % 2)
            throw CLegacyException("odd hex adapter payload");
        auto digit = [](char b) -> unsigned {
            if (b >= '0' && b <= '9')
                return b - '0';
            if (b >= 'a' && b <= 'f')
                return b - 'a' + 10;
            if (b >= 'A' && b <= 'F')
                return b - 'A' + 10;
            throw CLegacyException("invalid hex adapter digit");
        };
        std::string bytes;
        bytes.reserve(hex.size() / 2);
        for (std::size_t i = 0; i < hex.size(); i += 2)
            bytes.push_back(static_cast<char>((digit(hex[i]) << 4) | digit(hex[i + 1])));
        std::istringstream raw(std::move(bytes));
        auto value = m_pInner->read(raw, c, s);
        if (raw.bad() || raw.fail() || raw.rdbuf()->sgetc() != EOF)
            throw CLegacyException("trailing or invalid hex adapter data");
        return value;
    }
};
} // namespace stream_detail
inline std::shared_ptr<const CStreamStringCodec> quoted_string() {
    static const auto v_ptr = std::make_shared<stream_detail::CQuotedString>();
    return v_ptr;
}
inline std::shared_ptr<const CStreamStringCodec> terminated_string() {
    static const auto v_ptr = std::make_shared<stream_detail::CTerminatedString>();
    return v_ptr;
}
inline std::shared_ptr<const CStreamStringCodec>
length_prefixed_string(std::shared_ptr<const CStreamIndexCodec> length_ptr) {
    return std::make_shared<stream_detail::CLengthString>(std::move(length_ptr));
}
/// Encode a byte count excluding a mandatory trailing NUL. The count codec is
/// independent; embedded NULs are rejected by default or explicitly allowed.
/// String and total byte budgets apply before allocating the payload on read.
inline std::shared_ptr<const CStreamStringCodec>
length_prefixed_terminated_string(std::shared_ptr<const CStreamIndexCodec> length_ptr,
                                  EmbeddedNulPolicy policy = EmbeddedNulPolicy::REJECT) {
    return std::make_shared<stream_detail::CLengthTerminatedString>(std::move(length_ptr), policy);
}
inline std::shared_ptr<const CStreamStringCodec> dictionary_string() {
    static const auto v_ptr = std::make_shared<stream_detail::CPooledString>();
    return v_ptr;
}
inline std::shared_ptr<const CStreamStringCodec>
hex_text_string(std::shared_ptr<const CStreamStringCodec> inner_ptr) {
    return std::make_shared<stream_detail::CHexString>(std::move(inner_ptr));
}
} // namespace lo6rs::serialization
