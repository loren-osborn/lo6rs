/** @file
 * @brief Bounded, lossless lexical records for ordered line-oriented grammars.
 */
#pragma once
#include <lo6rs/formats/context.hpp>
#include <lo6rs/formats/byte_io.hpp>
#include <lo6rs/formats/primitive_read.hpp>
#include <lo6rs/formats/primitive_write.hpp>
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
    CResult<std::string_view> nameImpl(CCallStackDebugContext& ctx) const {
        if (!isField())
            LO6RS_FAIL(ctx, CError("ordered line is not a field"));
        return std::string_view(m_bytes).substr(m_indent, m_separator - m_indent);
    }
    CResult<std::string_view> valueImpl(CCallStackDebugContext& ctx) const {
        if (!isField())
            LO6RS_FAIL(ctx, CError("ordered line is not a field"));
        return std::string_view(m_bytes).substr(m_value);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    std::string_view name() const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(nameImpl(ctx));
    }
    /// @exceptionsonly
    std::string_view value() const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(valueImpl(ctx));
    }
#endif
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
    using Status = CResult<std::monostate>;
    Status validateOptionsImpl(CCallStackDebugContext& ctx) const {
        if ((m_options.m_lineEnding != "\n" && m_options.m_lineEnding != "\r\n") ||
            !validToken(m_options.m_separator) || !validToken(m_options.m_open) ||
            !validToken(m_options.m_close) || m_options.m_open == m_options.m_close ||
            m_options.m_open.find(m_options.m_separator) != std::string::npos ||
            m_options.m_close.find(m_options.m_separator) != std::string::npos ||
            m_options.m_indentUnit.find_first_not_of(" \t") != std::string::npos ||
            (m_options.m_nullToken &&
             (m_options.m_nullToken->empty() || !clean(*m_options.m_nullToken))))
            LO6RS_FAIL(ctx, CError("invalid ordered line grammar"));
        return std::monostate{};
    }
    Status checkIndentImpl(const COrderedLineRecord& record, CCallStackDebugContext& ctx) const {
        const auto& unit = m_options.m_indentUnit;
        if (unit.empty() || record.m_kind == OrderedLineKind::BLANK)
            return std::monostate{};
        if (record.m_indent % unit.size() || record.m_indent / unit.size() != record.m_depth)
            LO6RS_FAIL(ctx, CError("incorrect ordered line indentation"));
        for (std::size_t offset = 0; offset < record.m_indent; offset += unit.size())
            if (std::string_view(record.m_bytes).substr(offset, unit.size()) != unit)
                LO6RS_FAIL(ctx, CError("incorrect ordered line indentation"));
        return std::monostate{};
    }
    Status appendImpl(COrderedLineDocument& document, std::vector<std::size_t>& parents,
                      std::string bytes, const CContext& c, CCallStackDebugContext& ctx) const {
        if (bytes.size() > c.limits().m_maxString || !clean(bytes) ||
            document.m_records.size() >= c.limits().m_maxCollection || !c.limits().m_maxDepth)
            LO6RS_FAIL(ctx, CError("ordered line exceeds lexical limits"));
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
                LO6RS_FAIL(ctx, CError("unbound ordered line opening or depth exceeded"));
            record.m_kind = OrderedLineKind::OPEN;
            // Marker is at the header's depth; its parent is the owning field.
            record.m_parent = document.m_records.size() - 1;
            parents.push_back(*record.m_parent);
        } else if (body == m_options.m_close) {
            if (parents.empty())
                LO6RS_FAIL(ctx, CError("unmatched ordered line closing"));
            record.m_kind = OrderedLineKind::CLOSE;
            parents.pop_back();
            --record.m_depth;
        } else if (const auto pos = body.find(m_options.m_separator);
                   pos != std::string_view::npos) {
            if (!pos)
                LO6RS_FAIL(ctx, CError("empty ordered line field name"));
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
            LO6RS_FAIL(ctx, CError("unrecognized ordered line"));
        const auto valid = checkIndentImpl(record, ctx);
        if (valid.encounteredError())
            return valid;
        document.m_records.push_back(std::move(record));
        return std::monostate{};
    }
    // A complete physical line, without its mandatory terminator. No lookahead
    // past the current line or the remaining transport extent.
    CResult<std::string> readLineImpl(std::istream& in, std::size_t& remaining, const CContext& c,
                                      CCallStackDebugContext& ctx) const {
        std::string line;
        bool pending_cr = false;
        while (remaining) {
            const auto byte = detail::read_byte_impl(in, ctx);
            if (byte.encounteredError())
                return CResult<std::string>::propagateFailure(byte);
            --remaining;
            const auto ch = byte.value();
            if (ch == '\n') {
                if (pending_cr != (m_options.m_lineEnding == "\r\n"))
                    LO6RS_FAIL(ctx, CError("incorrect ordered line terminator"));
                return line;
            }
            if (pending_cr || ch == '\0')
                LO6RS_FAIL(ctx, CError("invalid ordered line byte"));
            if (ch == '\r') {
                if (m_options.m_lineEnding != "\r\n")
                    LO6RS_FAIL(ctx, CError("incorrect ordered line terminator"));
                pending_cr = true;
            } else {
                if (line.size() >= c.limits().m_maxString)
                    LO6RS_FAIL(ctx, CError("ordered line exceeds string limit"));
                line.push_back(ch);
            }
        }
        LO6RS_FAIL(ctx, CError("unterminated ordered line"));
    }
    Status appendLineImpl(COrderedLineDocument& document, std::vector<std::size_t>& parents,
                          std::istream& in, std::size_t& remaining, const CContext& c,
                          CCallStackDebugContext& ctx) const {
        auto line = readLineImpl(in, remaining, c, ctx);
        if (line.encounteredError())
            return Status::propagateFailure(line);
        return appendImpl(document, parents, ::lo6rs::detail::take_fresh_success(std::move(line)),
                          c, ctx);
    }
    CResult<std::size_t> validateDocumentImpl(const COrderedLineDocument& document,
                                              const CContext& c,
                                              CCallStackDebugContext& ctx) const {
        if (document.m_options != m_options || !c.limits().m_maxDepth ||
            document.m_records.size() > c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("ordered line document grammar or limit mismatch"));
        auto remaining = c.limits().m_maxGraphBytes;
        for (const auto& record : document.m_records) {
            if (record.m_depth >= c.limits().m_maxDepth ||
                (record.kind() == OrderedLineKind::OPEN &&
                 record.m_depth == c.limits().m_maxDepth - 1) ||
                record.m_bytes.size() > c.limits().m_maxString || record.m_bytes.size() > remaining)
                LO6RS_FAIL(ctx, CError("ordered line document exceeds limit"));
            remaining -= record.m_bytes.size();
            if (m_options.m_lineEnding.size() > remaining)
                LO6RS_FAIL(ctx, CError("ordered line document exceeds byte limit"));
            remaining -= m_options.m_lineEnding.size();
        }
        return remaining;
    }

    struct CValidatedOptions {};
    COrderedLineGrammar(COrderedLineOptions options, CValidatedOptions)
        : m_options(std::move(options)) {}

