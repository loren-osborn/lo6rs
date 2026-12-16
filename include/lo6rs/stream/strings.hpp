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
    virtual CResult<std::monostate> writeImpl(std::ostream&, std::string_view, const CContext&,
                                              const CStreamStringServices&,
                                              CCallStackDebugContext&) const = 0;
    virtual CResult<std::string> readImpl(std::istream&, const CContext&,
                                          const CStreamStringServices&,
                                          CCallStackDebugContext&) const = 0;
    [[nodiscard]] CResult<std::monostate>
    tryWrite(std::ostream& out, std::string_view value, const CContext& c,
             const CStreamStringServices& services = {}) const {
        CCallStackDebugContext context;
        return writeImpl(out, value, c, services, context);
    }
    [[nodiscard]] CResult<std::string> tryRead(std::istream& in, const CContext& c,
                                               const CStreamStringServices& services = {}) const {
        CCallStackDebugContext context;
        return readImpl(in, c, services, context);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    virtual void write(std::ostream& out, std::string_view value, const CContext& c,
                       const CStreamStringServices& services) const {
        (void)detail::legacy_result_value(tryWrite(out, value, c, services));
    }
    /// @exceptionsonly
    virtual std::string read(std::istream& in, const CContext& c,
                             const CStreamStringServices& services) const {
        return detail::legacy_result_value(tryRead(in, c, services));
    }
#endif
};
namespace stream_detail {
#if LO6RS_HAS_EXCEPTIONS
// Temporary boundary for legacy field-framing and consumer codecs.
/// @exceptionsonly
class CLegacyStringCodec : public CStreamStringCodec {
public:
    /// @exceptionsonly
    void write(std::ostream&, std::string_view, const CContext&,
               const CStreamStringServices&) const override = 0;
    /// @exceptionsonly
    std::string read(std::istream&, const CContext&,
                     const CStreamStringServices&) const override = 0;
    /// @exceptionsonly
    CResult<std::monostate> writeImpl(std::ostream& out, std::string_view value, const CContext& c,
                                      const CStreamStringServices& services,
                                      CCallStackDebugContext& context) const final {
        try {
            write(out, value, c, services);
            return std::monostate{};
        } catch (const CLegacyException& error) {
            LO6RS_FAIL(context, error.diagnostic());
        }
    }
    /// @exceptionsonly
    CResult<std::string> readImpl(std::istream& in, const CContext& c,
                                  const CStreamStringServices& services,
                                  CCallStackDebugContext& context) const final {
        try {
            return read(in, c, services);
        } catch (const CLegacyException& error) {
            LO6RS_FAIL(context, error.diagnostic());
        }
    }
};
#endif
class CQuotedString final : public CStreamStringCodec {
public:
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::ENCLOSURE};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::TEXT_COMPATIBLE;
    }
    CResult<std::monostate> writeImpl(std::ostream& out, std::string_view value, const CContext& c,
                                      const CStreamStringServices&,
                                      CCallStackDebugContext& context) const override {
        if (value.size() > c.limits().m_maxString)
            LO6RS_FAIL(context,
                       CError(ErrorCode::STRING_LIMIT_EXCEEDED, "stream string limit exceeded"));
        return detail::write_quoted_string_impl(out, value, context);
    }
    CResult<std::string> readImpl(std::istream& in, const CContext& c, const CStreamStringServices&,
                                  CCallStackDebugContext& context) const override {
        return detail::read_quoted_string_impl(in, c.limits().m_maxString, std::string{}, context);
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
    CResult<std::monostate> writeImpl(std::ostream& out, std::string_view value, const CContext& c,
                                      const CStreamStringServices&,
                                      CCallStackDebugContext& context) const override {
        if (value.size() > c.limits().m_maxString)
            LO6RS_FAIL(context,
                       CError(ErrorCode::STRING_LIMIT_EXCEEDED, "stream string limit exceeded"));
        if (value.find('\0') != std::string_view::npos)
            LO6RS_FAIL(context, CError("embedded NUL in terminated string"));
        auto status = detail::write_bytes_impl(out, value, context);
        if (status.encounteredError())
            return status;
        return detail::write_byte_impl(out, 0, context);
    }
    CResult<std::string> readImpl(std::istream& in, const CContext& c, const CStreamStringServices&,
                                  CCallStackDebugContext& context) const override {
        std::string result;
        for (;;) {
            auto ch = detail::read_byte_impl(in, context);
            if (ch.encounteredError())
                return CResult<std::string>::propagateFailure(ch);
            if (!ch.value())
                return result;
            if (result.size() >= c.limits().m_maxString)
                LO6RS_FAIL(context, CError(ErrorCode::STRING_LIMIT_EXCEEDED,
                                           "stream string limit exceeded"));
            result.push_back(ch.value());
        }
    }
};
class CLengthString final : public CStreamStringCodec {
    std::shared_ptr<const CStreamIndexCodec> m_pLength;

