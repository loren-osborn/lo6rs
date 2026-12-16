/** @file
 * @brief Line-indented text payload framing without byte-length prefixes.
 */
#pragma once
#include <lo6rs/stream/fields.hpp>
#include <string>
#include <string_view>

namespace lo6rs::serialization {
namespace stream_detail {
/** One explicit indentation level relative to the enclosing frame.
 * Grammar: "|\n", one or more indented lines, then ".\n" at the enclosing
 * level. The decoder removes exactly the configured prefix and joins lines
 * using LF; even empty lines carry the prefix. The last empty line preserves
 * a trailing LF in the original payload. No whitespace or CR normalization.
 */
class CIndentedField final : public CNativeFieldCodec {
    std::string m_indent;

    template <class Consume>
    FieldStatus scan(std::istream& in, const CContext& c, Consume consume,
                     CCallStackDebugContext& ctx) const {
        auto expect = [&](char expected, const char* message) -> FieldStatus {
            const auto byte = detail::read_byte_impl(in, ctx);
            if (byte.encounteredError())
                return FieldStatus::propagateFailure(byte);
            if (byte.value() != expected)
                LO6RS_FAIL(ctx, CError(message));
            return std::monostate{};
        };
        const auto opening = expect('|', "invalid indented field opening");
        if (opening.encounteredError())
            return opening;
        const auto newline = expect('\n', "invalid indented field opening");
        if (newline.encounteredError())
            return newline;
        std::size_t decoded = 0;
        const auto append = [&](char byte) -> FieldStatus {
            if (decoded >= c.limits().m_maxGraphBytes)
                LO6RS_FAIL(ctx, CError("indented payload byte limit exceeded"));
            ++decoded;
            consume(byte);
            return std::monostate{};
        };
        bool b_first = true;
        for (;;) {
            const auto first = detail::read_byte_impl(in, ctx);
            if (first.encounteredError())
                return FieldStatus::propagateFailure(first);
            if (first.value() == '.') {
                if (b_first)
                    LO6RS_FAIL(ctx, CError("invalid indented field closing"));
                return expect('\n', "invalid indented field closing");
            }
            if (first.value() != m_indent.front())
                LO6RS_FAIL(ctx, CError("missing field indentation"));
            for (std::size_t i = 1; i < m_indent.size(); ++i) {
                const auto prefix = expect(m_indent[i], "missing field indentation");
                if (prefix.encounteredError())
                    return prefix;
            }
            if (!b_first) {
                const auto separated = append('\n');
                if (separated.encounteredError())
                    return separated;
            }
            b_first = false;
            for (;;) {
                const auto byte = detail::read_byte_impl(in, ctx);
                if (byte.encounteredError())
                    return FieldStatus::propagateFailure(byte);
                if (byte.value() == '\n')
                    break;
                const auto added = append(byte.value());
                if (added.encounteredError())
                    return added;
            }
        }
    }
    explicit CIndentedField(std::string_view indent) : m_indent(indent) {}

public:
    static FrameResult createImpl(std::string_view indent, CCallStackDebugContext& ctx) {
        if (indent.empty() || indent.size() > 16 ||
            indent.find_first_not_of(" \t") != std::string_view::npos)
            LO6RS_FAIL(ctx, CError("invalid field indentation"));
        return std::shared_ptr<const CStreamFieldCodec>(new CIndentedField(indent));
    }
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
        std::string_view remaining(bytes.value());
        const auto opening = detail::write_bytes_impl(out, "|\n", ctx);
        if (opening.encounteredError())
            return opening;
        for (;;) {
            const auto end = remaining.find('\n');
            const auto prefix = detail::write_bytes_impl(out, m_indent, ctx);
            if (prefix.encounteredError())
                return prefix;
            const auto line = detail::write_bytes_impl(out, remaining.substr(0, end), ctx);
            if (line.encounteredError())
                return line;
            const auto newline = detail::write_bytes_impl(out, "\n", ctx);
            if (newline.encounteredError())
                return newline;
            if (end == std::string_view::npos)
                break;
            remaining.remove_prefix(end + 1);
        }
        return detail::write_bytes_impl(out, ".\n", ctx);
    }
    FieldStatus readImpl(std::istream& in, const CContext& c, const FieldReader& value,
                         CCallStackDebugContext& ctx) const override {
        std::string bytes;
        const auto scanned = scan(in, c, [&](char byte) { bytes.push_back(byte); }, ctx);
        if (scanned.encounteredError())
            return scanned;
        std::istringstream field(std::move(bytes));
        const auto status = value(field);
        if (status.encounteredError())
            return status;
        if (!field || field.rdbuf()->sgetc() != EOF)
            LO6RS_FAIL(ctx, CError("unconsumed indented payload"));
        return std::monostate{};
    }
    FieldStatus skipImpl(std::istream& in, const CContext& c,
                         CCallStackDebugContext& ctx) const override {
        return scan(in, c, [](char) {}, ctx);
    }
};
} // namespace stream_detail

/** Frame textual lines with a configured 1–16 byte space/tab prefix and
 * explicit dedented end marker. Payload byte budgets count reconstructed
 * bytes, including LF separators, not framing overhead. The overhead is
 * bounded by the prefix width and the number of payload lines. No implicit
 * UTF validation; binary payloads remain binary-only unless transformed.
 */
inline auto tryIndentedField(std::string_view indent = "  ") {
    CCallStackDebugContext ctx;
    return stream_detail::CIndentedField::createImpl(indent, ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::shared_ptr<const CStreamFieldCodec> indented_field(std::string_view indent = "  ") {
    return detail::legacy_result_value(tryIndentedField(indent));
}
#endif
} // namespace lo6rs::serialization