public:
    // The default options are valid by construction. Custom options must be validated.
    COrderedLineGrammar() = default;
    [[nodiscard]] static CResult<COrderedLineGrammar> createImpl(COrderedLineOptions options,
                                                                 CCallStackDebugContext& ctx) {
        COrderedLineGrammar grammar(std::move(options), CValidatedOptions{});
        const auto valid = grammar.validateOptionsImpl(ctx);
        if (valid.encounteredError())
            return CResult<COrderedLineGrammar>::propagateFailure(valid);
        return grammar;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    explicit COrderedLineGrammar(COrderedLineOptions options) : m_options(std::move(options)) {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(validateOptionsImpl(ctx));
    }
#endif
    /// The byte extent includes line terminators. No implicit EOF-terminated
    /// final line, newline normalization, or lookahead outside this extent.
    CResult<COrderedLineDocument> readImpl(std::istream& in, std::size_t size, const CContext& c,
                                           CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(ctx, {"read ordered line document"});
        if (!in || !c.limits().m_maxDepth || size > c.limits().m_maxGraphBytes)
            LO6RS_FAIL(ctx, CError("invalid ordered line extent"));
        COrderedLineDocument result;
        result.m_options = m_options;
        std::vector<std::size_t> parents;
        while (size) {
            const auto status = appendLineImpl(result, parents, in, size, c, ctx);
            if (status.encounteredError())
                return CResult<COrderedLineDocument>::propagateFailure(status);
        }
        if (!parents.empty())
            LO6RS_FAIL(ctx, CError("unterminated ordered line document"));
        return result;
    }
    /// Validate a label before preparing a direct line-field binding.
    Status validateFieldNameImpl(std::string_view name, CCallStackDebugContext& ctx) const {
        if (!validToken(name) || name.find(m_options.m_separator) != std::string_view::npos)
            LO6RS_FAIL(ctx, CError("invalid ordered line field name"));
        // A separator overlapping the end of a name would change its identity
        // under the grammar's first-occurrence splitting rule.
        const auto separator = std::string_view(m_options.m_separator);
        for (std::size_t n = 1; n < separator.size() && n <= name.size(); ++n)
            if (name.substr(name.size() - n) == separator.substr(0, n) &&
                separator.substr(0, separator.size() - n) == separator.substr(n))
                LO6RS_FAIL(ctx, CError("ambiguous ordered line field name"));
        return std::monostate{};
    }
    bool hasNullToken() const noexcept {
        return m_options.m_nullToken.has_value();
    }
    /// Bound the lexical payload independently of its label and terminator.
    CResult<std::size_t> fieldValueBudgetImpl(std::string_view name, std::size_t remaining,
                                              const CContext& c,
                                              CCallStackDebugContext& ctx) const {
        const auto valid = validateFieldNameImpl(name, ctx);
        if (valid.encounteredError())
            return CResult<std::size_t>::propagateFailure(valid);
        remaining = std::min(remaining, c.limits().m_maxGraphBytes);
        if (!c.limits().m_maxDepth || !c.limits().m_maxCollection ||
            name.size() > c.limits().m_maxString || name.size() > remaining ||
            m_options.m_separator.size() > c.limits().m_maxString - name.size() ||
            m_options.m_separator.size() > remaining - name.size())
            LO6RS_FAIL(ctx, CError("ordered line field exceeds limit"));
        const auto prefix = name.size() + m_options.m_separator.size();
        if (m_options.m_lineEnding.size() > remaining - prefix)
            LO6RS_FAIL(ctx, CError("ordered line field exceeds byte limit"));
        return std::min(c.limits().m_maxString - prefix,
                        remaining - prefix - m_options.m_lineEnding.size());
    }
    /// Consume exactly one standalone field occurrence. The remaining budget
    /// may include later fields; neither their bytes nor their semantics are read.
    CResult<COrderedLineRecord> readFieldImpl(std::istream& in, std::size_t remaining,
                                              const CContext& c,
                                              CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(ctx, {"read ordered field"});
        remaining = std::min(remaining, c.limits().m_maxGraphBytes);
        if (!in || !c.limits().m_maxDepth || !c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("invalid ordered line field extent"));
        COrderedLineDocument document;
        std::vector<std::size_t> parents;
        const auto status = appendLineImpl(document, parents, in, remaining, c, ctx);
        if (status.encounteredError())
            return CResult<COrderedLineRecord>::propagateFailure(status);
        if (!document.m_records.front().isField())
            LO6RS_FAIL(ctx, CError("expected ordered line field"));
        return std::move(document.m_records.front());
    }
    /// Consume one block occurrence (header, markers and descendants), or one
    /// explicit null field. The budget may include later sibling occurrences;
    /// neither seeking nor reading beyond the matching closing line is needed.
    CResult<COrderedLineDocument> readBlockImpl(std::istream& in, std::size_t remaining,
                                                const CContext& c,
                                                CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(ctx, {"read ordered block"});
        remaining = std::min(remaining, c.limits().m_maxGraphBytes);
        if (!in || !c.limits().m_maxDepth || !c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("invalid ordered line block extent"));
        COrderedLineDocument result;
        result.m_options = m_options;
        std::vector<std::size_t> parents;
        {
            const auto status = appendLineImpl(result, parents, in, remaining, c, ctx);
            if (status.encounteredError())
                return CResult<COrderedLineDocument>::propagateFailure(status);
        }
        const auto kind = result.m_records.front().kind();
        if (kind == OrderedLineKind::NULL_FIELD)
            return result;
        if (kind != OrderedLineKind::FIELD)
            LO6RS_FAIL(ctx, CError("expected ordered block header"));
        {
            const auto status = appendLineImpl(result, parents, in, remaining, c, ctx);
            if (status.encounteredError())
                return CResult<COrderedLineDocument>::propagateFailure(status);
        }
        if (result.m_records.back().kind() != OrderedLineKind::OPEN)
            LO6RS_FAIL(ctx, CError("expected ordered block opening"));
        while (!parents.empty()) {
            const auto status = appendLineImpl(result, parents, in, remaining, c, ctx);
            if (status.encounteredError())
                return CResult<COrderedLineDocument>::propagateFailure(status);
        }
        return result;
    }
    /// Extract the complete child extent, rebased by one configured indentation
    /// unit. Without an indentation rule, keep all child line bytes unchanged.
    CResult<std::string> blockBodyImpl(const COrderedLineDocument& document, const CContext& c,
                                       CCallStackDebugContext& ctx) const {
        const auto valid = validateDocumentImpl(document, c, ctx);
        if (valid.encounteredError())
            return CResult<std::string>::propagateFailure(valid);
        const auto& records = document.m_records;
        if (records.size() < 3 || records.front().kind() != OrderedLineKind::FIELD ||
            records[1].kind() != OrderedLineKind::OPEN || records[1].parent() != 0 ||
            records.back().kind() != OrderedLineKind::CLOSE || records.back().parent() != 0)
            LO6RS_FAIL(ctx, CError("expected complete ordered block"));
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
    CResult<std::string> encodeBlockImpl(std::string_view name, std::string_view tag,
                                         std::string_view body, std::size_t remaining,
                                         const CContext& c, CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(ctx, {"encode ordered block"});
        remaining = std::min(remaining, c.limits().m_maxGraphBytes);
        if (body.size() > remaining)
            LO6RS_FAIL(ctx, CError("ordered block body exceeds byte limit"));
        std::istringstream source{std::string(body)};
        const auto child = readImpl(source, body.size(), c, ctx);
        if (child.encounteredError())
            return CResult<std::string>::propagateFailure(child);
        auto field = encodeFieldImpl(name, tag, remaining, c, ctx);
        if (field.encounteredError())
            return field;
        auto result = ::lo6rs::detail::take_fresh_success(std::move(field));
        auto add_line = [&](std::string_view prefix, std::string_view line) -> Status {
            auto budget = remaining - result.size();
            if (prefix.size() > budget || line.size() > budget - prefix.size() ||
                m_options.m_lineEnding.size() > budget - prefix.size() - line.size())
                LO6RS_FAIL(ctx, CError("ordered block exceeds byte limit"));
            result.append(prefix);
            result.append(line);
            result += m_options.m_lineEnding;
            return std::monostate{};
        };
        const auto opened = add_line({}, m_options.m_open);
        if (opened.encounteredError())
            return CResult<std::string>::propagateFailure(opened);
        for (const auto& record : child.value().records()) {
            const auto status = add_line(m_options.m_indentUnit, record.bytes());
            if (status.encounteredError())
                return CResult<std::string>::propagateFailure(status);
        }
        const auto closed = add_line({}, m_options.m_close);
        if (closed.encounteredError())
            return CResult<std::string>::propagateFailure(closed);
        std::istringstream combined(result);
        const auto checked = readImpl(combined, result.size(), c, ctx);
        if (checked.encounteredError())
            return CResult<std::string>::propagateFailure(checked);
        return result;
    }
    /// Construct one canonical field line. Disengaged value means an explicit
    /// null, not an absent field. A present value cannot spell the null token.
    CResult<std::string> encodeFieldImpl(std::string_view name,
                                         std::optional<std::string_view> value,
                                         std::size_t remaining, const CContext& c,
                                         CCallStackDebugContext& ctx) const {
        const auto budget = fieldValueBudgetImpl(name, remaining, c, ctx);
        if (budget.encounteredError())
            return CResult<std::string>::propagateFailure(budget);
        if ((!value && !m_options.m_nullToken) ||
            (value &&
             (!clean(*value) || (m_options.m_nullToken && *value == *m_options.m_nullToken))))
            LO6RS_FAIL(ctx, CError("invalid ordered line field value"));
        const auto payload = value ? *value : std::string_view(*m_options.m_nullToken);
        if (payload.size() > budget.value())
            LO6RS_FAIL(ctx, CError("ordered line field payload exceeds limit"));
        std::string result(name);
        result += m_options.m_separator;
        result += payload;
        result += m_options.m_lineEnding;
        return result;
    }
    /// Checked lexical edit of one occurrence; no native setter is invoked.
    /// Revalidate structure (e.g. a block header cannot become a null field).
    CResult<COrderedLineDocument> withValueImpl(const COrderedLineDocument& document,
                                                std::size_t index, std::string_view value,
                                                const CContext& c,
                                                CCallStackDebugContext& ctx) const {
        const auto remaining = validateDocumentImpl(document, c, ctx);
        if (remaining.encounteredError())
            return CResult<COrderedLineDocument>::propagateFailure(remaining);
        if (index >= document.m_records.size() || !document.m_records[index].isField() ||
            !clean(value))
            LO6RS_FAIL(ctx, CError("invalid ordered line value edit"));
        const auto prefix = document.m_records[index].m_value;
        if (value.size() > c.limits().m_maxString - prefix)
            LO6RS_FAIL(ctx, CError("ordered line value exceeds string limit"));
        const auto previous_size = document.m_records[index].m_bytes.size() - prefix;
        if (value.size() > previous_size && value.size() - previous_size > remaining.value())
            LO6RS_FAIL(ctx, CError("ordered line value exceeds byte limit"));
        COrderedLineDocument result;
        result.m_options = m_options;
        std::vector<std::size_t> parents;
        for (std::size_t i = 0; i < document.m_records.size(); ++i) {
            auto bytes = document.m_records[i].m_bytes;
            if (i == index) {
                bytes.resize(prefix);
                bytes.append(value);
            }
            const auto status = appendImpl(result, parents, std::move(bytes), c, ctx);
            if (status.encounteredError())
                return CResult<COrderedLineDocument>::propagateFailure(status);
        }
        if (!parents.empty())
            LO6RS_FAIL(ctx, CError("unterminated ordered line document"));
        const auto valid = validateDocumentImpl(result, c, ctx);
        if (valid.encounteredError())
            return CResult<COrderedLineDocument>::propagateFailure(valid);
        return result;
    }
    /// Validate policy and limits before writing; output I/O failure itself
    /// cannot be rolled back. Unedited documents replay exact lexical bytes.
    Status writeImpl(std::ostream& out, const COrderedLineDocument& document, const CContext& c,
                     CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(ctx, {"write ordered line document"});
        const auto valid = validateDocumentImpl(document, c, ctx);
        if (valid.encounteredError())
            return Status::propagateFailure(valid);
        if (!out)
            LO6RS_FAIL(ctx, CError("unwritable ordered line stream"));
        for (const auto& record : document.m_records) {
            const auto body = detail::write_bytes_impl(out, record.m_bytes, ctx);
            if (body.encounteredError())
                return body;
            const auto end = detail::write_bytes_impl(out, m_options.m_lineEnding, ctx);
            if (end.encounteredError())
                return end;
        }
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    // Transitional adapters for existing record and object consumers.
    /// @exceptionsonly
    COrderedLineDocument read(std::istream& in, std::size_t size, const CContext& c = {}) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(readImpl(in, size, c, ctx));
    }
    /// @exceptionsonly
    void validateFieldName(std::string_view name) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(validateFieldNameImpl(name, ctx));
    }
    /// @exceptionsonly
    std::size_t fieldValueBudget(std::string_view name, std::size_t remaining,
                                 const CContext& c = {}) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(fieldValueBudgetImpl(name, remaining, c, ctx));
    }
    /// @exceptionsonly
    COrderedLineRecord readField(std::istream& in, std::size_t remaining,
                                 const CContext& c = {}) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(readFieldImpl(in, remaining, c, ctx));
    }
    /// @exceptionsonly
    COrderedLineDocument readBlock(std::istream& in, std::size_t remaining,
                                   const CContext& c = {}) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(readBlockImpl(in, remaining, c, ctx));
    }
    /// @exceptionsonly
    std::string blockBody(const COrderedLineDocument& document, const CContext& c = {}) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(blockBodyImpl(document, c, ctx));
    }
    /// @exceptionsonly
    std::string encodeBlock(std::string_view name, std::string_view tag, std::string_view body,
                            std::size_t remaining, const CContext& c = {}) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(encodeBlockImpl(name, tag, body, remaining, c, ctx));
    }
    /// @exceptionsonly
    std::string encodeField(std::string_view name, std::optional<std::string_view> value,
                            std::size_t remaining, const CContext& c = {}) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(encodeFieldImpl(name, value, remaining, c, ctx));
    }
    /// @exceptionsonly
    COrderedLineDocument withValue(const COrderedLineDocument& document, std::size_t index,
                                   std::string_view value, const CContext& c = {}) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(withValueImpl(document, index, value, c, ctx));
    }
    /// @exceptionsonly
    void write(std::ostream& out, const COrderedLineDocument& document,
               const CContext& c = {}) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(writeImpl(out, document, c, ctx));
    }
#endif
};
} // namespace lo6rs::serialization