    explicit CLengthString(std::shared_ptr<const CStreamIndexCodec> length_ptr)
        : m_pLength(std::move(length_ptr)) {}

public:
    static CResult<std::shared_ptr<const CStreamStringCodec>>
    createImpl(std::shared_ptr<const CStreamIndexCodec> length_ptr, CCallStackDebugContext& ctx) {
        using Result = CResult<std::shared_ptr<const CStreamStringCodec>>;
        if (!length_ptr)
            LO6RS_FAIL(ctx, CError("missing string length codec"));
        const auto valid = require_index_boundary_impl(length_ptr->boundaryContract(), ctx);
        if (valid.encounteredError())
            return Result::propagateFailure(valid);
        return std::shared_ptr<const CStreamStringCodec>(new CLengthString(std::move(length_ptr)));
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::BYTE_LENGTH_PREFIX};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    CResult<std::monostate> writeImpl(std::ostream& out, std::string_view value, const CContext& c,
                                      const CStreamStringServices&,
                                      CCallStackDebugContext& context) const override {
        if (value.size() > c.limits().m_maxString)
            LO6RS_FAIL(context,
                       CError(ErrorCode::STRING_LIMIT_EXCEEDED, "stream string limit exceeded"));
        auto status = m_pLength->writeImpl(out, value.size(), context);
        if (status.encounteredError())
            return status;
        return detail::write_bytes_impl(out, value, context);
    }
    CResult<std::string> readImpl(std::istream& in, const CContext& c, const CStreamStringServices&,
                                  CCallStackDebugContext& context) const override {
        auto size = m_pLength->readImpl(in, context);
        if (size.encounteredError())
            return CResult<std::string>::propagateFailure(size);
        return detail::read_sized_string_impl(in, size.value(), c.limits().m_maxString,
                                              std::string{}, context);
    }
};
class CLengthTerminatedString final : public CStreamStringCodec {
    std::shared_ptr<const CStreamIndexCodec> m_pLength;
    EmbeddedNulPolicy m_policy;

    CResult<std::monostate> validatePayload(std::string_view value,
                                            CCallStackDebugContext& context) const {
        if (m_policy == EmbeddedNulPolicy::REJECT && value.find('\0') != std::string_view::npos)
            LO6RS_FAIL(context, CError("embedded NUL in length-prefixed terminated string"));
        return std::monostate{};
    }
    static CResult<std::monostate> validateExtent(std::size_t size, std::size_t remaining,
                                                  const CContext& c,
                                                  CCallStackDebugContext& context) {
        // Subtraction-free check: one additional byte is mandatory, even for empty strings.
        if (size >= remaining || size > c.limits().m_maxString || size > std::string{}.max_size() ||
            size > static_cast<std::size_t>(std::numeric_limits<std::streamsize>::max()))
            LO6RS_FAIL(context, CError(ErrorCode::STRING_LIMIT_EXCEEDED,
                                       "length-prefixed terminated string exceeds limit"));
        return std::monostate{};
    }

