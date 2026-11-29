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
// Identity management is independent of entry encoding, layout, or document kind.
template<class Key, class Hash = std::hash<Key>, class Equal = std::equal_to<Key>>
class StreamDictionary {
    memory::UnorderedMap<Key, std::size_t, Hash, Equal> ids_;
public:
    template<class Lookup> std::optional<std::size_t> find(const Lookup& key) const {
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
    explicit StreamSectionPlan(memory::Vector<StreamSectionSpec> sections) : sections_(std::move(sections)) {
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
                    [&](std::size_t d) { return complete[d]; })) continue;
                complete[i] = true;
                read_.push_back(i);
                progress = true;
            }
            if (!progress) throw Error("cyclic stream section dependencies");
        }
        finalize_.assign(read_.rbegin(), read_.rend());
    }
    const auto& sections() const noexcept { return sections_; }
    const auto& read_order() const noexcept { return read_; }
    const auto& finalization_order() const noexcept { return finalize_; }
};
class StreamIndexCodec {
public:
    virtual ~StreamIndexCodec() = default;
    virtual StreamRepresentation representation() const noexcept = 0;
    virtual void write(std::ostream&, std::size_t) const = 0;
    virtual std::size_t read(std::istream&) const = 0;
};
namespace stream_detail {
enum class IndexMode { fixed32, variable, network32, decimal };
class IndexCodec final : public StreamIndexCodec {
    IndexMode mode_;
public:
    explicit IndexCodec(IndexMode mode) : mode_(mode) {}
    StreamRepresentation representation() const noexcept override {
        return mode_ == IndexMode::decimal ? StreamRepresentation::text_compatible : StreamRepresentation::binary_only;
    }
    void write(std::ostream& out, std::size_t n) const override {
        if (n > UINT32_MAX) throw Error("stream index exceeds 32 bits");
        auto v = static_cast<std::uint32_t>(n);
        switch (mode_) {
        case IndexMode::fixed32: detail::fixed_write(out, v); break;
        case IndexMode::variable: detail::var_write(out, v); break;
        case IndexMode::network32:
            for (unsigned i = 4; i; --i) detail::put(out, static_cast<char>(v >> ((i-1)*8)));
            break;
        case IndexMode::decimal: detail::number_write(out, v); detail::put(out, ';'); break;
        }
    }
    std::size_t read(std::istream& in) const override {
        switch (mode_) {
        case IndexMode::fixed32: return detail::fixed_read<std::uint32_t>(in);
        case IndexMode::variable: return detail::var_read<std::uint32_t>(in);
        case IndexMode::network32: {
            std::uint32_t v = 0;
            for (unsigned i = 0; i < 4; ++i) v = (v << 8) | static_cast<unsigned char>(detail::get(in));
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
    static const std::shared_ptr<const StreamIndexCodec> v = std::make_shared<stream_detail::IndexCodec>(stream_detail::IndexMode::fixed32); return v;
}
inline auto varuint_index() {
    static const std::shared_ptr<const StreamIndexCodec> v = std::make_shared<stream_detail::IndexCodec>(stream_detail::IndexMode::variable); return v;
}
inline auto network_index32() {
    static const std::shared_ptr<const StreamIndexCodec> v = std::make_shared<stream_detail::IndexCodec>(stream_detail::IndexMode::network32); return v;
}
inline auto decimal_index() {
    static const std::shared_ptr<const StreamIndexCodec> v = std::make_shared<stream_detail::IndexCodec>(stream_detail::IndexMode::decimal); return v;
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
        if (i == states_.end()) throw Error("missing stream section state");
        return *i->second;
    }
};
struct StreamStringServices {
    StreamStringPool* pool = nullptr;
    const StreamIndexCodec* indices = nullptr;
    const StreamSectionStates* sections = nullptr;
    StreamSectionState& section(std::string_view name) const {
        if (!sections) throw Error("missing stream section services");
        return sections->at(name);
    }
};
enum class StreamPoolRequirement { none, string_pool };
class StreamStringCodec {
public:
    virtual ~StreamStringCodec() = default;
    virtual StreamRepresentation representation() const noexcept = 0;
    virtual StreamPoolRequirement pool_requirement() const noexcept { return StreamPoolRequirement::none; }
    // Custom sections consulted by this representation, independent of the
    // document's physical ordering. These become dependencies of the caller.
    virtual memory::Vector<std::string> section_dependencies() const { return {}; }
    virtual void write(std::ostream&, std::string_view, const Context&, const StreamStringServices&) const = 0;
    virtual std::string read(std::istream&, const Context&, const StreamStringServices&) const = 0;
};
namespace stream_detail {
class QuotedString final : public StreamStringCodec {
public:
    StreamRepresentation representation() const noexcept override { return StreamRepresentation::text_compatible; }
    void write(std::ostream& out, std::string_view value, const Context&, const StreamStringServices&) const override { detail::quoted_write(out, value); }
    std::string read(std::istream& in, const Context& c, const StreamStringServices&) const override { return detail::quoted_read(in, c.max_string); }
};
class TerminatedString final : public StreamStringCodec {
public:
    StreamRepresentation representation() const noexcept override { return StreamRepresentation::binary_only; }
    void write(std::ostream& out, std::string_view value, const Context&, const StreamStringServices&) const override {
        if (value.find('\0') != std::string_view::npos) throw Error("embedded NUL in terminated string");
        detail::literal(out, value); detail::put(out, 0);
    }
    std::string read(std::istream& in, const Context& c, const StreamStringServices&) const override {
        std::string result;
        for (;;) {
            auto ch = detail::get(in);
            if (!ch) return result;
            if (result.size() >= c.max_string) throw Error("stream string limit exceeded");
            result.push_back(ch);
        }
    }
};
class LengthString final : public StreamStringCodec {
    std::shared_ptr<const StreamIndexCodec> length_;
public:
    explicit LengthString(std::shared_ptr<const StreamIndexCodec> length) : length_(std::move(length)) {
        if (!length_ || length_->representation() != StreamRepresentation::binary_only)
            throw Error("length-prefixed raw string requires binary index framing");
    }
    StreamRepresentation representation() const noexcept override { return StreamRepresentation::binary_only; }
    void write(std::ostream& out, std::string_view value, const Context&, const StreamStringServices&) const override {
        length_->write(out, value.size()); detail::literal(out, value);
    }
    std::string read(std::istream& in, const Context& c, const StreamStringServices&) const override {
        return detail::sized_string_read(in, length_->read(in), c.max_string, std::string{});
    }
};
class PooledString final : public StreamStringCodec {
public:
    // The selected index representation supplies the actual byte domain.
    // The current pool layout is binary-only, independently of index notation.
    StreamRepresentation representation() const noexcept override { return StreamRepresentation::binary_only; }
    StreamPoolRequirement pool_requirement() const noexcept override { return StreamPoolRequirement::string_pool; }
    void write(std::ostream& out, std::string_view value, const Context& c, const StreamStringServices& s) const override {
        if (!s.pool || !s.indices) throw Error("missing stream string pool service");
        s.indices->write(out, s.pool->intern_string(value, c));
    }
    std::string read(std::istream& in, const Context&, const StreamStringServices& s) const override {
        if (!s.pool || !s.indices) throw Error("missing stream string pool service");
        return std::string(s.pool->lookup_string(s.indices->read(in)));
    }
};
class HexString final : public StreamStringCodec {
    std::shared_ptr<const StreamStringCodec> inner_;
public:
    explicit HexString(std::shared_ptr<const StreamStringCodec> inner) : inner_(std::move(inner)) {
        if (!inner_) throw Error("missing inner stream string codec");
    }
    StreamRepresentation representation() const noexcept override { return StreamRepresentation::text_compatible; }
    StreamPoolRequirement pool_requirement() const noexcept override { return inner_->pool_requirement(); }
    memory::Vector<std::string> section_dependencies() const override { return inner_->section_dependencies(); }
    void write(std::ostream& out, std::string_view value, const Context& c, const StreamStringServices& s) const override {
        std::stringbuf buffer;
        auto remaining = c.max_graph_bytes / 2;
        detail::LimitedOutput bounded(&buffer, remaining);
        std::ostream raw(&bounded);
        inner_->write(raw, value, c, s);
        if (!raw) throw Error("hex adapter payload limit exceeded");
        detail::put(out, '"');
        constexpr char digits[] = "0123456789abcdef";
        for (unsigned char b : buffer.view()) { detail::put(out, digits[b >> 4]); detail::put(out, digits[b & 15]); }
        detail::put(out, '"');
    }
    std::string read(std::istream& in, const Context& c, const StreamStringServices& s) const override {
        auto hex = detail::quoted_read(in, c.max_graph_bytes);
        if (hex.size() % 2) throw Error("odd hex adapter payload");
        auto digit = [](char b) -> unsigned {
            if (b >= '0' && b <= '9') return b - '0';
            if (b >= 'a' && b <= 'f') return b - 'a' + 10;
            if (b >= 'A' && b <= 'F') return b - 'A' + 10;
            throw Error("invalid hex adapter digit");
        };
        std::string bytes;
        bytes.reserve(hex.size()/2);
        for (std::size_t i = 0; i < hex.size(); i += 2) bytes.push_back(static_cast<char>((digit(hex[i]) << 4) | digit(hex[i+1])));
        std::istringstream raw(std::move(bytes));
        auto value = inner_->read(raw, c, s);
        if (raw.bad() || raw.fail() || raw.rdbuf()->sgetc() != EOF) throw Error("trailing or invalid hex adapter data");
        return value;
    }
};
} // namespace stream_detail
inline std::shared_ptr<const StreamStringCodec> quoted_string() {
    static const auto v = std::make_shared<stream_detail::QuotedString>(); return v;
}
inline std::shared_ptr<const StreamStringCodec> terminated_string() {
    static const auto v = std::make_shared<stream_detail::TerminatedString>(); return v;
}
inline std::shared_ptr<const StreamStringCodec> length_prefixed_string(std::shared_ptr<const StreamIndexCodec> length) {
    return std::make_shared<stream_detail::LengthString>(std::move(length));
}
inline std::shared_ptr<const StreamStringCodec> dictionary_string() {
    static const auto v = std::make_shared<stream_detail::PooledString>(); return v;
}
inline std::shared_ptr<const StreamStringCodec> hex_text_string(std::shared_ptr<const StreamStringCodec> inner) {
    return std::make_shared<stream_detail::HexString>(std::move(inner));
}
enum class StreamTokenBoundary { self_delimiting, grammar_separator };
class StreamIntegerCodec {
public:
    virtual ~StreamIntegerCodec() = default;
    virtual StreamRepresentation representation() const noexcept = 0;
    virtual StreamTokenBoundary boundary() const noexcept { return StreamTokenBoundary::self_delimiting; }
    virtual void write(std::ostream&, std::uint64_t, StreamIntegerShape) const = 0;
    virtual std::uint64_t read(std::istream&, StreamIntegerShape) const = 0;
};
namespace stream_detail {
inline std::uint64_t integer_max(StreamIntegerShape shape) {
    if (shape.signedness != StreamSignedness::signed_value && shape.signedness != StreamSignedness::unsigned_value)
        throw Error("invalid stream integer signedness");
    switch (shape.bytes) {
    case 1: return UINT8_MAX;
    case 2: return UINT16_MAX;
    case 4: return UINT32_MAX;
    case 8: return UINT64_MAX;
    default: throw Error("invalid stream integer width");
    }
}
template<class F> class IntegerCodec final : public StreamIntegerCodec {
    template<class U> static void put(std::ostream& out, std::uint64_t bits, StreamSignedness sign) {
        if (sign == StreamSignedness::signed_value)
            F::scalar_write(out, std::bit_cast<std::make_signed_t<U>>(static_cast<U>(bits)));
        else F::scalar_write(out, static_cast<U>(bits));
    }
    template<class U> static std::uint64_t get(std::istream& in, StreamSignedness sign) {
        if (sign == StreamSignedness::signed_value)
            return std::bit_cast<U>(F::template scalar_read<std::make_signed_t<U>>(in));
        return F::template scalar_read<U>(in);
    }
public:
    StreamRepresentation representation() const noexcept override {
        return std::same_as<F, Text> ? StreamRepresentation::text_compatible : StreamRepresentation::binary_only;
    }
    StreamTokenBoundary boundary() const noexcept override {
        return std::same_as<F, Text> ? StreamTokenBoundary::grammar_separator : StreamTokenBoundary::self_delimiting;
    }
    void write(std::ostream& out, std::uint64_t bits, StreamIntegerShape shape) const override {
        if (bits > integer_max(shape)) throw Error("stream integer width exceeded");
        switch (shape.bytes) {
        case 1: put<std::uint8_t>(out, bits, shape.signedness); break;
        case 2: put<std::uint16_t>(out, bits, shape.signedness); break;
        case 4: put<std::uint32_t>(out, bits, shape.signedness); break;
        case 8: put<std::uint64_t>(out, bits, shape.signedness); break;
        }
    }
    std::uint64_t read(std::istream& in, StreamIntegerShape shape) const override {
        (void)integer_max(shape);
        switch (shape.bytes) {
        case 1: return get<std::uint8_t>(in, shape.signedness);
        case 2: return get<std::uint16_t>(in, shape.signedness);
        case 4: return get<std::uint32_t>(in, shape.signedness);
        case 8: return get<std::uint64_t>(in, shape.signedness);
        }
        throw Error("invalid stream integer width");
    }
};
} // namespace stream_detail
inline std::shared_ptr<const StreamIntegerCodec> decimal_integer() {
    static const auto v = std::make_shared<stream_detail::IntegerCodec<Text>>(); return v;
}
namespace stream_detail {
class DelimitedDecimalInteger final : public StreamIntegerCodec {
public:
    StreamRepresentation representation() const noexcept override { return StreamRepresentation::text_compatible; }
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
    static const auto v = std::make_shared<stream_detail::DelimitedDecimalInteger>(); return v;
}
inline std::shared_ptr<const StreamIntegerCodec> little_endian_integer() {
    static const auto v = std::make_shared<stream_detail::IntegerCodec<Binary>>(); return v;
}
inline std::shared_ptr<const StreamIntegerCodec> zigzag_integer() {
    static const auto v = std::make_shared<stream_detail::IntegerCodec<Wire>>(); return v;
}
enum class StreamFieldSkipping { unsupported, supported };
class StreamFieldCodec {
public:
    virtual ~StreamFieldCodec() = default;
    virtual StreamRepresentation representation() const noexcept = 0;
    virtual StreamFieldSkipping skipping() const noexcept = 0;
    virtual void write(std::ostream&, const Context&, const std::function<void(std::ostream&)>&) const = 0;
    virtual void read(std::istream&, const Context&, const std::function<void(std::istream&)>&) const = 0;
    virtual void skip(std::istream&, const Context&) const = 0;
};
namespace stream_detail {
class PositionalField final : public StreamFieldCodec {
public:
    StreamRepresentation representation() const noexcept override { return StreamRepresentation::text_compatible; }
    StreamFieldSkipping skipping() const noexcept override { return StreamFieldSkipping::unsupported; }
    void write(std::ostream& out, const Context&, const std::function<void(std::ostream&)>& value) const override { value(out); }
    void read(std::istream& in, const Context&, const std::function<void(std::istream&)>& value) const override { value(in); }
    void skip(std::istream&, const Context&) const override { throw Error("cannot skip positional stream field"); }
};
class LengthField final : public StreamFieldCodec {
    std::shared_ptr<const StreamIndexCodec> length_;
    std::size_t size(std::istream& in, const Context& c) const {
        auto n = length_->read(in);
        if (n > c.max_graph_bytes) throw Error("stream field byte limit exceeded");
        return n;
    }
public:
    explicit LengthField(std::shared_ptr<const StreamIndexCodec> length) : length_(std::move(length)) {
        if (!length_) throw Error("missing field length codec");
    }
    StreamRepresentation representation() const noexcept override { return length_->representation(); }
    StreamFieldSkipping skipping() const noexcept override { return StreamFieldSkipping::supported; }
    void write(std::ostream& out, const Context& c, const std::function<void(std::ostream&)>& value) const override {
        std::stringbuf buffer;
        auto remaining = c.max_graph_bytes;
        detail::LimitedOutput bounded(&buffer, remaining);
        std::ostream staged(&bounded);
        value(staged);
        if (!staged) throw Error("stream field write budget exceeded");
        auto bytes = std::move(buffer).str();
        length_->write(out, bytes.size());
        detail::literal(out, bytes);
    }
    void read(std::istream& in, const Context& c, const std::function<void(std::istream&)>& value) const override {
        auto n = size(in, c);
        detail::LimitedInput bounded(in.rdbuf(), n);
        std::istream field(&bounded);
        value(field);
        if (!field || bounded.remaining()) throw Error("stream field length mismatch");
    }
    void skip(std::istream& in, const Context& c) const override {
        auto n = size(in, c);
        std::array<char, 4096> scratch{};
        while (n) {
            auto chunk = std::min(n, scratch.size());
            if (!in.read(scratch.data(), static_cast<std::streamsize>(chunk))) throw Error("truncated stream field");
            n -= chunk;
        }
    }
};
} // namespace stream_detail
inline std::shared_ptr<const StreamFieldCodec> positional_field() {
    static const auto v = std::make_shared<stream_detail::PositionalField>(); return v;
}
inline std::shared_ptr<const StreamFieldCodec> length_framed_field(std::shared_ptr<const StreamIndexCodec> length) {
    return std::make_shared<stream_detail::LengthField>(std::move(length));
}
struct StreamValueConfiguration {
    std::shared_ptr<const StreamStringCodec> strings;
    std::array<std::shared_ptr<const StreamStringCodec>, 5> roles{};
    std::shared_ptr<const StreamIntegerCodec> integers;
    void bind_string(StreamStringRole role, std::shared_ptr<const StreamStringCodec> codec) {
        auto i = static_cast<std::size_t>(role);
        if (i >= roles.size()) throw Error("invalid stream string role");
        roles[i] = std::move(codec);
    }
    static StreamValueConfiguration text() { return {quoted_string(), {}, decimal_integer()}; }
    static StreamValueConfiguration packed() { return {length_prefixed_string(little_endian_index32()), {}, little_endian_integer()}; }
    static StreamValueConfiguration wire() { return {length_prefixed_string(varuint_index()), {}, zigzag_integer()}; }
};
enum class StreamPoolAvailability { absent, available };
enum class StreamOpaquePolicy { reject, preserve_compatible };
class CompiledStreamValues {
    std::array<std::shared_ptr<const StreamStringCodec>, 5> strings_;
    std::shared_ptr<const StreamIntegerCodec> integers_;
    bool needs_pool_ = false;
    std::array<memory::Vector<std::string>, 5> dependencies_;
public:
    CompiledStreamValues(const StreamValueConfiguration& c, StreamDocumentKind kind, StreamPoolAvailability pool_available)
        : integers_(c.integers) {
        if (kind != StreamDocumentKind::text && kind != StreamDocumentKind::binary) throw Error("invalid stream document kind");
        if (!integers_ || !c.strings) throw Error("missing stream value binding");
        require_stream_representation(integers_->representation(), kind);
        auto boundary = integers_->boundary();
        if (boundary != StreamTokenBoundary::self_delimiting && boundary != StreamTokenBoundary::grammar_separator)
            throw Error("invalid stream integer boundary");
        if (kind == StreamDocumentKind::binary && boundary == StreamTokenBoundary::grammar_separator)
            throw Error("stream integer codec requires a grammar separator");
        for (std::size_t i = 0; i < strings_.size(); ++i) {
            strings_[i] = c.roles[i] ? c.roles[i] : c.strings;
            require_stream_representation(strings_[i]->representation(), kind);
            dependencies_[i] = strings_[i]->section_dependencies();
            switch (strings_[i]->pool_requirement()) {
            case StreamPoolRequirement::none: break;
            case StreamPoolRequirement::string_pool: needs_pool_ = true; break;
            default: throw Error("invalid stream string pool requirement");
            }
        }
        if (pool_available != StreamPoolAvailability::absent && pool_available != StreamPoolAvailability::available)
            throw Error("invalid stream pool availability");
        if (needs_pool_ && pool_available != StreamPoolAvailability::available) throw Error("string codec requires missing dictionary");
    }
    const StreamStringCodec& string(StreamStringRole role) const {
        auto i = static_cast<std::size_t>(role);
        if (i >= strings_.size()) throw Error("invalid stream string role");
        return *strings_[i];
    }
    const StreamIntegerCodec& integer() const noexcept { return *integers_; }
    bool needs_pool() const noexcept { return needs_pool_; }
    const auto& dependencies(StreamStringRole role) const {
        auto i = static_cast<std::size_t>(role);
        if (i >= dependencies_.size()) throw Error("invalid stream string role");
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
        if (values.needs_pool() && (!services.pool || !services.indices)) throw Error("missing stream session dictionary services");
    }
    const StreamStringServices& services() const noexcept { return services_; }
    bool preserves_opaque_values() const noexcept override { return opaque_ == StreamOpaquePolicy::preserve_compatible; }
    void write_integer(std::ostream& out, std::uint64_t bits, StreamIntegerShape shape) const override {
        if (bits > stream_detail::integer_max(shape)) throw Error("stream integer width exceeded");
        values_.integer().write(out, bits, shape);
        if (!out) throw Error("stream integer write failed");
    }
    std::uint64_t read_integer(std::istream& in, StreamIntegerShape shape) const override {
        auto max = stream_detail::integer_max(shape);
        auto bits = values_.integer().read(in, shape);
        if (bits > max || !in) throw Error("invalid stream integer");
        return bits;
    }
    void write_string(std::ostream& out, std::string_view value, const Context& c, StreamStringRole role = StreamStringRole::value) const override {
        if (value.size() > c.max_string) throw Error("stream string limit exceeded");
        values_.string(role).write(out, value, c, services_);
        if (!out) throw Error("stream string write failed");
    }
    std::string read_string(std::istream& in, const Context& c, StreamStringRole role = StreamStringRole::value) const override {
        auto value = values_.string(role).read(in, c, services_);
        if (value.size() > c.max_string || in.bad() || in.fail()) throw Error("invalid or excessive stream string");
        return value;
    }
};
} // namespace lo6rs::serialization
