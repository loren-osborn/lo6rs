/** @file
 * @brief Bounded, lossless lexical records for ordered line-oriented grammars.
 */
#pragma once
#include <lo6rs/formats/context.hpp>
#include <lo6rs/formats/byte_io.hpp>
#include <algorithm>
#include <istream>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace lo6rs::serialization {
/// Lexical policy only. Field applicability and class selection belong to the
/// consuming effective class description, not this grammar.
struct COrderedLineOptions {
    std::string m_lineEnding = "\n";
    std::string m_separator = "=";
    std::string m_open = "{";
    std::string m_close = "}";
    std::optional<std::string> m_nullToken;
    // Empty: preserve indentation without interpreting it. Otherwise exactly
    // one unit per enclosing block is required on nonblank lines.
    std::string m_indentUnit;
    bool m_bAllowOpaque = false;
    bool operator==(const COrderedLineOptions&) const = default;
};
enum class OrderedLineKind { FIELD, NULL_FIELD, OPEN, CLOSE, BLANK, OPAQUE };
class COrderedLineGrammar;
/// A physical occurrence. Offsets and parent indices refer to the document's
/// original line order, not a native object identity or a field-name map.
class COrderedLineRecord {
    friend class COrderedLineGrammar;
    std::string m_bytes;
    OrderedLineKind m_kind = OrderedLineKind::BLANK;
    std::size_t m_indent = 0;
    std::size_t m_separator = 0;
    std::size_t m_value = 0;
    std::size_t m_depth = 0;
    std::optional<std::size_t> m_parent;

public:
    std::string_view bytes() const noexcept {
        return m_bytes;
    }
    OrderedLineKind kind() const noexcept {
        return m_kind;
    }
    std::size_t depth() const noexcept {
        return m_depth;
    }
    std::optional<std::size_t> parent() const noexcept {
        return m_parent;
    }
    bool isField() const noexcept {
        return m_kind == OrderedLineKind::FIELD || m_kind == OrderedLineKind::NULL_FIELD;
    }
    std::string_view name() const {
        if (!isField())
            throw CLegacyException("ordered line is not a field");
        return std::string_view(m_bytes).substr(m_indent, m_separator - m_indent);
    }
    std::string_view value() const {
        if (!isField())
            throw CLegacyException("ordered line is not a field");
        return std::string_view(m_bytes).substr(m_value);
    }
};
/// A validated lexical document. Unknown opaque lines are preserved only when
/// explicitly enabled; no semantic interpretation or unknown class recovery
/// is implied. All lines have the selected terminator.
class COrderedLineDocument {
    friend class COrderedLineGrammar;
    COrderedLineOptions m_options;
    std::vector<COrderedLineRecord> m_records;

public:
    const std::vector<COrderedLineRecord>& records() const noexcept {
        return m_records;
    }
};
/// Read and write exact bounded byte extents, independent of stream seekability.
/// An opening marker on its own line belongs to the immediately preceding
/// non-null field. Duplicate labels remain separate ordered occurrences.
class COrderedLineGrammar {
    COrderedLineOptions m_options;
    static bool clean(std::string_view value) noexcept {
        return value.find_first_of("\r\n") == std::string_view::npos &&
               value.find('\0') == std::string_view::npos;
    }
    static bool validToken(std::string_view value) noexcept {
        return !value.empty() && clean(value) && value.front() != ' ' && value.front() != '\t';
    }
    void validateOptions() const {
        if ((m_options.m_lineEnding != "\n" && m_options.m_lineEnding != "\r\n") ||
            !validToken(m_options.m_separator) || !validToken(m_options.m_open) ||
            !validToken(m_options.m_close) || m_options.m_open == m_options.m_close ||
            m_options.m_open.find(m_options.m_separator) != std::string::npos ||
            m_options.m_close.find(m_options.m_separator) != std::string::npos ||
            m_options.m_indentUnit.find_first_not_of(" \t") != std::string::npos ||
            (m_options.m_nullToken &&
             (m_options.m_nullToken->empty() || !clean(*m_options.m_nullToken))))
            throw CLegacyException("invalid ordered line grammar");
    }
    void checkIndent(const COrderedLineRecord& record) const {
        const auto& unit = m_options.m_indentUnit;
        if (unit.empty() || record.m_kind == OrderedLineKind::BLANK)
            return;
        if (record.m_indent % unit.size() || record.m_indent / unit.size() != record.m_depth)
            throw CLegacyException("incorrect ordered line indentation");
        for (std::size_t offset = 0; offset < record.m_indent; offset += unit.size())
            if (std::string_view(record.m_bytes).substr(offset, unit.size()) != unit)
                throw CLegacyException("incorrect ordered line indentation");
    }
    void append(COrderedLineDocument& document, std::vector<std::size_t>& parents,
                std::string bytes, const CContext& c) const {
        if (bytes.size() > c.limits().m_maxString || !clean(bytes) ||
            document.m_records.size() >= c.limits().m_maxCollection || !c.limits().m_maxDepth)
            throw CLegacyException("ordered line exceeds lexical limits");
        COrderedLineRecord record;
        record.m_bytes = std::move(bytes);
        const auto first = record.m_bytes.find_first_not_of(" \t");
        record.m_indent = first == std::string::npos ? record.m_bytes.size() : first;
        const auto body = std::string_view(record.m_bytes).substr(record.m_indent);
        record.m_depth = parents.size();
        if (!parents.empty())
            record.m_parent = parents.back();
        if (body.empty())
            record.m_kind = OrderedLineKind::BLANK;
        else if (body == m_options.m_open) {
            if (document.m_records.empty() ||
                document.m_records.back().kind() != OrderedLineKind::FIELD ||
                document.m_records.back().depth() != record.m_depth ||
                parents.size() >= c.limits().m_maxDepth - 1)
                throw CLegacyException("unbound ordered line opening or depth exceeded");
            record.m_kind = OrderedLineKind::OPEN;
            // Marker is at the header's depth; its parent is the owning field.
            record.m_parent = document.m_records.size() - 1;
            parents.push_back(*record.m_parent);
        } else if (body == m_options.m_close) {
            if (parents.empty())
                throw CLegacyException("unmatched ordered line closing");
            record.m_kind = OrderedLineKind::CLOSE;
            parents.pop_back();
            --record.m_depth;
        } else if (const auto pos = body.find(m_options.m_separator);
                   pos != std::string_view::npos) {
            if (!pos)
                throw CLegacyException("empty ordered line field name");
            record.m_separator = record.m_indent + pos;
            record.m_value = record.m_separator + m_options.m_separator.size();
            record.m_kind =
                m_options.m_nullToken && std::string_view(record.m_bytes).substr(record.m_value) ==
                                             *m_options.m_nullToken
                    ? OrderedLineKind::NULL_FIELD
                    : OrderedLineKind::FIELD;
        } else if (m_options.m_bAllowOpaque)
            record.m_kind = OrderedLineKind::OPAQUE;
        else
            throw CLegacyException("unrecognized ordered line");
        checkIndent(record);
        document.m_records.push_back(std::move(record));
    }
    // A complete physical line, without its mandatory terminator. No lookahead
    // past the current line or the remaining transport extent.
    std::string readLine(std::istream& in, std::size_t& remaining, const CContext& c) const {
        std::string line;
        bool pending_cr = false;
        while (remaining) {
            const auto byte = in.get();
            if (byte == std::char_traits<char>::eof())
                throw CLegacyException("truncated ordered line extent");
            --remaining;
            const auto ch = static_cast<char>(byte);
            if (ch == '\n') {
                if (pending_cr != (m_options.m_lineEnding == "\r\n"))
                    throw CLegacyException("incorrect ordered line terminator");
                return line;
            }
            if (pending_cr || ch == '\0')
                throw CLegacyException("invalid ordered line byte");
            if (ch == '\r') {
                if (m_options.m_lineEnding != "\r\n")
                    throw CLegacyException("incorrect ordered line terminator");
                pending_cr = true;
            } else {
                if (line.size() >= c.limits().m_maxString)
                    throw CLegacyException("ordered line exceeds string limit");
                line.push_back(ch);
            }
        }
        throw CLegacyException("unterminated ordered line");
    }
    std::size_t validateDocument(const COrderedLineDocument& document, const CContext& c) const {
        if (document.m_options != m_options || !c.limits().m_maxDepth ||
            document.m_records.size() > c.limits().m_maxCollection)
            throw CLegacyException("ordered line document grammar or limit mismatch");
        auto remaining = c.limits().m_maxGraphBytes;
        for (const auto& record : document.m_records) {
            if (record.m_depth >= c.limits().m_maxDepth ||
                (record.kind() == OrderedLineKind::OPEN &&
                 record.m_depth == c.limits().m_maxDepth - 1) ||
                record.m_bytes.size() > c.limits().m_maxString || record.m_bytes.size() > remaining)
                throw CLegacyException("ordered line document exceeds limit");
            remaining -= record.m_bytes.size();
            if (m_options.m_lineEnding.size() > remaining)
                throw CLegacyException("ordered line document exceeds byte limit");
            remaining -= m_options.m_lineEnding.size();
        }
        return remaining;
    }

public:
    explicit COrderedLineGrammar(COrderedLineOptions options = {}) : m_options(std::move(options)) {
        validateOptions();
    }
    /// The byte extent includes line terminators. No implicit EOF-terminated
    /// final line, newline normalization, or lookahead outside this extent.
    COrderedLineDocument read(std::istream& in, std::size_t size, const CContext& c = {}) const {
        if (!in || !c.limits().m_maxDepth || size > c.limits().m_maxGraphBytes)
            throw CLegacyException("invalid ordered line extent");
        COrderedLineDocument result;
        result.m_options = m_options;
        std::vector<std::size_t> parents;
        while (size)
            append(result, parents, readLine(in, size, c), c);
        if (!parents.empty())
            throw CLegacyException("unterminated ordered line document");
        return result;
    }
    /// Validate a label before preparing a direct line-field binding.
    void validateFieldName(std::string_view name) const {
        if (!validToken(name) || name.find(m_options.m_separator) != std::string_view::npos)
            throw CLegacyException("invalid ordered line field name");
        // A separator overlapping the end of a name would change its identity
        // under the grammar's first-occurrence splitting rule.
        const auto separator = std::string_view(m_options.m_separator);
        for (std::size_t n = 1; n < separator.size() && n <= name.size(); ++n)
            if (name.substr(name.size() - n) == separator.substr(0, n) &&
                separator.substr(0, separator.size() - n) == separator.substr(n))
                throw CLegacyException("ambiguous ordered line field name");
    }
    bool hasNullToken() const noexcept {
        return m_options.m_nullToken.has_value();
    }
    /// Bound the lexical payload independently of its label and terminator.
    std::size_t fieldValueBudget(std::string_view name, std::size_t remaining,
                                 const CContext& c = {}) const {
        validateFieldName(name);
        remaining = std::min(remaining, c.limits().m_maxGraphBytes);
        if (!c.limits().m_maxDepth || !c.limits().m_maxCollection ||
            name.size() > c.limits().m_maxString || name.size() > remaining ||
            m_options.m_separator.size() > c.limits().m_maxString - name.size() ||
            m_options.m_separator.size() > remaining - name.size())
            throw CLegacyException("ordered line field exceeds limit");
        const auto prefix = name.size() + m_options.m_separator.size();
        if (m_options.m_lineEnding.size() > remaining - prefix)
            throw CLegacyException("ordered line field exceeds byte limit");
        return std::min(c.limits().m_maxString - prefix,
                        remaining - prefix - m_options.m_lineEnding.size());
    }
    /// Consume exactly one standalone field occurrence. The remaining budget
    /// may include later fields; neither their bytes nor their semantics are read.
    COrderedLineRecord readField(std::istream& in, std::size_t remaining,
                                 const CContext& c = {}) const {
        remaining = std::min(remaining, c.limits().m_maxGraphBytes);
        if (!in || !c.limits().m_maxDepth || !c.limits().m_maxCollection)
            throw CLegacyException("invalid ordered line field extent");
        COrderedLineDocument document;
        std::vector<std::size_t> parents;
        append(document, parents, readLine(in, remaining, c), c);
        if (!document.m_records.front().isField())
            throw CLegacyException("expected ordered line field");
        return std::move(document.m_records.front());
    }
    /// Consume one block occurrence (header, markers and descendants), or one
    /// explicit null field. The budget may include later sibling occurrences;
    /// neither seeking nor reading beyond the matching closing line is needed.
    COrderedLineDocument readBlock(std::istream& in, std::size_t remaining,
                                   const CContext& c = {}) const {
        remaining = std::min(remaining, c.limits().m_maxGraphBytes);
        if (!in || !c.limits().m_maxDepth || !c.limits().m_maxCollection)
            throw CLegacyException("invalid ordered line block extent");
        COrderedLineDocument result;
        result.m_options = m_options;
        std::vector<std::size_t> parents;
        append(result, parents, readLine(in, remaining, c), c);
        const auto kind = result.m_records.front().kind();
        if (kind == OrderedLineKind::NULL_FIELD)
            return result;
        if (kind != OrderedLineKind::FIELD)
            throw CLegacyException("expected ordered block header");
        append(result, parents, readLine(in, remaining, c), c);
        if (result.m_records.back().kind() != OrderedLineKind::OPEN)
            throw CLegacyException("expected ordered block opening");
        while (!parents.empty())
            append(result, parents, readLine(in, remaining, c), c);
        return result;
    }
    /// Extract the complete child extent, rebased by one configured indentation
    /// unit. Without an indentation rule, keep all child line bytes unchanged.
    std::string blockBody(const COrderedLineDocument& document, const CContext& c = {}) const {
        validateDocument(document, c);
        const auto& records = document.m_records;
        if (records.size() < 3 || records.front().kind() != OrderedLineKind::FIELD ||
            records[1].kind() != OrderedLineKind::OPEN || records[1].parent() != 0 ||
            records.back().kind() != OrderedLineKind::CLOSE || records.back().parent() != 0)
            throw CLegacyException("expected complete ordered block");
        std::string result;
        for (std::size_t i = 2; i + 1 < records.size(); ++i) {
            auto bytes = records[i].bytes();
            if (bytes.starts_with(m_options.m_indentUnit))
                bytes.remove_prefix(m_options.m_indentUnit.size());
            result.append(bytes);
            result += m_options.m_lineEnding;
        }
        return result;
    }
    /// Wrap a complete standalone child document in a non-null named block.
    /// Validate the combined physical line count, depth, strings and byte size
    /// before emitting anything; the child cannot escape its enclosing block.
    std::string encodeBlock(std::string_view name, std::string_view tag, std::string_view body,
                            std::size_t remaining, const CContext& c = {}) const {
        remaining = std::min(remaining, c.limits().m_maxGraphBytes);
        if (body.size() > remaining)
            throw CLegacyException("ordered block body exceeds byte limit");
        std::istringstream source{std::string(body)};
        const auto child = read(source, body.size(), c);
        auto result = encodeField(name, tag, remaining, c);
        auto add_line = [&](std::string_view prefix, std::string_view line) {
            auto budget = remaining - result.size();
            if (prefix.size() > budget || line.size() > budget - prefix.size() ||
                m_options.m_lineEnding.size() > budget - prefix.size() - line.size())
                throw CLegacyException("ordered block exceeds byte limit");
            result.append(prefix);
            result.append(line);
            result += m_options.m_lineEnding;
        };
        add_line({}, m_options.m_open);
        for (const auto& record : child.records())
            add_line(m_options.m_indentUnit, record.bytes());
        add_line({}, m_options.m_close);
        std::istringstream combined(result);
        (void)read(combined, result.size(), c);
        return result;
    }
    /// Construct one canonical field line. Disengaged value means an explicit
    /// null, not an absent field. A present value cannot spell the null token.
    std::string encodeField(std::string_view name, std::optional<std::string_view> value,
                            std::size_t remaining, const CContext& c = {}) const {
        const auto budget = fieldValueBudget(name, remaining, c);
        if ((!value && !m_options.m_nullToken) ||
            (value &&
             (!clean(*value) || (m_options.m_nullToken && *value == *m_options.m_nullToken))))
            throw CLegacyException("invalid ordered line field value");
        const auto payload = value ? *value : std::string_view(*m_options.m_nullToken);
        if (payload.size() > budget)
            throw CLegacyException("ordered line field payload exceeds limit");
        std::string result(name);
        result += m_options.m_separator;
        result += payload;
        result += m_options.m_lineEnding;
        return result;
    }
    /// Checked lexical edit of one occurrence; no native setter is invoked.
    /// Revalidate structure (e.g. a block header cannot become a null field).
    COrderedLineDocument withValue(const COrderedLineDocument& document, std::size_t index,
                                   std::string_view value, const CContext& c = {}) const {
        const auto remaining = validateDocument(document, c);
        if (index >= document.m_records.size() || !document.m_records[index].isField() ||
            !clean(value))
            throw CLegacyException("invalid ordered line value edit");
        const auto prefix = document.m_records[index].m_value;
        if (value.size() > c.limits().m_maxString - prefix)
            throw CLegacyException("ordered line value exceeds string limit");
        const auto previous_size = document.m_records[index].value().size();
        if (value.size() > previous_size && value.size() - previous_size > remaining)
            throw CLegacyException("ordered line value exceeds byte limit");
        COrderedLineDocument result;
        result.m_options = m_options;
        std::vector<std::size_t> parents;
        for (std::size_t i = 0; i < document.m_records.size(); ++i) {
            auto bytes = document.m_records[i].m_bytes;
            if (i == index) {
                bytes.resize(prefix);
                bytes.append(value);
            }
            append(result, parents, std::move(bytes), c);
        }
        if (!parents.empty())
            throw CLegacyException("unterminated ordered line document");
        validateDocument(result, c);
        return result;
    }
    /// Validate policy and limits before writing; output I/O failure itself
    /// cannot be rolled back. Unedited documents replay exact lexical bytes.
    void write(std::ostream& out, const COrderedLineDocument& document,
               const CContext& c = {}) const {
        validateDocument(document, c);
        if (!out)
            throw CLegacyException("unwritable ordered line stream");
        for (const auto& record : document.m_records) {
            detail::literal(out, record.m_bytes);
            detail::literal(out, m_options.m_lineEnding);
        }
    }
};
} // namespace lo6rs::serialization