    CLengthTerminatedString(std::shared_ptr<const CStreamIndexCodec> length_ptr,
                            EmbeddedNulPolicy policy)
        : m_pLength(std::move(length_ptr)), m_policy(policy) {}

public:
    static CResult<std::shared_ptr<const CStreamStringCodec>>
    createImpl(std::shared_ptr<const CStreamIndexCodec> length_ptr, EmbeddedNulPolicy policy,
               CCallStackDebugContext& ctx) {
        using Result = CResult<std::shared_ptr<const CStreamStringCodec>>;
        if (!length_ptr)
            LO6RS_FAIL(ctx, CError("missing string length codec"));
        const auto valid = require_index_boundary_impl(length_ptr->boundaryContract(), ctx);
        if (valid.encounteredError())
            return Result::propagateFailure(valid);
        if (policy != EmbeddedNulPolicy::REJECT && policy != EmbeddedNulPolicy::ALLOW)
            LO6RS_FAIL(ctx, CError("invalid embedded NUL policy"));
        return std::shared_ptr<const CStreamStringCodec>(
            new CLengthTerminatedString(std::move(length_ptr), policy));
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::BYTE_LENGTH_PREFIX};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    CResult<std::monostate> writeImpl(std::ostream& out, std::string_view value, const CContext& c,
                                      const CStreamStringServices&,
                                      CCallStackDebugContext& context) const override {
        if (!out)
            LO6RS_FAIL(context, CError(ErrorCode::OUTPUT_FAILURE, "invalid string output stream"));
        auto status = validatePayload(value, context);
        if (status.encounteredError())
            return status;
        auto remaining = c.limits().m_maxGraphBytes;
        if (const auto status = validateExtent(value.size(), remaining, c, context);
            status.encounteredError())
            return status;
        detail::CLimitedOutput bound(out.rdbuf(), remaining);
        std::ostream bounded(&bound);
        if (const auto status = m_pLength->writeImpl(bounded, value.size(), context);
            status.encounteredError())
            return status;
        if (!bounded)
            LO6RS_FAIL(context, CError(ErrorCode::OUTPUT_FAILURE, "string length write failed"));
        if (const auto status = validateExtent(value.size(), remaining, c, context);
            status.encounteredError())
            return status;
        if (const auto status = detail::write_bytes_impl(bounded, value, context);
            status.encounteredError())
            return status;
        return detail::write_byte_impl(bounded, 0, context);
    }
    CResult<std::string> readImpl(std::istream& in, const CContext& c, const CStreamStringServices&,
                                  CCallStackDebugContext& context) const override {
        if (!in)
            LO6RS_FAIL(context, CError(ErrorCode::INPUT_FAILURE, "invalid string input stream"));
        detail::CLimitedInput bound(in.rdbuf(), c.limits().m_maxGraphBytes);
        std::istream bounded(&bound);
        const auto size = m_pLength->readImpl(bounded, context);
        if (size.encounteredError())
            return CResult<std::string>::propagateFailure(size);
        if (!bounded)
            LO6RS_FAIL(context, CError(ErrorCode::INPUT_FAILURE, "string length read failed"));
        auto status = validateExtent(size.value(), bound.remaining(), c, context);
        if (status.encounteredError())
            return CResult<std::string>::propagateFailure(status);
        auto result = detail::read_sized_string_impl(bounded, size.value(), c.limits().m_maxString,
                                                     std::string{}, context);
        if (result.encounteredError())
            return result;
        if (const auto status = validatePayload(result.value(), context); status.encounteredError())
            return CResult<std::string>::propagateFailure(status);
        auto terminal = detail::read_byte_impl(bounded, context);
        if (terminal.encounteredError())
            return CResult<std::string>::propagateFailure(terminal);
        if (terminal.value() != 0)
            LO6RS_FAIL(context, CError("missing mandatory string NUL terminator"));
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
    CResult<std::monostate> writeImpl(std::ostream& out, std::string_view value, const CContext& c,
                                      const CStreamStringServices& s,
                                      CCallStackDebugContext& context) const override {
        if (!s.m_pPool || !s.m_pIndices)
            LO6RS_FAIL(context, CError("missing stream string pool service"));
        if (value.size() > c.limits().m_maxString)
            LO6RS_FAIL(context,
                       CError(ErrorCode::STRING_LIMIT_EXCEEDED, "stream string limit exceeded"));
        auto id = s.m_pPool->internStringImpl(value, c, context);
        if (id.encounteredError())
            return CResult<std::monostate>::propagateFailure(id);
        return s.m_pIndices->writeImpl(out, id.value(), context);
    }
    CResult<std::string> readImpl(std::istream& in, const CContext& c,
                                  const CStreamStringServices& s,
                                  CCallStackDebugContext& context) const override {
        if (!s.m_pPool || !s.m_pIndices)
            LO6RS_FAIL(context, CError("missing stream string pool service"));
        auto id = s.m_pIndices->readImpl(in, context);
        if (id.encounteredError())
            return CResult<std::string>::propagateFailure(id);
        auto value = s.m_pPool->lookupStringImpl(id.value(), context);
        if (value.encounteredError())
            return CResult<std::string>::propagateFailure(value);
        if (value.value().size() > c.limits().m_maxString)
            LO6RS_FAIL(context,
                       CError(ErrorCode::STRING_LIMIT_EXCEEDED, "stream string limit exceeded"));
        return std::string(value.value());
    }
};
class CHexString final : public CStreamStringCodec {
    std::shared_ptr<const CStreamStringCodec> m_pInner;

