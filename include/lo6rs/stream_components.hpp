#pragma once
#include <lo6rs/graph.hpp>

namespace lo6rs::serialization {
// Capabilities describe the bytes exposed at a component's boundary. Neutral
// components (e.g. dictionary identity management) have no byte boundary.
enum class StreamRepresentation { text_compatible, binary_only };
enum class StreamDocumentKind { text, binary };
inline void require_stream_representation(StreamRepresentation r, StreamDocumentKind kind) {
    if (r != StreamRepresentation::text_compatible && r != StreamRepresentation::binary_only)
        throw Error("invalid stream representation capability");
    if (kind == StreamDocumentKind::text && r != StreamRepresentation::text_compatible)
        throw Error("binary-only component at textual stream boundary");
}
// A boundary describes the exposed encoding, not its semantic type. A known
// element count is not a byte extent; schema_extent requires type/context.
enum class StreamBoundaryKind {
    fixed_bytes,
    schema_extent,
    byte_length_prefix,
    terminator,
    enclosure,
    intrinsic,
    grammar_separator,
    remaining_extent,
    element_count,
    delegated
};
struct StreamBoundary {
    StreamBoundaryKind kind = StreamBoundaryKind::intrinsic;
    std::optional<std::size_t> fixed_bytes = std::nullopt;
};
inline void validate_stream_boundary(StreamBoundary b) {
    switch (b.kind) {
    case StreamBoundaryKind::fixed_bytes:
        if (!b.fixed_bytes || !*b.fixed_bytes)
            throw Error("missing or zero fixed stream extent");
        return;
    case StreamBoundaryKind::schema_extent:
    case StreamBoundaryKind::byte_length_prefix:
    case StreamBoundaryKind::terminator:
    case StreamBoundaryKind::enclosure:
    case StreamBoundaryKind::intrinsic:
    case StreamBoundaryKind::grammar_separator:
    case StreamBoundaryKind::remaining_extent:
    case StreamBoundaryKind::element_count:
    case StreamBoundaryKind::delegated:
        if (b.fixed_bytes)
            throw Error("unexpected fixed stream extent");
        return;
    }
    throw Error("invalid stream boundary kind");
}
// A grammar separator is an explicit service, not a consequence of text bytes.
// This checks local composition only, not arbitrary consumer grammar ambiguity.
enum class StreamBoundaryContext { consecutive_values, grammar_separated, payload_frame };
inline void require_stream_boundary(StreamBoundary b, StreamBoundaryContext scope) {
    validate_stream_boundary(b);
    if (scope != StreamBoundaryContext::consecutive_values &&
        scope != StreamBoundaryContext::grammar_separated &&
        scope != StreamBoundaryContext::payload_frame)
        throw Error("invalid stream boundary context");
    if (b.kind == StreamBoundaryKind::delegated && scope != StreamBoundaryContext::payload_frame)
        throw Error("stream value has no independent boundary");
    if (b.kind == StreamBoundaryKind::remaining_extent)
        throw Error("stream value requires an explicitly bounded remaining extent");
    if (b.kind == StreamBoundaryKind::grammar_separator &&
        scope != StreamBoundaryContext::grammar_separated)
        throw Error("stream value requires a grammar separator");
}
inline void require_stream_index_boundary(StreamBoundary b) {
    require_stream_boundary(b, StreamBoundaryContext::consecutive_values);
    if (b.kind == StreamBoundaryKind::schema_extent || b.kind == StreamBoundaryKind::element_count)
        throw Error("stream index requires an independent scalar extent");
}
// Identity management is independent of entry encoding, layout, or document kind.
template <class Key, class Hash = std::hash<Key>, class Equal = std::equal_to<Key>>
class StreamDictionary {
    memory::UnorderedMap<Key, std::size_t, Hash, Equal> ids_;

public:
    template <class Lookup> std::optional<std::size_t> find(const Lookup& key) const {
        auto i = ids_.find(key);
        return i == ids_.end() ? std::nullopt : std::optional<std::size_t>(i->second);
    }
    std::size_t append(Key key, std::size_t limit) {
        auto id = ids_.size();
        if (id >= limit || !ids_.emplace(std::move(key), id).second)
            throw Error("duplicate or excessive stream dictionary entry");
        return id;
    }
};
struct StreamSectionSpec {
    std::string name;
    memory::Vector<std::string> read_dependencies;
};
// Physical order is the declaration order. Read dependencies are a DAG;
// reverse order finalizes discovery producers before their dependencies.
class StreamSectionPlan {
    memory::Vector<StreamSectionSpec> sections_;
    memory::Vector<std::size_t> read_, finalize_;

public:
    explicit StreamSectionPlan(memory::Vector<StreamSectionSpec> sections)
        : sections_(std::move(sections)) {
        memory::UnorderedMap<std::string, std::size_t> names;
        for (std::size_t i = 0; i < sections_.size(); ++i)
            if (sections_[i].name.empty() || !names.emplace(sections_[i].name, i).second)
                throw Error("empty or duplicate stream section name");
        memory::Vector<memory::Vector<std::size_t>> dependencies(sections_.size());
        for (std::size_t i = 0; i < sections_.size(); ++i) {
            memory::UnorderedSet<std::size_t> seen;
            for (const auto& name : sections_[i].read_dependencies) {
                auto found = names.find(name);
                if (found == names.end() || !seen.insert(found->second).second)
                    throw Error("missing or duplicate stream section dependency");
                dependencies[i].push_back(found->second);
            }
        }
        // Stable topological ordering, without recursive stack growth.
        memory::Vector<bool> complete(sections_.size());
        while (read_.size() < sections_.size()) {
            bool progress = false;
            for (std::size_t i = 0; i < sections_.size(); ++i) {
                if (complete[i] || !std::all_of(dependencies[i].begin(), dependencies[i].end(),
                                                [&](std::size_t d) { return complete[d]; }))
                    continue;
                complete[i] = true;
                read_.push_back(i);
                progress = true;
            }
            if (!progress)
                throw Error("cyclic stream section dependencies");
        }
        finalize_.assign(read_.rbegin(), read_.rend());
    }
    const auto& sections() const noexcept {
        return sections_;
    }
    const auto& read_order() const noexcept {
        return read_;
    }
    const auto& finalization_order() const noexcept {
        return finalize_;
    }
};
class StreamIndexCodec {
public:
    virtual ~StreamIndexCodec() = default;
    virtual StreamRepresentation representation() const noexcept = 0;
    virtual void write(std::ostream&, std::size_t) const = 0;
    virtual std::size_t read(std::istream&) const = 0;
    virtual StreamBoundary boundary_contract() const noexcept {
        return {};
    }
};
namespace stream_detail {
enum class IndexMode { fixed32, variable, network32, decimal };
class IndexCodec final : public StreamIndexCodec {
    IndexMode mode_;

public:
    explicit IndexCodec(IndexMode mode) : mode_(mode) {}
    StreamRepresentation representation() const noexcept override {
        return mode_ == IndexMode::decimal ? StreamRepresentation::text_compatible
                                           : StreamRepresentation::binary_only;
    }
    StreamBoundary boundary_contract() const noexcept override {
        switch (mode_) {
        case IndexMode::fixed32:
        case IndexMode::network32:
            return {StreamBoundaryKind::fixed_bytes, 4};
        case IndexMode::variable:
            return {StreamBoundaryKind::intrinsic};
        case IndexMode::decimal:
            return {StreamBoundaryKind::terminator};
        }
        return {};
    }
    void write(std::ostream& out, std::size_t n) const override {
        if (n > UINT32_MAX)
            throw Error("stream index exceeds 32 bits");
        auto v = static_cast<std::uint32_t>(n);
        switch (mode_) {
        case IndexMode::fixed32:
            detail::fixed_write(out, v);
            break;
        case IndexMode::variable:
            detail::var_write(out, v);
            break;
        case IndexMode::network32:
            for (unsigned i = 4; i; --i)
                detail::put(out, static_cast<char>(v >> ((i - 1) * 8)));
            break;
        case IndexMode::decimal:
            detail::number_write(out, v);
            detail::put(out, ';');
            break;
        }
    }
    std::size_t read(std::istream& in) const override {
        switch (mode_) {
        case IndexMode::fixed32:
            return detail::fixed_read<std::uint32_t>(in);
        case IndexMode::variable:
            return detail::var_read<std::uint32_t>(in);
        case IndexMode::network32: {
            std::uint32_t v = 0;
            for (unsigned i = 0; i < 4; ++i)
                v = (v << 8) | static_cast<unsigned char>(detail::get(in));
            return v;
        }
        case IndexMode::decimal: {
            auto v = detail::number_read<std::uint32_t>(in);
            detail::expect(in, ';');
            return v;
        }
        }
        throw Error("invalid stream index codec");
    }
};
} // namespace stream_detail
inline auto little_endian_index32() {
    static const std::shared_ptr<const StreamIndexCodec> v =
        std::make_shared<stream_detail::IndexCodec>(stream_detail::IndexMode::fixed32);
    return v;
}
inline auto varuint_index() {
    static const std::shared_ptr<const StreamIndexCodec> v =
        std::make_shared<stream_detail::IndexCodec>(stream_detail::IndexMode::variable);
    return v;
}
inline auto network_index32() {
    static const std::shared_ptr<const StreamIndexCodec> v =
        std::make_shared<stream_detail::IndexCodec>(stream_detail::IndexMode::network32);
    return v;
}
inline auto decimal_index() {
    static const std::shared_ptr<const StreamIndexCodec> v =
        std::make_shared<stream_detail::IndexCodec>(stream_detail::IndexMode::decimal);
    return v;
}
// Collections describe cardinality, not the byte length of their payload.
class StreamCollectionCodec : public StreamCollectionAccess {
public:
    virtual StreamRepresentation representation() const noexcept = 0;
    virtual StreamBoundary boundary_contract() const noexcept = 0;
};
namespace stream_detail {
class CountedCollection final : public StreamCollectionCodec {
    std::shared_ptr<const StreamIndexCodec> count_;

public:
    explicit CountedCollection(std::shared_ptr<const StreamIndexCodec> count)
        : count_(std::move(count)) {
        if (!count_)
            throw Error("missing collection count codec");
        require_stream_index_boundary(count_->boundary_contract());
    }
    StreamRepresentation representation() const noexcept override {
        return count_->representation();
    }
    StreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::element_count};
    }
    void begin_write(std::ostream& out, std::size_t n, const Context& c) const override {
        if (n > c.max_collection)
            throw Error("collection limit exceeded");
        count_->write(out, n);
    }
    void item_begin_write(std::ostream&, const Context&, std::size_t) const override {}
    void item_end_write(std::ostream&, const Context&) const override {}
    void end_write(std::ostream&, const Context&) const override {}
    std::optional<std::size_t> begin_read(std::istream& in, const Context&) const override {
        return count_->read(in);
    }
    bool has_item(std::istream&, const Context&) const override {
        throw Error("counted collection does not probe markers");
    }
    void item_begin_read(std::istream&, const Context&, std::size_t) const override {}
    void item_end_read(std::istream&, const Context&) const override {}
    void end_read(std::istream&, const Context&) const override {}
};
// An explicit item marker makes the closing marker unambiguous even when a
// self-delimiting binary element starts with the closing byte. Only probe
// between elements; never scan payload bytes for markers.
class MarkedCollection final : public StreamCollectionCodec {
    char begin_, item_, end_;
    static void expect_byte(std::istream& in, char expected) {
        if (detail::get(in) != expected)
            throw Error("invalid collection marker");
    }

public:
    MarkedCollection(char begin, char item, char end) : begin_(begin), item_(item), end_(end) {
        if (item_ == end_)
            throw Error("ambiguous collection item and end markers");
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::binary_only;
    }
    StreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::enclosure};
    }
    void begin_write(std::ostream& out, std::size_t n, const Context& c) const override {
        if (n > c.max_collection)
            throw Error("collection limit exceeded");
        detail::put(out, begin_);
    }
    void item_begin_write(std::ostream& out, const Context&, std::size_t) const override {
        detail::put(out, item_);
    }
    void item_end_write(std::ostream&, const Context&) const override {}
    void end_write(std::ostream& out, const Context&) const override {
        detail::put(out, end_);
    }
    std::optional<std::size_t> begin_read(std::istream& in, const Context&) const override {
        expect_byte(in, begin_);
        return std::nullopt;
    }
    bool has_item(std::istream& in, const Context&) const override {
        auto b = in.rdbuf()->sgetc();
        if (b == std::char_traits<char>::to_int_type(item_))
            return true;
        if (b == std::char_traits<char>::to_int_type(end_))
            return false;
        throw Error("invalid or truncated collection marker");
    }
    void item_begin_read(std::istream& in, const Context&, std::size_t) const override {
        expect_byte(in, item_);
    }
    void item_end_read(std::istream&, const Context&) const override {}
    void end_read(std::istream& in, const Context&) const override {
        expect_byte(in, end_);
    }
};
} // namespace stream_detail
inline std::shared_ptr<const StreamCollectionCodec>
counted_collection(std::shared_ptr<const StreamIndexCodec> count) {
    return std::make_shared<stream_detail::CountedCollection>(std::move(count));
}
inline std::shared_ptr<const StreamCollectionCodec> marked_collection(char begin, char item,
                                                                      char end) {
    return std::make_shared<stream_detail::MarkedCollection>(begin, item, end);
}
// These two layouts share the native Text lexical grammar. Only whitespace
// changes; the existing discovery and opaque-value scanners remain valid.
enum class TextCollectionLayout { indented, compact };
namespace stream_detail {
class TextCollection final : public StreamCollectionCodec {
    TextCollectionLayout layout_;

public:
    explicit TextCollection(TextCollectionLayout layout) : layout_(layout) {
        if (layout != TextCollectionLayout::indented && layout != TextCollectionLayout::compact)
            throw Error("invalid text collection layout");
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::text_compatible;
    }
    StreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::enclosure};
    }
    void begin_write(std::ostream& out, std::size_t n, const Context& c) const override {
        if (n > c.max_collection)
            throw Error("collection limit exceeded");
        detail::put(out, detail::text_syntax(c).collection_open);
        ++out.iword(Text::depth_slot());
        out.iword(Text::empty_slot()) = 1;
    }
    void item_begin_write(std::ostream& out, const Context& c, std::size_t) const override {
        out.iword(Text::empty_slot()) = 0;
        if (layout_ == TextCollectionLayout::indented)
            detail::text_line(out, c);
    }
    void item_end_write(std::ostream& out, const Context& c) const override {
        out.iword(Text::empty_slot()) = 0;
        detail::put(out, detail::text_syntax(c).separator);
    }
    void end_write(std::ostream& out, const Context& c) const override {
        --out.iword(Text::depth_slot());
        if (layout_ == TextCollectionLayout::indented && !out.iword(Text::empty_slot()))
            detail::text_line(out, c);
        detail::put(out, detail::text_syntax(c).collection_close);
        out.iword(Text::empty_slot()) = 0;
    }
    std::optional<std::size_t> begin_read(std::istream& in, const Context& c) const override {
        detail::expect(in, detail::text_syntax(c).collection_open);
        return std::nullopt;
    }
    bool has_item(std::istream& in, const Context& c) const override {
        in >> std::ws;
        if (in.peek() == EOF)
            throw Error("truncated sequence");
        return in.peek() != detail::text_syntax(c).collection_close;
    }
    void item_begin_read(std::istream&, const Context&, std::size_t) const override {}
    void item_end_read(std::istream& in, const Context& c) const override {
        detail::expect(in, detail::text_syntax(c).separator);
    }
    void end_read(std::istream& in, const Context& c) const override {
        detail::expect(in, detail::text_syntax(c).collection_close);
    }
};
} // namespace stream_detail
inline std::shared_ptr<const StreamCollectionCodec>
text_collection(TextCollectionLayout layout = TextCollectionLayout::indented) {
    static const auto indented =
        std::make_shared<stream_detail::TextCollection>(TextCollectionLayout::indented);
    static const auto compact =
        std::make_shared<stream_detail::TextCollection>(TextCollectionLayout::compact);
    switch (layout) {
    case TextCollectionLayout::indented:
        return indented;
    case TextCollectionLayout::compact:
        return compact;
    }
    throw Error("invalid text collection layout");
}
class StreamStringPool {
public:
    virtual ~StreamStringPool() = default;
    virtual std::size_t intern_string(std::string_view, const Context&) = 0;
    virtual std::string_view lookup_string(std::size_t) const = 0;
};
enum class StreamDirection { read, write };
struct StreamStringServices;
class StreamSectionState {
public:
    virtual ~StreamSectionState() = default;
    virtual void write(std::ostream&, const Context&, const StreamStringServices&) = 0;
    virtual void read(std::istream&, const Context&, const StreamStringServices&) = 0;
};
class StreamSectionComponent {
public:
    virtual ~StreamSectionComponent() = default;
    virtual StreamSectionSpec specification() const = 0;
    virtual StreamRepresentation representation() const noexcept = 0;
    virtual std::unique_ptr<StreamSectionState> create(StreamDirection, const Context&) const = 0;
};
class StreamSectionStates {
    memory::Map<std::string, std::unique_ptr<StreamSectionState>, std::less<>> states_;

public:
    void add(std::string name, std::unique_ptr<StreamSectionState> state) {
        if (!state || !states_.emplace(std::move(name), std::move(state)).second)
            throw Error("invalid stream section state");
    }
    StreamSectionState& at(std::string_view name) const {
        auto i = states_.find(name);
        if (i == states_.end())
            throw Error("missing stream section state");
        return *i->second;
    }
};
struct StreamStringServices {
    StreamStringPool* pool = nullptr;
    const StreamIndexCodec* indices = nullptr;
    const StreamSectionStates* sections = nullptr;
    StreamSectionState& section(std::string_view name) const {
        if (!sections)
            throw Error("missing stream section services");
        return sections->at(name);
    }
};
enum class StreamPoolRequirement { none, string_pool };
class StreamStringCodec {
public:
    virtual ~StreamStringCodec() = default;
    virtual StreamRepresentation representation() const noexcept = 0;
    virtual StreamBoundary boundary_contract() const noexcept {
        return {};
    }
    virtual StreamPoolRequirement pool_requirement() const noexcept {
        return StreamPoolRequirement::none;
    }
    // Custom sections consulted by this representation, independent of the
    // document's physical ordering. These become dependencies of the caller.
    virtual memory::Vector<std::string> section_dependencies() const {
        return {};
    }
    virtual void write(std::ostream&, std::string_view, const Context&,
                       const StreamStringServices&) const = 0;
    virtual std::string read(std::istream&, const Context&, const StreamStringServices&) const = 0;
};
namespace stream_detail {
class QuotedString final : public StreamStringCodec {
public:
    StreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::enclosure};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::text_compatible;
    }
    void write(std::ostream& out, std::string_view value, const Context&,
               const StreamStringServices&) const override {
        detail::quoted_write(out, value);
    }
    std::string read(std::istream& in, const Context& c,
                     const StreamStringServices&) const override {
        return detail::quoted_read(in, c.max_string);
    }
};
class TerminatedString final : public StreamStringCodec {
public:
    StreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::terminator};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::binary_only;
    }
    void write(std::ostream& out, std::string_view value, const Context&,
               const StreamStringServices&) const override {
        if (value.find('\0') != std::string_view::npos)
            throw Error("embedded NUL in terminated string");
        detail::literal(out, value);
        detail::put(out, 0);
    }
    std::string read(std::istream& in, const Context& c,
                     const StreamStringServices&) const override {
        std::string result;
        for (;;) {
            auto ch = detail::get(in);
            if (!ch)
                return result;
            if (result.size() >= c.max_string)
                throw Error("stream string limit exceeded");
            result.push_back(ch);
        }
    }
};
class LengthString final : public StreamStringCodec {
    std::shared_ptr<const StreamIndexCodec> length_;

public:
    explicit LengthString(std::shared_ptr<const StreamIndexCodec> length)
        : length_(std::move(length)) {
        if (!length_)
            throw Error("missing string length codec");
        require_stream_index_boundary(length_->boundary_contract());
    }
    StreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::byte_length_prefix};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::binary_only;
    }
    void write(std::ostream& out, std::string_view value, const Context&,
               const StreamStringServices&) const override {
        length_->write(out, value.size());
        detail::literal(out, value);
    }
    std::string read(std::istream& in, const Context& c,
                     const StreamStringServices&) const override {
        return detail::sized_string_read(in, length_->read(in), c.max_string, std::string{});
    }
};
class PooledString final : public StreamStringCodec {
public:
    // The selected index representation supplies the actual byte domain.
    // The current pool layout is binary-only, independently of index notation.
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::binary_only;
    }
    StreamPoolRequirement pool_requirement() const noexcept override {
        return StreamPoolRequirement::string_pool;
    }
    void write(std::ostream& out, std::string_view value, const Context& c,
               const StreamStringServices& s) const override {
        if (!s.pool || !s.indices)
            throw Error("missing stream string pool service");
        s.indices->write(out, s.pool->intern_string(value, c));
    }
    std::string read(std::istream& in, const Context&,
                     const StreamStringServices& s) const override {
        if (!s.pool || !s.indices)
            throw Error("missing stream string pool service");
        return std::string(s.pool->lookup_string(s.indices->read(in)));
    }
};
class HexString final : public StreamStringCodec {
    std::shared_ptr<const StreamStringCodec> inner_;

public:
    explicit HexString(std::shared_ptr<const StreamStringCodec> inner) : inner_(std::move(inner)) {
        if (!inner_)
            throw Error("missing inner stream string codec");
    }
    StreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::enclosure};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::text_compatible;
    }
    StreamPoolRequirement pool_requirement() const noexcept override {
        return inner_->pool_requirement();
    }
    memory::Vector<std::string> section_dependencies() const override {
        return inner_->section_dependencies();
    }
    void write(std::ostream& out, std::string_view value, const Context& c,
               const StreamStringServices& s) const override {
        std::stringbuf buffer;
        auto remaining = c.max_graph_bytes / 2;
        detail::LimitedOutput bounded(&buffer, remaining);
        std::ostream raw(&bounded);
        inner_->write(raw, value, c, s);
        if (!raw)
            throw Error("hex adapter payload limit exceeded");
        detail::put(out, '"');
        constexpr char digits[] = "0123456789abcdef";
        for (unsigned char b : buffer.view()) {
            detail::put(out, digits[b >> 4]);
            detail::put(out, digits[b & 15]);
        }
        detail::put(out, '"');
    }
    std::string read(std::istream& in, const Context& c,
                     const StreamStringServices& s) const override {
        auto hex = detail::quoted_read(in, c.max_graph_bytes);
        if (hex.size() % 2)
            throw Error("odd hex adapter payload");
        auto digit = [](char b) -> unsigned {
            if (b >= '0' && b <= '9')
                return b - '0';
            if (b >= 'a' && b <= 'f')
                return b - 'a' + 10;
            if (b >= 'A' && b <= 'F')
                return b - 'A' + 10;
            throw Error("invalid hex adapter digit");
        };
        std::string bytes;
        bytes.reserve(hex.size() / 2);
        for (std::size_t i = 0; i < hex.size(); i += 2)
            bytes.push_back(static_cast<char>((digit(hex[i]) << 4) | digit(hex[i + 1])));
        std::istringstream raw(std::move(bytes));
        auto value = inner_->read(raw, c, s);
        if (raw.bad() || raw.fail() || raw.rdbuf()->sgetc() != EOF)
            throw Error("trailing or invalid hex adapter data");
        return value;
    }
};
} // namespace stream_detail
inline std::shared_ptr<const StreamStringCodec> quoted_string() {
    static const auto v = std::make_shared<stream_detail::QuotedString>();
    return v;
}
inline std::shared_ptr<const StreamStringCodec> terminated_string() {
    static const auto v = std::make_shared<stream_detail::TerminatedString>();
    return v;
}
inline std::shared_ptr<const StreamStringCodec>
length_prefixed_string(std::shared_ptr<const StreamIndexCodec> length) {
    return std::make_shared<stream_detail::LengthString>(std::move(length));
}
inline std::shared_ptr<const StreamStringCodec> dictionary_string() {
    static const auto v = std::make_shared<stream_detail::PooledString>();
    return v;
}
inline std::shared_ptr<const StreamStringCodec>
hex_text_string(std::shared_ptr<const StreamStringCodec> inner) {
    return std::make_shared<stream_detail::HexString>(std::move(inner));
}
enum class StreamTokenBoundary { self_delimiting, grammar_separator };
class StreamIntegerCodec {
public:
    virtual ~StreamIntegerCodec() = default;
    virtual StreamRepresentation representation() const noexcept = 0;
    // Legacy extension hook; new components should describe their full contract.
    virtual StreamTokenBoundary boundary() const noexcept {
        return StreamTokenBoundary::self_delimiting;
    }
    virtual StreamBoundary boundary_contract() const noexcept {
        switch (boundary()) {
        case StreamTokenBoundary::self_delimiting:
            return {};
        case StreamTokenBoundary::grammar_separator:
            return {StreamBoundaryKind::grammar_separator};
        }
        return {static_cast<StreamBoundaryKind>(-1)};
    }
    virtual void write(std::ostream&, std::uint64_t, StreamIntegerShape) const = 0;
    virtual std::uint64_t read(std::istream&, StreamIntegerShape) const = 0;
};
namespace stream_detail {
inline std::uint64_t integer_max(StreamIntegerShape shape) {
    if (shape.signedness != StreamSignedness::signed_value &&
        shape.signedness != StreamSignedness::unsigned_value)
        throw Error("invalid stream integer signedness");
    switch (shape.bytes) {
    case 1:
        return UINT8_MAX;
    case 2:
        return UINT16_MAX;
    case 4:
        return UINT32_MAX;
    case 8:
        return UINT64_MAX;
    default:
        throw Error("invalid stream integer width");
    }
}
template <class F> class IntegerCodec final : public StreamIntegerCodec {
    template <class U>
    static void put(std::ostream& out, std::uint64_t bits, StreamSignedness sign) {
        if (sign == StreamSignedness::signed_value)
            F::scalar_write(out, std::bit_cast<std::make_signed_t<U>>(static_cast<U>(bits)));
        else
            F::scalar_write(out, static_cast<U>(bits));
    }
    template <class U> static std::uint64_t get(std::istream& in, StreamSignedness sign) {
        if (sign == StreamSignedness::signed_value)
            return std::bit_cast<U>(F::template scalar_read<std::make_signed_t<U>>(in));
        return F::template scalar_read<U>(in);
    }

public:
    StreamRepresentation representation() const noexcept override {
        return std::same_as<F, Text> ? StreamRepresentation::text_compatible
                                     : StreamRepresentation::binary_only;
    }
    StreamTokenBoundary boundary() const noexcept override {
        return std::same_as<F, Text> ? StreamTokenBoundary::grammar_separator
                                     : StreamTokenBoundary::self_delimiting;
    }
    StreamBoundary boundary_contract() const noexcept override {
        if constexpr (std::same_as<F, Text>)
            return {StreamBoundaryKind::grammar_separator};
        if constexpr (std::same_as<F, Binary>)
            return {StreamBoundaryKind::schema_extent};
        return {StreamBoundaryKind::intrinsic};
    }
    void write(std::ostream& out, std::uint64_t bits, StreamIntegerShape shape) const override {
        if (bits > integer_max(shape))
            throw Error("stream integer width exceeded");
        switch (shape.bytes) {
        case 1:
            put<std::uint8_t>(out, bits, shape.signedness);
            break;
        case 2:
            put<std::uint16_t>(out, bits, shape.signedness);
            break;
        case 4:
            put<std::uint32_t>(out, bits, shape.signedness);
            break;
        case 8:
            put<std::uint64_t>(out, bits, shape.signedness);
            break;
        }
    }
    std::uint64_t read(std::istream& in, StreamIntegerShape shape) const override {
        (void)integer_max(shape);
        switch (shape.bytes) {
        case 1:
            return get<std::uint8_t>(in, shape.signedness);
        case 2:
            return get<std::uint16_t>(in, shape.signedness);
        case 4:
            return get<std::uint32_t>(in, shape.signedness);
        case 8:
            return get<std::uint64_t>(in, shape.signedness);
        }
        throw Error("invalid stream integer width");
    }
};
} // namespace stream_detail
inline std::shared_ptr<const StreamIntegerCodec> decimal_integer() {
    static const auto v = std::make_shared<stream_detail::IntegerCodec<Text>>();
    return v;
}
namespace stream_detail {
class DelimitedDecimalInteger final : public StreamIntegerCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::text_compatible;
    }
    StreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::terminator};
    }
    void write(std::ostream& out, std::uint64_t bits, StreamIntegerShape shape) const override {
        decimal_integer()->write(out, bits, shape);
        detail::put(out, ';');
    }
    std::uint64_t read(std::istream& in, StreamIntegerShape shape) const override {
        auto bits = decimal_integer()->read(in, shape);
        detail::expect(in, ';');
        return bits;
    }
};
} // namespace stream_detail
inline std::shared_ptr<const StreamIntegerCodec> delimited_decimal_integer() {
    static const auto v = std::make_shared<stream_detail::DelimitedDecimalInteger>();
    return v;
}
inline std::shared_ptr<const StreamIntegerCodec> little_endian_integer() {
    static const auto v = std::make_shared<stream_detail::IntegerCodec<Binary>>();
    return v;
}
inline std::shared_ptr<const StreamIntegerCodec> zigzag_integer() {
    static const auto v = std::make_shared<stream_detail::IntegerCodec<Wire>>();
    return v;
}
enum class StreamFieldSkipping { unsupported, supported };
class StreamFieldCodec {
public:
    virtual ~StreamFieldCodec() = default;
    virtual StreamRepresentation representation() const noexcept = 0;
    virtual StreamFieldSkipping skipping() const noexcept = 0;
    // Existing third-party framing components retain their former contract.
    virtual StreamBoundary boundary_contract() const noexcept {
        return {skipping() == StreamFieldSkipping::supported ? StreamBoundaryKind::intrinsic
                                                             : StreamBoundaryKind::delegated};
    }
    virtual void write(std::ostream&, const Context&,
                       const std::function<void(std::ostream&)>&) const = 0;
    virtual void read(std::istream&, const Context&,
                      const std::function<void(std::istream&)>&) const = 0;
    virtual void skip(std::istream&, const Context&) const = 0;
};
namespace stream_detail {
class PositionalField final : public StreamFieldCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::text_compatible;
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::unsupported;
    }
    void write(std::ostream& out, const Context&,
               const std::function<void(std::ostream&)>& value) const override {
        value(out);
    }
    void read(std::istream& in, const Context&,
              const std::function<void(std::istream&)>& value) const override {
        value(in);
    }
    void skip(std::istream&, const Context&) const override {
        throw Error("cannot skip positional stream field");
    }
};
// Frame helpers are semantic-type agnostic. A bounded continuation is allowed
// to observe EOF, but must not fail or leave unused payload bytes.
inline std::string stage_payload(const Context& c,
                                 const std::function<void(std::ostream&)>& value) {
    std::stringbuf buffer;
    auto remaining = c.max_graph_bytes;
    detail::LimitedOutput bounded(&buffer, remaining);
    std::ostream staged(&bounded);
    value(staged);
    if (!staged)
        throw Error("stream payload write budget exceeded");
    return std::move(buffer).str();
}
inline void read_payload(std::istream& in, std::size_t size,
                         const std::function<void(std::istream&)>& value) {
    detail::LimitedInput bounded(in.rdbuf(), size);
    std::istream field(&bounded);
    value(field);
    if (!field || bounded.remaining())
        throw Error("stream payload extent mismatch");
}
inline void skip_payload(std::istream& in, std::size_t n) {
    std::array<char, 4096> scratch{};
    while (n) {
        auto chunk = std::min(n, scratch.size());
        if (!in.read(scratch.data(), static_cast<std::streamsize>(chunk)))
            throw Error("truncated stream payload");
        n -= chunk;
    }
}
class LengthField final : public StreamFieldCodec {
    std::shared_ptr<const StreamIndexCodec> length_;
    std::size_t size(std::istream& in, const Context& c) const {
        auto n = length_->read(in);
        if (n > c.max_graph_bytes)
            throw Error("stream field byte limit exceeded");
        return n;
    }

public:
    explicit LengthField(std::shared_ptr<const StreamIndexCodec> length)
        : length_(std::move(length)) {
        if (!length_)
            throw Error("missing field length codec");
        require_stream_index_boundary(length_->boundary_contract());
    }
    StreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::byte_length_prefix};
    }
    StreamRepresentation representation() const noexcept override {
        return length_->representation();
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::supported;
    }
    void write(std::ostream& out, const Context& c,
               const std::function<void(std::ostream&)>& value) const override {
        auto bytes = stage_payload(c, value);
        length_->write(out, bytes.size());
        detail::literal(out, bytes);
    }
    void read(std::istream& in, const Context& c,
              const std::function<void(std::istream&)>& value) const override {
        read_payload(in, size(in, c), value);
    }
    void skip(std::istream& in, const Context& c) const override {
        skip_payload(in, size(in, c));
    }
};
class FixedField final : public StreamFieldCodec {
    std::size_t bytes_;
    void check(const Context& c) const {
        if (bytes_ > c.max_graph_bytes)
            throw Error("fixed stream payload exceeds byte limit");
    }

public:
    explicit FixedField(std::size_t bytes) : bytes_(bytes) {
        validate_stream_boundary(boundary_contract());
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::text_compatible;
    }
    StreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::fixed_bytes, bytes_};
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::supported;
    }
    void write(std::ostream& out, const Context& c,
               const std::function<void(std::ostream&)>& value) const override {
        check(c);
        auto limit = c;
        limit.max_graph_bytes = bytes_;
        auto bytes = stage_payload(limit, value);
        if (bytes.size() != bytes_)
            throw Error("fixed stream payload extent mismatch");
        detail::literal(out, bytes);
    }
    void read(std::istream& in, const Context& c,
              const std::function<void(std::istream&)>& value) const override {
        check(c);
        read_payload(in, bytes_, value);
    }
    void skip(std::istream& in, const Context& c) const override {
        check(c);
        skip_payload(in, bytes_);
    }
};
class TerminatorField final : public StreamFieldCodec {
    char end_;
    std::optional<char> escape_;
    template <class Consume> void scan(std::istream& in, const Context& c, Consume consume) const {
        std::size_t decoded = 0;
        for (;;) {
            char b = detail::get(in);
            if (b == end_)
                return;
            if (escape_ && b == *escape_) {
                b = detail::get(in);
                if (b != end_ && b != *escape_)
                    throw Error("invalid stream payload escape");
            }
            if (decoded >= c.max_graph_bytes)
                throw Error("stream payload byte limit exceeded");
            ++decoded;
            consume(b);
        }
    }

public:
    TerminatorField(char end, std::optional<char> escape) : end_(end), escape_(escape) {
        if (escape_ && *escape_ == end_)
            throw Error("stream escape equals terminator");
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::binary_only;
    }
    StreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::terminator};
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::supported;
    }
    void write(std::ostream& out, const Context& c,
               const std::function<void(std::ostream&)>& value) const override {
        auto bytes = stage_payload(c, value);
        if (!escape_ && bytes.find(end_) != std::string::npos)
            throw Error("terminator occurs in unescaped stream payload");
        for (char b : bytes) {
            if (escape_ && (b == *escape_ || b == end_))
                detail::put(out, *escape_);
            detail::put(out, b);
        }
        detail::put(out, end_);
    }
    void read(std::istream& in, const Context& c,
              const std::function<void(std::istream&)>& value) const override {
        std::string bytes;
        scan(in, c, [&](char b) { bytes.push_back(b); });
        std::istringstream field(std::move(bytes));
        value(field);
        if (!field || field.rdbuf()->sgetc() != EOF)
            throw Error("unconsumed stream payload");
    }
    void skip(std::istream& in, const Context& c) const override {
        scan(in, c, [](char) {});
    }
};
class QuotedField final : public StreamFieldCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::text_compatible;
    }
    StreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::enclosure};
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::supported;
    }
    void write(std::ostream& out, const Context& c,
               const std::function<void(std::ostream&)>& value) const override {
        detail::quoted_write(out, stage_payload(c, value));
    }
    void read(std::istream& in, const Context& c,
              const std::function<void(std::istream&)>& value) const override {
        std::istringstream field(detail::quoted_read(in, c.max_graph_bytes));
        value(field);
        if (!field || field.rdbuf()->sgetc() != EOF)
            throw Error("unconsumed quoted payload");
    }
    void skip(std::istream& in, const Context& c) const override {
        (void)detail::quoted_read(in, c.max_graph_bytes);
    }
};
inline void require_payload_frame(const std::shared_ptr<const StreamFieldCodec>& frame) {
    if (!frame)
        throw Error("missing stream payload framing");
    require_stream_boundary(frame->boundary_contract(), StreamBoundaryContext::consecutive_values);
    if (frame->skipping() != StreamFieldSkipping::supported)
        throw Error("payload frame requires independent extent");
}
inline void write_framed_value(const StreamFieldCodec& frame, std::ostream& out, const Context& c,
                               const std::function<void(std::ostream&)>& write) {
    unsigned calls = 0;
    frame.write(out, c, [&](std::ostream& payload) {
        if (++calls != 1)
            throw Error("stream frame repeated write continuation");
        write(payload);
        if (!payload)
            throw Error("stream payload write failed");
    });
    if (calls != 1 || !out)
        throw Error("stream frame failed to write value");
}
inline void read_framed_value(const StreamFieldCodec& frame, std::istream& in, const Context& c,
                              const std::function<void(std::istream&)>& read) {
    unsigned calls = 0;
    frame.read(in, c, [&](std::istream& payload) {
        if (++calls != 1)
            throw Error("stream frame repeated read continuation");
        read(payload);
        if (!payload)
            throw Error("stream payload read failed");
    });
    if (calls != 1 || !in)
        throw Error("stream frame failed to read value");
}
class FramedString final : public StreamStringCodec {
    std::shared_ptr<const StreamFieldCodec> frame_;

public:
    explicit FramedString(std::shared_ptr<const StreamFieldCodec> frame)
        : frame_(std::move(frame)) {
        require_payload_frame(frame_);
    }
    // Arbitrary string bytes are not guaranteed to be text, even with a textual prefix.
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::binary_only;
    }
    StreamBoundary boundary_contract() const noexcept override {
        return frame_->boundary_contract();
    }
    void write(std::ostream& out, std::string_view v, const Context& c,
               const StreamStringServices&) const override {
        auto limit = c;
        limit.max_graph_bytes = std::min(c.max_graph_bytes, c.max_string);
        if (v.size() > limit.max_graph_bytes)
            throw Error("stream string limit exceeded");
        write_framed_value(*frame_, out, limit,
                           [&](std::ostream& payload) { detail::literal(payload, v); });
    }
    std::string read(std::istream& in, const Context& c,
                     const StreamStringServices&) const override {
        auto limit = c;
        limit.max_graph_bytes = std::min(c.max_graph_bytes, c.max_string);
        std::string v;
        read_framed_value(*frame_, in, limit, [&](std::istream& payload) {
            for (auto b = payload.rdbuf()->sbumpc(); b != EOF; b = payload.rdbuf()->sbumpc()) {
                if (v.size() >= limit.max_graph_bytes)
                    throw Error("stream string limit exceeded");
                v.push_back(static_cast<char>(b));
            }
        });
        return v;
    }
};
class FramedInteger final : public StreamIntegerCodec {
    std::shared_ptr<const StreamIntegerCodec> inner_;
    std::shared_ptr<const StreamFieldCodec> frame_;
    std::size_t maximum_;
    Context context() const {
        Context c;
        c.max_graph_bytes = maximum_;
        return c;
    }

public:
    FramedInteger(std::shared_ptr<const StreamIntegerCodec> inner,
                  std::shared_ptr<const StreamFieldCodec> frame, std::size_t maximum)
        : inner_(std::move(inner)), frame_(std::move(frame)), maximum_(maximum) {
        require_payload_frame(frame_);
        if (!inner_ || !maximum_)
            throw Error("invalid framed integer configuration");
        validate_stream_boundary(inner_->boundary_contract());
        if (inner_->boundary_contract().kind == StreamBoundaryKind::delegated)
            throw Error("missing inner integer boundary");
    }
    StreamRepresentation representation() const noexcept override {
        return inner_->representation() == StreamRepresentation::text_compatible &&
                       frame_->representation() == StreamRepresentation::text_compatible
                   ? StreamRepresentation::text_compatible
                   : StreamRepresentation::binary_only;
    }
    StreamBoundary boundary_contract() const noexcept override {
        return frame_->boundary_contract();
    }
    void write(std::ostream& out, std::uint64_t bits, StreamIntegerShape shape) const override {
        write_framed_value(*frame_, out, context(),
                           [&](std::ostream& payload) { inner_->write(payload, bits, shape); });
    }
    std::uint64_t read(std::istream& in, StreamIntegerShape shape) const override {
        std::uint64_t result = 0;
        read_framed_value(*frame_, in, context(),
                          [&](std::istream& payload) { result = inner_->read(payload, shape); });
        return result;
    }
};
} // namespace stream_detail
inline std::shared_ptr<const StreamFieldCodec> positional_field() {
    static const auto v = std::make_shared<stream_detail::PositionalField>();
    return v;
}
inline std::shared_ptr<const StreamFieldCodec>
length_framed_field(std::shared_ptr<const StreamIndexCodec> length) {
    return std::make_shared<stream_detail::LengthField>(std::move(length));
}
inline std::shared_ptr<const StreamFieldCodec> fixed_byte_field(std::size_t bytes) {
    return std::make_shared<stream_detail::FixedField>(bytes);
}
inline std::shared_ptr<const StreamFieldCodec> terminator_field(char end) {
    return std::make_shared<stream_detail::TerminatorField>(end, std::nullopt);
}
inline std::shared_ptr<const StreamFieldCodec> escaped_terminator_field(char end, char escape) {
    return std::make_shared<stream_detail::TerminatorField>(end, escape);
}
inline std::shared_ptr<const StreamFieldCodec> quoted_field() {
    static const auto v = std::make_shared<stream_detail::QuotedField>();
    return v;
}
inline std::shared_ptr<const StreamStringCodec>
framed_string(std::shared_ptr<const StreamFieldCodec> frame) {
    return std::make_shared<stream_detail::FramedString>(std::move(frame));
}
inline std::shared_ptr<const StreamIntegerCodec>
framed_integer(std::shared_ptr<const StreamIntegerCodec> inner,
               std::shared_ptr<const StreamFieldCodec> frame,
               std::size_t maximum_encoded_bytes = 4096) {
    return std::make_shared<stream_detail::FramedInteger>(std::move(inner), std::move(frame),
                                                          maximum_encoded_bytes);
}
// Graph table framing is independent of property collection framing. A
// consumer component may provide a different physical order or encoding of
// root-first records. The core still validates identity and reconstructs nodes.
class StreamGraphEnvelopeCodec : public StreamGraphEnvelopeAccess {
public:
    virtual StreamRepresentation representation() const noexcept = 0;
};
namespace stream_detail {
class TableGraphEnvelope final : public StreamGraphEnvelopeCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::binary_only;
    }
    StreamGraphBodyMode body_mode() const noexcept override {
        return StreamGraphBodyMode::streamed;
    }
    void write(std::ostream& out, std::span<const InlineGraphRecord> records, const Format& f,
               const Context& c) const override {
        detail::write_graph_table(out, records, f, c);
    }
    memory::Vector<InlineGraphRecord> read(std::istream& in, const Format& f,
                                           const Context& c) const override {
        return detail::read_graph_table(in, f, c);
    }
    void finish_body(std::istream& in, const Format& f, const Context&) const override {
        f.sequence_item_read(in);
    }
    void finish(std::istream& in, const Format& f, const Context&) const override {
        detail::finish_graph_table(in, f);
    }
};
class FramedGraphEnvelope final : public StreamGraphEnvelopeCodec {
    std::shared_ptr<const StreamIndexCodec> count_;
    std::shared_ptr<const StreamFieldCodec> body_;

public:
    FramedGraphEnvelope(std::shared_ptr<const StreamIndexCodec> count,
                        std::shared_ptr<const StreamFieldCodec> body)
        : count_(std::move(count)), body_(std::move(body)) {
        if (!count_)
            throw Error("missing graph record count codec");
        require_stream_index_boundary(count_->boundary_contract());
        require_payload_frame(body_);
    }
    // Class and identity representations come from the enclosing profile,
    // and record bodies may contain arbitrary bytes.
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::binary_only;
    }
    void write(std::ostream& out, std::span<const InlineGraphRecord> records, const Format& f,
               const Context& c) const override {
        if (records.empty() || records.size() > c.max_collection)
            throw Error("invalid graph record count");
        count_->write(out, records.size());
        for (const auto& record : records) {
            if (c.binary_document)
                c.binary_document->write_class(out, record.reference.name, c);
            else
                detail::graph_string(out, record.reference.name, f, c);
            detail::graph_identity_write(out, record.reference.identity, f, c);
            write_framed_value(*body_, out, c, [&](std::ostream& payload) {
                detail::literal(payload, record.body);
            });
        }
    }
    memory::Vector<InlineGraphRecord> read(std::istream& in, const Format& f,
                                           const Context& c) const override {
        const auto n = count_->read(in);
        if (!n || n > c.max_collection)
            throw Error("invalid graph record count");
        memory::Vector<InlineGraphRecord> records;
        auto remaining = c.max_graph_bytes;
        for (std::size_t i = 0; i < n; ++i) {
            InlineGraphRecord record;
            record.reference.name = c.binary_document ? c.binary_document->read_class(in, c)
                                                      : detail::graph_string(in, f, c);
            record.reference.identity = detail::graph_identity_read(in, f, c);
            for (auto size : {record.reference.name.size(), record.reference.identity.size()}) {
                if (size > remaining)
                    throw Error("graph envelope staging limit exceeded");
                remaining -= size;
            }
            auto limit = c;
            limit.max_graph_bytes = remaining;
            read_framed_value(*body_, in, limit, [&](std::istream& payload) {
                for (auto b = payload.rdbuf()->sbumpc(); b != EOF; b = payload.rdbuf()->sbumpc()) {
                    if (!remaining)
                        throw Error("graph envelope staging limit exceeded");
                    --remaining;
                    record.body.push_back(static_cast<char>(b));
                }
            });
            records.push_back(std::move(record));
        }
        return records;
    }
};
} // namespace stream_detail
inline std::shared_ptr<const StreamGraphEnvelopeCodec> table_graph_envelope() {
    static const auto table = std::make_shared<stream_detail::TableGraphEnvelope>();
    return table;
}
inline std::shared_ptr<const StreamGraphEnvelopeCodec>
framed_graph_envelope(std::shared_ptr<const StreamIndexCodec> count,
                      std::shared_ptr<const StreamFieldCodec> body) {
    return std::make_shared<stream_detail::FramedGraphEnvelope>(std::move(count), std::move(body));
}
struct StreamValueConfiguration {
    std::shared_ptr<const StreamStringCodec> strings;
    std::array<std::shared_ptr<const StreamStringCodec>, 5> roles{};
    std::shared_ptr<const StreamIntegerCodec> integers;
    void bind_string(StreamStringRole role, std::shared_ptr<const StreamStringCodec> codec) {
        auto i = static_cast<std::size_t>(role);
        if (i >= roles.size())
            throw Error("invalid stream string role");
        roles[i] = std::move(codec);
    }
    static StreamValueConfiguration text() {
        return {quoted_string(), {}, decimal_integer()};
    }
    static StreamValueConfiguration packed() {
        return {length_prefixed_string(little_endian_index32()), {}, little_endian_integer()};
    }
    static StreamValueConfiguration wire() {
        return {length_prefixed_string(varuint_index()), {}, zigzag_integer()};
    }
};
enum class StreamPoolAvailability { absent, available };
enum class StreamOpaquePolicy { reject, preserve_compatible };
class CompiledStreamValues {
    std::array<std::shared_ptr<const StreamStringCodec>, 5> strings_;
    std::shared_ptr<const StreamIntegerCodec> integers_;
    bool needs_pool_ = false;
    std::array<memory::Vector<std::string>, 5> dependencies_;

public:
    CompiledStreamValues(const StreamValueConfiguration& c, StreamDocumentKind kind,
                         StreamPoolAvailability pool_available)
        : integers_(c.integers) {
        if (kind != StreamDocumentKind::text && kind != StreamDocumentKind::binary)
            throw Error("invalid stream document kind");
        if (!integers_ || !c.strings)
            throw Error("missing stream value binding");
        require_stream_representation(integers_->representation(), kind);
        const auto boundary_context = kind == StreamDocumentKind::text
                                          ? StreamBoundaryContext::grammar_separated
                                          : StreamBoundaryContext::consecutive_values;
        require_stream_boundary(integers_->boundary_contract(), boundary_context);
        for (std::size_t i = 0; i < strings_.size(); ++i) {
            strings_[i] = c.roles[i] ? c.roles[i] : c.strings;
            require_stream_representation(strings_[i]->representation(), kind);
            auto string_boundary = strings_[i]->boundary_contract();
            require_stream_boundary(string_boundary, boundary_context);
            if (string_boundary.kind == StreamBoundaryKind::schema_extent)
                throw Error("stream string requires an extent not supplied by its semantic API");
            dependencies_[i] = strings_[i]->section_dependencies();
            switch (strings_[i]->pool_requirement()) {
            case StreamPoolRequirement::none:
                break;
            case StreamPoolRequirement::string_pool:
                needs_pool_ = true;
                break;
            default:
                throw Error("invalid stream string pool requirement");
            }
        }
        if (pool_available != StreamPoolAvailability::absent &&
            pool_available != StreamPoolAvailability::available)
            throw Error("invalid stream pool availability");
        if (needs_pool_ && pool_available != StreamPoolAvailability::available)
            throw Error("string codec requires missing dictionary");
    }
    const StreamStringCodec& string(StreamStringRole role) const {
        auto i = static_cast<std::size_t>(role);
        if (i >= strings_.size())
            throw Error("invalid stream string role");
        return *strings_[i];
    }
    const StreamIntegerCodec& integer() const noexcept {
        return *integers_;
    }
    bool needs_pool() const noexcept {
        return needs_pool_;
    }
    const auto& dependencies(StreamStringRole role) const {
        auto i = static_cast<std::size_t>(role);
        if (i >= dependencies_.size())
            throw Error("invalid stream string role");
        return dependencies_[i];
    }
};
class StreamValueSession final : public StreamValueAccess {
    const CompiledStreamValues& values_;
    StreamStringServices services_;
    StreamOpaquePolicy opaque_;

public:
    StreamValueSession(const CompiledStreamValues& values, StreamStringServices services = {},
                       StreamOpaquePolicy opaque = StreamOpaquePolicy::reject)
        : values_(values), services_(services), opaque_(opaque) {
        if (values.needs_pool() && (!services.pool || !services.indices))
            throw Error("missing stream session dictionary services");
    }
    const StreamStringServices& services() const noexcept {
        return services_;
    }
    bool preserves_opaque_values() const noexcept override {
        return opaque_ == StreamOpaquePolicy::preserve_compatible;
    }
    void write_integer(std::ostream& out, std::uint64_t bits,
                       StreamIntegerShape shape) const override {
        if (bits > stream_detail::integer_max(shape))
            throw Error("stream integer width exceeded");
        values_.integer().write(out, bits, shape);
        if (!out)
            throw Error("stream integer write failed");
    }
    std::uint64_t read_integer(std::istream& in, StreamIntegerShape shape) const override {
        auto max = stream_detail::integer_max(shape);
        auto bits = values_.integer().read(in, shape);
        if (bits > max || !in)
            throw Error("invalid stream integer");
        return bits;
    }
    void write_string(std::ostream& out, std::string_view value, const Context& c,
                      StreamStringRole role = StreamStringRole::value) const override {
        if (value.size() > c.max_string)
            throw Error("stream string limit exceeded");
        values_.string(role).write(out, value, c, services_);
        if (!out)
            throw Error("stream string write failed");
    }
    std::string read_string(std::istream& in, const Context& c,
                            StreamStringRole role = StreamStringRole::value) const override {
        auto value = values_.string(role).read(in, c, services_);
        if (value.size() > c.max_string || in.bad() || in.fail())
            throw Error("invalid or excessive stream string");
        return value;
    }
};
} // namespace lo6rs::serialization
