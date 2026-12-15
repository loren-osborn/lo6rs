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
class CIndentedField final : public CStreamFieldCodec {
    std::string m_indent;

    template <class Consume> void scan(std::istream& in, const CContext& c, Consume consume) const {
        if (detail::get(in) != '|' || detail::get(in) != '\n')
            throw CLegacyException("invalid indented field opening");
        std::size_t decoded = 0;
        const auto append = [&](char byte) {
            if (decoded >= c.limits().m_maxGraphBytes)
                throw CLegacyException("indented payload byte limit exceeded");
            ++decoded;
            consume(byte);
        };
        bool b_first = true;
        for (;;) {
            const char first = detail::get(in);
            if (first == '.') {
                if (b_first || detail::get(in) != '\n')
                    throw CLegacyException("invalid indented field closing");
                return;
            }
            if (first != m_indent.front())
                throw CLegacyException("missing field indentation");
            for (std::size_t i = 1; i < m_indent.size(); ++i)
                if (detail::get(in) != m_indent[i])
                    throw CLegacyException("missing field indentation");
            if (!b_first)
                append('\n');
            b_first = false;
            for (char byte = detail::get(in); byte != '\n'; byte = detail::get(in))
                append(byte);
        }
    }

public:
    explicit CIndentedField(std::string_view indent) : m_indent(indent) {
        if (indent.empty() || indent.size() > 16 ||
            indent.find_first_not_of(" \t") != std::string_view::npos)
            throw CLegacyException("invalid field indentation");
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
    void write(std::ostream& out, const CContext& c,
               const std::function<void(std::ostream&)>& value) const override {
        const auto bytes = stage_payload(c, value);
        std::string_view remaining(bytes);
        detail::literal(out, "|\n");
        for (;;) {
            const auto end = remaining.find('\n');
            detail::literal(out, m_indent);
            detail::literal(out, remaining.substr(0, end));
            detail::put(out, '\n');
            if (end == std::string_view::npos)
                break;
            remaining.remove_prefix(end + 1);
        }
        detail::literal(out, ".\n");
    }
    void read(std::istream& in, const CContext& c,
              const std::function<void(std::istream&)>& value) const override {
        std::string bytes;
        scan(in, c, [&](char byte) { bytes.push_back(byte); });
        std::istringstream field(std::move(bytes));
        value(field);
        if (!field || field.rdbuf()->sgetc() != EOF)
            throw CLegacyException("unconsumed indented payload");
    }
    void skip(std::istream& in, const CContext& c) const override {
        scan(in, c, [](char) {});
    }
};
} // namespace stream_detail

/** Frame textual lines with a configured 1–16 byte space/tab prefix and
 * explicit dedented end marker. Payload byte budgets count reconstructed
 * bytes, including LF separators, not framing overhead. The overhead is
 * bounded by the prefix width and the number of payload lines. No implicit
 * UTF validation; binary payloads remain binary-only unless transformed.
 */
inline std::shared_ptr<const CStreamFieldCodec> indented_field(std::string_view indent = "  ") {
    return std::make_shared<stream_detail::CIndentedField>(indent);
}
} // namespace lo6rs::serialization