    explicit CHexString(std::shared_ptr<const CStreamStringCodec> inner_ptr)
        : m_pInner(std::move(inner_ptr)) {}

public:
    static CResult<std::shared_ptr<const CStreamStringCodec>>
    createImpl(std::shared_ptr<const CStreamStringCodec> inner_ptr, CCallStackDebugContext& ctx) {
        if (!inner_ptr)
            LO6RS_FAIL(ctx, CError("missing inner stream string codec"));
        return std::shared_ptr<const CStreamStringCodec>(new CHexString(std::move(inner_ptr)));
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
    CResult<std::monostate> writeImpl(std::ostream& out, std::string_view value, const CContext& c,
                                      const CStreamStringServices& s,
                                      CCallStackDebugContext& context) const override {
        if (value.size() > c.limits().m_maxString)
            LO6RS_FAIL(context,
                       CError(ErrorCode::STRING_LIMIT_EXCEEDED, "stream string limit exceeded"));
        std::stringbuf buffer;
        auto remaining = c.limits().m_maxGraphBytes / 2;
        detail::CLimitedOutput bounded(&buffer, remaining);
        std::ostream raw(&bounded);
        auto status = m_pInner->writeImpl(raw, value, c, s, context);
        if (status.encounteredError())
            return status;
        if (!raw)
            LO6RS_FAIL(context, CError("hex adapter payload limit exceeded"));
        if (const auto status = detail::write_byte_impl(out, '"', context);
            status.encounteredError())
            return status;
        constexpr char DIGITS[] = "0123456789abcdef";
        for (unsigned char b : buffer.view()) {
            const char digits[] = {DIGITS[b >> 4], DIGITS[b & 15]};
            if (const auto status =
                    detail::write_bytes_impl(out, std::string_view(digits, 2), context);
                status.encounteredError())
                return status;
        }
        return detail::write_byte_impl(out, '"', context);
    }
    CResult<std::string> readImpl(std::istream& in, const CContext& c,
                                  const CStreamStringServices& s,
                                  CCallStackDebugContext& context) const override {
        auto parsed =
            detail::read_quoted_string_impl(in, c.limits().m_maxGraphBytes, std::string{}, context);
        if (parsed.encounteredError())
            return parsed;
        const auto& hex = parsed.value();
        if (hex.size() % 2)
            LO6RS_FAIL(context, CError("odd hex adapter payload"));
        auto digit = [](char b) -> int {
            if (b >= '0' && b <= '9')
                return b - '0';
            if (b >= 'a' && b <= 'f')
                return b - 'a' + 10;
            if (b >= 'A' && b <= 'F')
                return b - 'A' + 10;
            return -1;
        };
        std::string bytes;
        bytes.reserve(hex.size() / 2);
        for (std::size_t i = 0; i < hex.size(); i += 2) {
            const auto high = digit(hex[i]), low = digit(hex[i + 1]);
            if (high < 0 || low < 0)
                LO6RS_FAIL(context, CError("invalid hex adapter digit"));
            bytes.push_back(static_cast<char>((high << 4) | low));
        }
        std::istringstream raw(std::move(bytes));
        auto value = m_pInner->readImpl(raw, c, s, context);
        if (value.encounteredError())
            return value;
        if (raw.bad() || raw.fail() || raw.rdbuf()->sgetc() != EOF)
            LO6RS_FAIL(context, CError("trailing or invalid hex adapter data"));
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
/// Checked factories for configurable string encodings.
inline auto tryLengthPrefixedString(std::shared_ptr<const CStreamIndexCodec> length_ptr) {
    CCallStackDebugContext ctx;
    return stream_detail::CLengthString::createImpl(std::move(length_ptr), ctx);
}
/// Byte count excludes the mandatory trailing NUL. Embedded NULs require opt-in.
inline auto
tryLengthPrefixedTerminatedString(std::shared_ptr<const CStreamIndexCodec> length_ptr,
                                  EmbeddedNulPolicy policy = EmbeddedNulPolicy::REJECT) {
    CCallStackDebugContext ctx;
    return stream_detail::CLengthTerminatedString::createImpl(std::move(length_ptr), policy, ctx);
}
inline auto tryHexTextString(std::shared_ptr<const CStreamStringCodec> inner_ptr) {
    CCallStackDebugContext ctx;
    return stream_detail::CHexString::createImpl(std::move(inner_ptr), ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::shared_ptr<const CStreamStringCodec>
length_prefixed_string(std::shared_ptr<const CStreamIndexCodec> length_ptr) {
    return detail::legacy_result_value(tryLengthPrefixedString(std::move(length_ptr)));
}
/// @exceptionsonly
inline std::shared_ptr<const CStreamStringCodec>
length_prefixed_terminated_string(std::shared_ptr<const CStreamIndexCodec> length_ptr,
                                  EmbeddedNulPolicy policy = EmbeddedNulPolicy::REJECT) {
    return detail::legacy_result_value(
        tryLengthPrefixedTerminatedString(std::move(length_ptr), policy));
}
#endif
inline std::shared_ptr<const CStreamStringCodec> dictionary_string() {
    static const auto v_ptr = std::make_shared<stream_detail::CPooledString>();
    return v_ptr;
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::shared_ptr<const CStreamStringCodec>
hex_text_string(std::shared_ptr<const CStreamStringCodec> inner_ptr) {
    return detail::legacy_result_value(tryHexTextString(std::move(inner_ptr)));
}
#endif
} // namespace lo6rs::serialization
