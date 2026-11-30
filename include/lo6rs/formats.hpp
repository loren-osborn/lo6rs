/** @file
 * @brief Value codecs and composable physical stream-format building blocks.
 *
 * Formats own physical representation policy; reflection and reconstruction
 * contracts remain independent of a particular byte or text layout.
 */
#pragma once
#include <lo6rs/memory.hpp>
#include <lo6rs/unknown_definitions.hpp>
#include <algorithm>
#include <any>
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <istream>
#include <functional>
#include <limits>
#include <locale>
#include <ostream>
#include <sstream>
#include <span>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <typeindex>
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace lo6rs {
class CClassInfo;
class CListBase;
class CType;
class CProperty;
class CObject;
class RuntimeValue;
} // namespace lo6rs
namespace lo6rs::serialization {
class ObjectGraph;
namespace detail {
class UnknownPopulationBuilder;
}
struct Error : std::runtime_error {
    using std::runtime_error::runtime_error;
};
enum class UnknownFieldPolicy { reject, ignore, preserve, delegate };
enum class UnknownClassPolicy { reject, preserve };
// Explicitly select the identity representation independently of resource names.
enum class ObjectIdentityEncoding { sequential, address32, format_defined };
// A lossless token tree for an opaque value within a named-field format.
// Structural delimiters are represented explicitly; leaf spellings are kept
// verbatim rather than guessed to be a particular native type.
struct GenericValue {
    enum class Kind { value, fragment, quoted, object, sequence, group };
    Kind kind = Kind::value;
    memory::String spelling;
    memory::Vector<GenericValue> children;
    bool operator==(const GenericValue&) const = default;
    void render_into(std::string& out) const {
        char open = 0, close = 0;
        switch (kind) {
        case Kind::object:
            open = '{';
            close = '}';
            break;
        case Kind::sequence:
            open = '[';
            close = ']';
            break;
        case Kind::group:
            open = '(';
            close = ')';
            break;
        default:
            break;
        }
        if (open)
            out += open;
        out += spelling;
        for (auto& child : children)
            child.render_into(out);
        if (close)
            out += close;
    }
    std::string render() const {
        std::string out;
        render_into(out);
        return out;
    }
};
struct FieldHeader {
    std::string key;
    std::string spelling;
};
struct GenericProperty {
    memory::String key;
    GenericValue value;
    memory::String header_spelling{};
    GenericProperty() = default;
    GenericProperty(std::string_view k, GenericValue v, std::string_view header = {})
        : key(k), value(std::move(v)), header_spelling(header) {}
    // Immutable typed interpretation of the current bytes, if promoted.
    std::shared_ptr<const RuntimeValue> promoted;
    bool operator==(const GenericProperty& other) const {
        return key == other.key && value == other.value && header_spelling == other.header_spelling;
    }
};
struct FieldLayout {
    memory::String prefix, header;
    FieldLayout() = default;
    FieldLayout(std::string_view p, std::string_view h) : prefix(p), header(h) {}
};
struct ObjectLayout {
    memory::UnorderedMap<memory::String, FieldLayout, memory::StringHash, std::equal_to<>> fields;
    memory::String closing;
};
// Owned, immutable document evidence for opaque values whose byte representation
// depends on file-local mappings. Format-specific code validates and replays it.
struct OpaqueStreamProvenance {
    virtual ~OpaqueStreamProvenance() = default;
};
struct GenericData : memory::Allocated {
    memory::String format;
    std::optional<memory::String> unknown_class_name;
    memory::Vector<GenericProperty> properties;
    memory::Vector<memory::String> schema, order;
    // Non-owning program-lifetime descriptor of the inferred placeholder base.
    const CClassInfo* unknown_base = nullptr;
    std::optional<ObjectLayout> layout;
    // Consumer-defined physical schema/dictionary identity for opaque bytes.
    std::optional<memory::String> opaque_context;
    // Opaque graph values may refer to document-local identities.
    bool graph_identity_context = false;
    std::shared_ptr<const OpaqueStreamProvenance> stream_provenance;
    // Immutable evidence from the graph or tree read; independent values stay above.
    std::shared_ptr<const CUnknownPropertySet> unknown_definitions;
    std::shared_ptr<const CUnknownClass> unknown_class;
};
struct Format;
struct InlineGraphReference {
    std::string name, identity;
};
struct InlineGraphRecord {
    InlineGraphReference reference;
    std::string body;
};
// Borrowed schema information, valid only during a synchronous codec call.
struct SerializationFieldContext {
    const CClassInfo* owner{};
    const CProperty* property{};
    const CType* type{};
    std::string_view name{};
    std::size_t sequence_depth{};
};
// A small configurable textual token vocabulary. Both enclosure pairs are
// reserved by the lexer; the grammar assigns their semantic roles. Numeric
// tokens already terminate at either closing delimiter or separator.
struct TextSyntax {
    char object_open = '{', object_close = '}';
    char collection_open = '[', collection_close = ']';
    char assignment = '=', separator = ';';
    std::string indentation = "    ";
    bool native_grammar() const noexcept {
        return object_open == '{' && object_close == '}' && collection_open == '[' &&
               collection_close == ']' && assignment == '=' && separator == ';';
    }
    void validate() const {
        const bool native_pairs = object_open == '{' && object_close == '}' &&
                                  collection_open == '[' && collection_close == ']';
        const bool exchanged_pairs = object_open == '[' && object_close == ']' &&
                                     collection_open == '{' && collection_close == '}';
        if ((!native_pairs && !exchanged_pairs) || (assignment != '=' && assignment != ':') ||
            (separator != ';' && separator != ',') || indentation.size() > 32 ||
            indentation.find_first_not_of(" \t") != std::string::npos)
            throw Error("invalid text syntax");
    }
};
struct Context;
// A synchronous document session supplies representation choices to the existing
// Binary codecs. No thread-local state or additional native codec instantiations.
enum class BinaryIntegerEncoding { fixed_little_endian, zigzag_varuint };
enum class StreamStringRole { value, class_name, schema, enum_name, resource_name };
using BinaryStringRole = StreamStringRole; // compatibility spelling
// Semantic integer storage, independent of the selected physical encoding.
enum class StreamSignedness { unsigned_value, signed_value };
struct StreamIntegerShape {
    unsigned bytes;
    StreamSignedness signedness;
};
class StreamValueAccess {
public:
    virtual ~StreamValueAccess() = default;
    virtual void write_integer(std::ostream&, std::uint64_t, StreamIntegerShape) const = 0;
    virtual std::uint64_t read_integer(std::istream&, StreamIntegerShape) const = 0;
    virtual void write_string(std::ostream&, std::string_view, const Context&,
                              StreamStringRole = StreamStringRole::value) const = 0;
    virtual std::string read_string(std::istream&, const Context&,
                                    StreamStringRole = StreamStringRole::value) const = 0;
    virtual bool preserves_opaque_values() const noexcept = 0;
};
// Property collection structure is distinct from graph table cardinality.
// Nullopt means the reader must probe the configured end boundary.
class StreamCollectionAccess {
public:
    virtual ~StreamCollectionAccess() = default;
    virtual void begin_write(std::ostream&, std::size_t, const Context&) const = 0;
    virtual void item_begin_write(std::ostream&, const Context&, std::size_t) const = 0;
    virtual void item_end_write(std::ostream&, const Context&) const = 0;
    virtual void end_write(std::ostream&, const Context&) const = 0;
    virtual std::optional<std::size_t> begin_read(std::istream&, const Context&) const = 0;
    virtual bool has_item(std::istream&, const Context&) const = 0;
    virtual void item_begin_read(std::istream&, const Context&, std::size_t) const = 0;
    virtual void item_end_read(std::istream&, const Context&) const = 0;
    virtual void end_read(std::istream&, const Context&) const = 0;
};
// A physical graph envelope operates on staged records, never on native
// application objects. The shared graph engine owns discovery and identity.
enum class StreamGraphBodyMode { streamed, staged };
class StreamGraphEnvelopeAccess {
public:
    virtual ~StreamGraphEnvelopeAccess() = default;
    virtual StreamGraphBodyMode body_mode() const noexcept {
        return StreamGraphBodyMode::staged;
    }
    // Streamed envelopes return only record headers, leaving the stream at
    // the first body. The engine invokes these boundaries after decoding.
    virtual void finish_body(std::istream&, const Format&, const Context&) const {
        throw Error("missing streamed graph body boundary");
    }
    virtual void finish(std::istream&, const Format&, const Context&) const {
        throw Error("missing streamed graph end boundary");
    }
    virtual void write(std::ostream&, std::span<const InlineGraphRecord>, const Format&,
                       const Context&) const = 0;
    virtual memory::Vector<InlineGraphRecord> read(std::istream&, const Format&,
                                                   const Context&) const = 0;
};
class BinaryDocumentSession {
public:
    virtual ~BinaryDocumentSession() = default;
    virtual BinaryIntegerEncoding integer_encoding() const noexcept = 0;
    virtual void write_count(std::ostream&, std::size_t) = 0;
    virtual std::size_t read_count(std::istream&) = 0;
    virtual void write_reference(std::ostream&, std::string_view, const Context&) = 0;
    virtual std::string read_reference(std::istream&, const Context&) = 0;
    virtual bool requires_document_end() const noexcept = 0;
    virtual void write_string(std::ostream&, std::string_view, const Context&,
                              BinaryStringRole = BinaryStringRole::value) = 0;
    virtual std::string read_string(std::istream&, const Context&,
                                    BinaryStringRole = BinaryStringRole::value) = 0;
    virtual void write_class(std::ostream&, std::string_view, const Context&) = 0;
    virtual std::string read_class(std::istream&, const Context&) = 0;
    virtual void register_object(const CClassInfo&, const Context&) = 0;
    virtual const memory::Vector<std::string>* read_order(const CClassInfo&, const Context&) = 0;
    virtual void write_payload(std::ostream&, const Context&,
                               const std::function<void(std::ostream&)>&) = 0;
    virtual void read_payload(std::istream&, const Context&,
                              const std::function<void(std::istream&)>&) = 0;
    virtual void skip_payload(std::istream&, const Context&) = 0;
    // Default implementations retain the fail-closed behavior for existing
    // consumer sessions; only proven document profiles opt into recovery.
    virtual std::shared_ptr<const OpaqueStreamProvenance> opaque_provenance() const {
        return {};
    }
    virtual std::string_view opaque_format_id() const noexcept {
        return {};
    }
    virtual bool accepts_opaque(const GenericData&) const noexcept {
        return false;
    }
    virtual GenericValue capture_opaque(std::istream&, const Context&) {
        throw Error("binary opaque payload recovery is unavailable");
    }
    virtual const memory::Vector<std::string>* write_order(const CObject&, const Context&) {
        return nullptr;
    }
};
struct Context {
    std::size_t max_string = 1u << 20;
    std::size_t max_collection = 1u << 20;
    std::size_t max_depth = 128;
    memory::UnorderedMap<const CClassInfo*, std::string> profiles;
    memory::UnorderedMap<const CObject*, std::string> object_ids;
    memory::UnorderedMap<std::string, CObject*> objects;
    memory::UnorderedMap<std::string, const CObject*> const_objects;
    std::function<std::string(const CObject&)> discover_object;
    std::function<bool(const CClassInfo&)> allow_graph_class;
    std::function<bool(std::string_view, const CClassInfo&)> allow_unknown_graph_class;
    const CClassInfo* unknown_root_base = nullptr;
    std::function<const CClassInfo*(std::string_view)> unknown_base_for;
    std::function<CObject*(std::string_view, const CClassInfo&)> resolve_object;
    std::size_t max_graph_bytes = 64u << 20;
    UnknownFieldPolicy unknown_fields = UnknownFieldPolicy::reject;
    UnknownFieldPolicy unknown_fallback = UnknownFieldPolicy::reject;
    UnknownClassPolicy unknown_classes = UnknownClassPolicy::reject;
    ObjectIdentityEncoding object_identity = ObjectIdentityEncoding::sequential;
    // Internal graph-writing constraint; nested codecs inherit it.
    bool require_original_graph_for_opaque = false;
    // Trusted application hook for a missing serialized class name on graph or tree read.
    // Register definitions explicitly; the reader repeats ordinary lookup afterward.
    std::function<void(std::string_view, const Format&)> load_graph_class;
    // Optional trusted policy, highest-priority candidate first. Only formats
    // with complete-value and equivalence capabilities participate; no default guesses.
    std::function<memory::Vector<std::shared_ptr<const CType>>(
        const CUnknownPropertySet&, const CUnknownProperty&, const Format&)>
        unknown_property_candidates;
    bool promote_unknown_properties = false;
    // A trusted, read-scoped consumer supplies original metadata values from
    // its own physical schema/metadata placement, once per inferred definition.
    // Null property denotes the unresolved class itself.
    std::function<memory::Vector<SerializedMetadata>(const CUnknownPropertySet&,
                                                     const CUnknownProperty*, const Format&)>
        capture_unknown_metadata;
    // Internal read transaction: defer population finalization to the outer
    // direct object, tree or graph reader, not temporary embedded values.
    bool defer_unknown_population = false;
    // Internal tree traversal callbacks; installed only by write_tree/read_tree.
    std::function<void(std::ostream&, const CObject*, const Context&, const CClassInfo*)>
        write_tree_object;
    std::function<std::shared_ptr<CObject>(std::istream&, const CClassInfo&, const Context&, bool)>
        read_tree_object;
    std::function<void(std::istream&, CObject&, const Context&)> read_tree_value;
    // Internal inline graph traversal callbacks.
    std::function<void(std::ostream&, const CObject*, const Context&)> write_graph_reference;
    std::function<std::string(std::istream&, const Context&)> read_graph_reference;
    std::function<void(std::ostream&, const CObject&, const Context&)> write_graph_value;
    std::function<void(std::istream&, CObject&, const Context&)> read_graph_value;
    std::function<void(std::ostream&, const InlineGraphReference&, std::string_view, bool,
                       const Context&)>
        write_opaque_graph_reference;
    SerializationFieldContext field{};
    // Per bulk value budget, independent of ordinary sequence limits.
    std::size_t max_blob_bytes = 16u << 20;
    // Optional consumer-owned document state. Use a shared handle for state
    // that must survive nested Context copies; the core never interprets it.
    std::any format_state;
    // Explicit migration of pre-canonical-name asset references. Class and
    // enum naming domains are unaffected. Never guess the old domain.
    bool legacy_resource_name_domain = false;
    // Borrowed for the duration of a configured binary document operation.
    BinaryDocumentSession* binary_document = nullptr;
    const StreamValueAccess* stream_values = nullptr; // synchronous borrowed document session
    const StreamCollectionAccess* stream_collections = nullptr; // synchronous property grammar
    const StreamGraphEnvelopeAccess* stream_graph_envelope =
        nullptr;                                    // synchronous document grammar
    const TextSyntax* stream_text_syntax = nullptr; // synchronous lexical vocabulary

    Context nested() const {
        if (max_depth < 2)
            throw Error("serialization depth limit exceeded");
        auto child = *this;
        --child.max_depth;
        return child;
    }
    Context sequence_element() const {
        auto child = nested();
        ++child.field.sequence_depth;
        return child;
    }
    void select(const CClassInfo&, std::string);
    void bind(std::string id, CObject& obj) {
        if (id.empty() || objects.contains(id) || const_objects.contains(id) ||
            object_ids.contains(&obj))
            throw Error("duplicate or empty object identity");
        objects.emplace(id, &obj);
        object_ids.emplace(&obj, std::move(id));
    }
    void bind(std::string id, const CObject& obj) {
        if (id.empty() || objects.contains(id) || const_objects.contains(id) ||
            object_ids.contains(&obj))
            throw Error("duplicate or empty object identity");
        const_objects.emplace(id, &obj);
        object_ids.emplace(&obj, std::move(id));
    }
};
namespace detail {
inline void put(std::ostream& s, char c) {
    s.put(c);
    if (!s)
        throw Error("write failed");
}
inline char get(std::istream& s) {
    char c;
    if (!s.get(c))
        throw Error("unexpected end of input");
    return c;
}
inline void literal(std::ostream& s, std::string_view x) {
    s.write(x.data(), static_cast<std::streamsize>(x.size()));
    if (!s)
        throw Error("write failed");
}
inline void expect(std::istream& s, char c) {
    s >> std::ws;
    if (get(s) != c)
        throw Error("unexpected text delimiter");
}
inline void quoted_write(std::ostream& s, std::string_view v) {
    put(s, '"');
    for (char c : v) {
        switch (c) {
        case '\\':
            literal(s, "\\\\");
            break;
        case '"':
            literal(s, "\\\"");
            break;
        case '\n':
            literal(s, "\\n");
            break;
        case '\r':
            literal(s, "\\r");
            break;
        case '\t':
            literal(s, "\\t");
            break;
        default: {
            auto u = static_cast<unsigned char>(c);
            if (u < 32 || u == 127) {
                constexpr char hex[] = "0123456789abcdef";
                literal(s, "\\x");
                put(s, hex[u >> 4]);
                put(s, hex[u & 15]);
            } else
                put(s, c);
        }
        }
    }
    put(s, '"');
}
template <class S> S quoted_read_into(std::istream& s, std::size_t max, S v) {
    expect(s, '"');
    auto digit = [](char c) -> int {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        throw Error("bad hex escape");
    };
    for (;;) {
        char c = get(s);
        if (c == '"')
            return v;
        if (c == '\\') {
            switch (c = get(s)) {
            case 'n':
                c = '\n';
                break;
            case 'r':
                c = '\r';
                break;
            case 't':
                c = '\t';
                break;
            case '\\':
            case '"':
                break;
            case 'x': {
                int hi = digit(get(s));
                c = static_cast<char>(hi * 16 + digit(get(s)));
                break;
            }
            default:
                throw Error("unknown escape");
            }
        } else if (static_cast<unsigned char>(c) < 32)
            throw Error("unescaped control character");
        if (v.size() >= max)
            throw Error("string limit exceeded");
        v.push_back(c);
    }
}
inline std::string quoted_read(std::istream& s, std::size_t max) {
    return quoted_read_into(s, max, std::string{});
}
// Allocate the actual character buffer with the caller's allocator.
template <class S> S sized_string_read(std::istream& s, std::size_t n, std::size_t max, S v) {
    if (n > max)
        throw Error("string limit exceeded");
    v.resize(n);
    if (n && !s.read(v.data(), static_cast<std::streamsize>(n)))
        throw Error("truncated string");
    return v;
}
inline std::string token(std::istream& s) {
    s >> std::ws;
    std::string v;
    while (true) {
        int c = s.peek();
        if (c == EOF || c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == ';' || c == '}' ||
            c == ']' || c == ',')
            break;
        if (v.size() == 128)
            throw Error("numeric token too long");
        v.push_back(get(s));
    }
    if (v.empty())
        throw Error("missing numeric token");
    return v;
}
// Only inference witnesses use exact binary-float expansions. Ordinary Text
// writes retain the existing shortest round-trip spelling.
inline int exact_numeric_evidence_slot() {
    static const int slot = std::ios_base::xalloc();
    return slot;
}
template <std::floating_point T> void exact_float_write(std::ostream& s, T value) {
    if (!std::isfinite(value) || std::numeric_limits<T>::radix != 2)
        throw Error("no exact binary floating evidence");
    int exponent = 0;
    (void)std::frexp(value, &exponent);
    // A binary floating value is an integer times a power of two. This
    // many fractional decimal places suffice to express it exactly, even
    // for subnormals; no floating comparison of decimal spellings is needed.
    const int precision = value == T{} ? 0 : std::max(0, std::numeric_limits<T>::digits - exponent);
    memory::Vector<char> buffer(static_cast<std::size_t>(precision) +
                                std::numeric_limits<T>::max_exponent10 + 8);
    auto r = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value,
                           std::chars_format::fixed, precision);
    if (r.ec != std::errc{})
        throw Error("exact numeric conversion failed");
    if (precision) {
        while (r.ptr[-1] == '0')
            --r.ptr;
        if (r.ptr[-1] == '.')
            --r.ptr;
    }
    literal(s, {buffer.data(), static_cast<std::size_t>(r.ptr - buffer.data())});
}
template <class T> void number_write(std::ostream& s, T value) {
    if constexpr (std::floating_point<T>) {
        if (s.iword(exact_numeric_evidence_slot())) {
            exact_float_write(s, value);
            return;
        }
    }
    char b[128];
    auto r = std::to_chars(b, b + sizeof b, value);
    if (r.ec != std::errc{})
        throw Error("numeric conversion failed");
    literal(s, {b, static_cast<std::size_t>(r.ptr - b)});
}
template <class T> T number_read(std::istream& s) {
    auto v = token(s);
    T t{};
    auto r = std::from_chars(v.data(), v.data() + v.size(), t);
    if (r.ec != std::errc{} || r.ptr != v.data() + v.size())
        throw Error("invalid numeric value");
    return t;
}
template <std::unsigned_integral U> void fixed_write(std::ostream& s, U u) {
    for (std::size_t i = 0; i < sizeof(U); ++i) {
        put(s, static_cast<char>(u & 0xffu));
        u = static_cast<U>(u >> 8);
    }
}
template <std::unsigned_integral U> U fixed_read(std::istream& s) {
    U v{};
    for (std::size_t i = 0; i < sizeof(U); ++i)
        v = static_cast<U>(v | (static_cast<U>(static_cast<unsigned char>(get(s))) << (8 * i)));
    return v;
}
template <std::unsigned_integral U> void var_write(std::ostream& s, U v) {
    while (v >= 128) {
        put(s, static_cast<char>((v & 127) | 128));
        v = static_cast<U>(v >> 7);
    }
    put(s, static_cast<char>(v));
}
template <std::unsigned_integral U> U var_read(std::istream& s) {
    U v{};
    constexpr unsigned bits = std::numeric_limits<U>::digits;
    for (unsigned shift = 0; shift < bits; shift += 7) {
        auto b = static_cast<unsigned char>(get(s));
        auto chunk = static_cast<U>(b & 127);
        if (chunk > (std::numeric_limits<U>::max() >> shift))
            throw Error("varint overflow");
        v = static_cast<U>(v | (chunk << shift));
        if (!(b & 128)) {
            if (shift && !chunk)
                throw Error("noncanonical varint");
            return v;
        }
    }
    throw Error("varint overflow");
}
} // namespace detail
namespace detail {
class GenericParser {
    std::istream& in_;
    const Context& context_;
    std::size_t bytes_{}, nodes_{};
    char take() {
        if (bytes_ >= context_.max_string)
            throw Error("opaque value byte limit exceeded");
        ++bytes_;
        return get(in_);
    }
    GenericValue node(GenericValue::Kind kind) {
        if (nodes_ >= context_.max_collection)
            throw Error("opaque value node limit exceeded");
        ++nodes_;
        return {kind, {}, {}};
    }
    GenericValue group(GenericValue::Kind kind, char close, std::size_t depth) {
        if (depth >= context_.max_depth)
            throw Error("opaque value depth limit exceeded");
        auto result = node(kind);
        while (true) {
            int ch = in_.peek();
            if (ch == EOF)
                throw Error("truncated opaque value");
            if (ch == close) {
                if (close != ';')
                    take();
                return result;
            }
            if (ch == '}' || ch == ']' || ch == ')')
                throw Error("mismatched opaque delimiter");
            if (ch == '{' || ch == '[' || ch == '(') {
                take();
                result.children.push_back(group(ch == '{'   ? GenericValue::Kind::object
                                                : ch == '[' ? GenericValue::Kind::sequence
                                                            : GenericValue::Kind::group,
                                                ch == '{'   ? '}'
                                                : ch == '[' ? ']'
                                                            : ')',
                                                depth + 1));
            } else if (ch == '"') {
                auto q = node(GenericValue::Kind::quoted);
                q.spelling += take();
                for (;;) {
                    auto c = take();
                    q.spelling += c;
                    if (c == '"')
                        break;
                    if (c == '\\')
                        q.spelling += take();
                }
                result.children.push_back(std::move(q));
            } else {
                auto text = node(GenericValue::Kind::fragment);
                do {
                    text.spelling += take();
                    ch = in_.peek();
                } while (ch != EOF && ch != close && ch != '{' && ch != '[' && ch != '(' &&
                         ch != '}' && ch != ']' && ch != ')' && ch != '"');
                result.children.push_back(std::move(text));
            }
        }
    }

public:
    GenericParser(std::istream& in, const Context& context) : in_(in), context_(context) {}
    GenericValue parse() {
        in_ >> std::ws;
        auto v = group(GenericValue::Kind::value, ';', 0);
        if (v.children.empty())
            throw Error("empty opaque value");
        return v;
    }
};
// Compare the *values* of decimal tokens without parsing them as floats.
// Normalize sign, significant digits and base-ten exponent. Negative zero
// is kept distinct because a floating candidate can preserve that evidence.
struct DecimalEvidence {
    bool negative{};
    memory::String digits;
    std::int64_t exponent{};
    bool operator==(const DecimalEvidence&) const = default;
};
inline std::optional<DecimalEvidence> decimal_evidence(std::string_view token) {
    DecimalEvidence result;
    if (token.empty())
        return std::nullopt;
    if (token.front() == '-' || token.front() == '+') {
        result.negative = token.front() == '-';
        token.remove_prefix(1);
    }
    bool point = false;
    std::int64_t fraction = 0;
    // Keep exponent arithmetic bounded even for consumer-supplied large limits.
    constexpr std::int64_t bound = 1000000000;
    if (token.size() > static_cast<std::size_t>(bound))
        return std::nullopt;
    while (!token.empty()) {
        char ch = token.front();
        if (ch >= '0' && ch <= '9') {
            result.digits.push_back(ch);
            if (point)
                ++fraction;
        } else if (ch == '.' && !point) {
            point = true;
        } else {
            break;
        }
        token.remove_prefix(1);
    }
    if (result.digits.empty())
        return std::nullopt;
    if (!token.empty()) {
        if (token.front() != 'e' && token.front() != 'E')
            return std::nullopt;
        token.remove_prefix(1);
        if (!token.empty() && token.front() == '+') {
            token.remove_prefix(1);
            if (token.empty() || token.front() < '0' || token.front() > '9')
                return std::nullopt;
        }
        if (token.empty())
            return std::nullopt;
        auto end = token.data() + token.size();
        auto r = std::from_chars(token.data(), end, result.exponent);
        if (r.ec != std::errc{} || r.ptr != end || result.exponent < -bound ||
            result.exponent > bound)
            return std::nullopt;
    }
    auto first = result.digits.find_first_not_of('0');
    if (first == memory::String::npos) {
        result.digits = "0";
        result.exponent = 0;
        return result;
    }
    auto last = result.digits.find_last_not_of('0');
    result.exponent += static_cast<std::int64_t>(result.digits.size() - 1 - last) - fraction;
    result.digits.erase(last + 1);
    result.digits.erase(0, first);
    return result;
}
inline bool evidence_space(char ch) {
    return std::string_view(" \t\r\n\v\f").find(ch) != std::string_view::npos;
}
inline bool evidence_delimiter(char ch) {
    return std::string_view("{}[]();,=").find(ch) != std::string_view::npos;
}
inline std::string_view next_evidence_token(std::string_view& text) {
    while (!text.empty() && evidence_space(text.front()))
        text.remove_prefix(1);
    if (text.empty())
        return {};
    std::size_t end = 1;
    if (text.front() == '"') {
        while (end < text.size()) {
            auto ch = text[end++];
            if (ch == '"') {
                auto token = text.substr(0, end);
                text.remove_prefix(end);
                return token;
            }
            if (ch == '\\' && end < text.size())
                ++end;
        }
        throw Error("unterminated candidate evidence string");
    }
    if (!evidence_delimiter(text.front()))
        while (end < text.size() && !evidence_space(text[end]) && !evidence_delimiter(text[end]) &&
               text[end] != '"')
            ++end;
    auto token = text.substr(0, end);
    text.remove_prefix(end);
    return token;
}
inline bool text_candidate_equivalent(const RuntimeValue&, std::string_view original,
                                      std::string_view witness, const Context& c) {
    for (;;) {
        auto a = next_evidence_token(original), b = next_evidence_token(witness);
        if (a.empty() || b.empty())
            return a.empty() && b.empty();
        if (a == b)
            continue;
        if (a.front() == '"' && b.front() == '"') {
            std::istringstream left{std::string(a)}, right{std::string(b)};
            if (quoted_read(left, c.max_string) == quoted_read(right, c.max_string))
                continue;
        } else {
            auto x = decimal_evidence(a), y = decimal_evidence(b);
            if (x && y && *x == *y)
                continue;
        }
        return false;
    }
}
} // namespace detail

// Optional lexical framing for named formats. Core serialization never
// assumes that a format uses whitespace, braces or semicolons.
struct NamedFieldLayoutCodec {
    std::string (*read_space)(std::istream&, std::size_t);
    void (*begin)(std::ostream&);
    void (*field)(std::ostream&, std::string_view, std::string_view, std::string_view,
                  const Context&);
    void (*field_end)(std::ostream&);
    void (*end)(std::ostream&, std::string_view, const Context&);
    // Optional canonical opening of a newly inserted field, for layouts whose
    // indentation depends on the current nesting level.
    void (*new_field)(std::ostream&, std::string_view){};
};
// Explicit old counted grammar for consumers that need to import legacy data.
struct LegacyText {
    static constexpr std::string_view id = "legacy-text", label = "Legacy counted text";
    static constexpr bool human_readable = true;
    // Generic values can be read at both named-field and sequence-item boundaries.
    static constexpr bool generic_reference_scan = true;
    static void begin_write(std::ostream& s) {
        detail::literal(s, "{\n");
    }
    static void end_write(std::ostream& s) {
        detail::literal(s, "}\n");
    }
    static void field_write(std::ostream& s, std::string_view n) {
        detail::literal(s, "  ");
        detail::quoted_write(s, n);
        detail::literal(s, " = ");
    }
    static void field_end_write(std::ostream& s) {
        detail::literal(s, ";\n");
    }
    static void begin_read(std::istream& s) {
        detail::expect(s, '{');
    }
    static void end_read(std::istream& s) {
        detail::expect(s, '}');
    }
    static void field_read(std::istream& s, std::string_view n) {
        if (detail::quoted_read(s, 4096) != n)
            throw Error("unexpected field (expected " + std::string(n) + ")");
        detail::expect(s, '=');
    }
    static void field_end_read(std::istream& s) {
        detail::expect(s, ';');
    }
    static std::optional<std::string> next_field(std::istream& s, const Context& c) {
        s >> std::ws;
        if (s.peek() == '}')
            return std::nullopt;
        auto key = detail::quoted_read(s, c.max_string);
        if (key.empty())
            throw Error("empty field name");
        detail::expect(s, '=');
        return key;
    }
    // Preserve the lexical key and separator of an opaque field, excluding
    // outer indentation. This consumes only the header, never the value.
    static std::optional<FieldHeader> next_field_header(std::istream& s, const Context& c) {
        s >> std::ws;
        if (s.peek() == '}')
            return std::nullopt;
        FieldHeader result;
        auto take = [&] {
            if (result.spelling.size() >= c.max_graph_bytes)
                throw Error("field header byte limit exceeded");
            auto ch = detail::get(s);
            result.spelling += ch;
            return ch;
        };
        if (take() != '"')
            throw Error("expected quoted field name");
        for (;;) {
            auto ch = take();
            if (ch == '"')
                break;
            if (ch == '\\')
                take();
        }
        {
            std::istringstream key(result.spelling);
            result.key = detail::quoted_read(key, c.max_string);
        }
        if (result.key.empty())
            throw Error("empty field name");
        auto whitespace = [&] {
            while (s.peek() != EOF && std::use_facet<std::ctype<char>>(s.getloc())
                                          .is(std::ctype_base::space, static_cast<char>(s.peek())))
                take();
        };
        whitespace();
        if (take() != '=')
            throw Error("unexpected field separator");
        whitespace();
        return result;
    }
    static void validate_preserved_header(std::string_view key, std::string_view spelling,
                                          const Context& c) {
        // Re-parse before emitting so arbitrary GenericData cannot inject a
        // field or change the identity encoded in the preserved header.
        std::istringstream check{std::string(spelling)};
        auto header = next_field_header(check, c);
        if (!header || header->key != key || header->spelling != spelling || check.peek() != EOF)
            throw Error("invalid preserved field header");
    }
    static void write_preserved_header(std::ostream& s, std::string_view key,
                                       std::string_view spelling, const Context& c) {
        validate_preserved_header(key, spelling, c);
        detail::literal(s, "  ");
        detail::literal(s, spelling);
    }
    static std::string read_layout_space(std::istream& s, std::size_t budget) {
        std::string result;
        auto& facet = std::use_facet<std::ctype<char>>(s.getloc());
        while (s.peek() != EOF && facet.is(std::ctype_base::space, static_cast<char>(s.peek()))) {
            if (result.size() >= budget)
                throw Error("field layout byte limit exceeded");
            result += detail::get(s);
        }
        return result;
    }
    static void write_layout_space(std::ostream& s, std::string_view space, const Context& c) {
        if (space.size() > c.max_graph_bytes)
            throw Error("field layout byte limit exceeded");
        auto& facet = std::use_facet<std::ctype<char>>(s.getloc());
        for (char ch : space)
            if (!facet.is(std::ctype_base::space, ch))
                throw Error("invalid preserved field spacing");
        detail::literal(s, space);
    }
    static const NamedFieldLayoutCodec& layout_codec() {
        static const NamedFieldLayoutCodec codec{
            &read_layout_space, [](std::ostream& s) { detail::put(s, '{'); },
            [](std::ostream& s, std::string_view key, std::string_view prefix,
               std::string_view spelling, const Context& c) {
                write_layout_space(s, prefix, c);
                if (spelling.empty()) {
                    detail::quoted_write(s, key);
                    detail::literal(s, " = ");
                } else {
                    validate_preserved_header(key, spelling, c);
                    detail::literal(s, spelling);
                }
            },
            [](std::ostream& s) { detail::put(s, ';'); },
            [](std::ostream& s, std::string_view closing, const Context& c) {
                write_layout_space(s, closing, c);
                end_write(s);
            }};
        return codec;
    }
    static GenericValue read_generic(std::istream& s, const Context& c) {
        return detail::GenericParser(s, c).parse();
    }
    static bool complete_generic_value(std::istream& s) {
        if (s.fail())
            return false;
        if (!s.eof())
            s >> std::ws;
        return !s.bad() && s.rdbuf()->sgetc() == EOF;
    }
    static void write_generic(std::ostream& s, const GenericValue& value, const Context& c) {
        auto text = value.render();
        if (text.size() > c.max_string)
            throw Error("opaque value byte limit exceeded");
        std::istringstream check(text + ";");
        (void)read_generic(check, c);
        field_end_read(check);
        if (check.peek() != EOF)
            throw Error("invalid opaque value");
        detail::literal(s, text);
    }
    template <class T> static void scalar_write(std::ostream& s, T v) {
        if constexpr (std::same_as<T, bool>)
            detail::literal(s, v ? "true" : "false");
        else
            detail::number_write(s, v);
    }
    template <class T> static T scalar_read(std::istream& s) {
        if constexpr (std::same_as<T, bool>) {
            auto v = detail::token(s);
            if (v == "true")
                return true;
            if (v == "false")
                return false;
            throw Error("invalid boolean");
        } else
            return detail::number_read<T>(s);
    }
    static void string_write(std::ostream& s, std::string_view v) {
        detail::quoted_write(s, v);
    }
    template <class S> static S string_read_into(std::istream& s, std::size_t max, S v) {
        return detail::quoted_read_into(s, max, std::move(v));
    }
    static std::string string_read(std::istream& s, std::size_t max) {
        return string_read_into(s, max, std::string{});
    }
    static void sequence_begin_write(std::ostream& s, std::size_t n) {
        detail::put(s, '[');
        detail::number_write(s, n);
        detail::put(s, ';');
    }
    static void sequence_item_write(std::ostream& s) {
        detail::put(s, ';');
    }
    static void sequence_end_write(std::ostream& s) {
        detail::put(s, ']');
    }
    static std::size_t sequence_begin_read(std::istream& s) {
        detail::expect(s, '[');
        auto n = detail::number_read<std::size_t>(s);
        detail::expect(s, ';');
        return n;
    }
    static void sequence_item_read(std::istream& s) {
        detail::expect(s, ';');
    }
    static void sequence_end_read(std::istream& s) {
        detail::expect(s, ']');
    }
};
// Merge-friendly default text grammar. Count-free sequences
// are an independent capability; consumers can provide their own framing.
struct InlineGraphFraming {
    void (*write_reference)(std::ostream&, const InlineGraphReference&, const Context&);
    InlineGraphReference (*read_reference)(std::istream&, const Context&);
    void (*definition_separator)(std::ostream&);
    memory::Vector<InlineGraphRecord> (*read_document)(std::istream&, const Context&);
};
struct Text : LegacyText {
    static constexpr std::string_view id = "text", label = "Readable Text";
    static constexpr bool named_enumerations = true;
    static constexpr bool generic_reference_scan = true;
    static int depth_slot() {
        static const int slot = std::ios_base::xalloc();
        return slot;
    }
    static int empty_slot() {
        static const int slot = std::ios_base::xalloc();
        return slot;
    }
    static void line(std::ostream& s) {
        detail::put(s, '\n');
        for (long i = 0; i < s.iword(depth_slot()); ++i)
            detail::literal(s, "    ");
    }
    static void begin_write(std::ostream& s) {
        detail::put(s, '{');
        ++s.iword(depth_slot());
    }
    static void end_write(std::ostream& s) {
        --s.iword(depth_slot());
        line(s);
        detail::put(s, '}');
    }
    static void field_write(std::ostream& s, std::string_view name) {
        line(s);
        detail::quoted_write(s, name);
        detail::literal(s, " = ");
    }
    static void field_end_write(std::ostream& s) {
        detail::put(s, ';');
    }
    static void write_preserved_header(std::ostream& s, std::string_view key,
                                       std::string_view spelling, const Context& c) {
        validate_preserved_header(key, spelling, c);
        line(s);
        detail::literal(s, spelling);
    }
    static const NamedFieldLayoutCodec& layout_codec() {
        static const NamedFieldLayoutCodec codec{
            &read_layout_space,
            &begin_write,
            [](std::ostream& s, std::string_view key, std::string_view prefix,
               std::string_view spelling, const Context& c) {
                write_layout_space(s, prefix, c);
                if (spelling.empty()) {
                    detail::quoted_write(s, key);
                    detail::literal(s, " = ");
                } else {
                    validate_preserved_header(key, spelling, c);
                    detail::literal(s, spelling);
                }
            },
            &field_end_write,
            [](std::ostream& s, std::string_view closing, const Context& c) {
                --s.iword(depth_slot());
                write_layout_space(s, closing, c);
                detail::put(s, '}');
            },
            &field_write};
        return codec;
    }
    static void sequence_begin_write(std::ostream& s, std::size_t) {
        detail::put(s, '[');
        ++s.iword(depth_slot());
        s.iword(empty_slot()) = 1;
    }
    static void sequence_item_begin_write(std::ostream& s) {
        s.iword(empty_slot()) = 0;
        line(s);
    }
    static void sequence_item_write(std::ostream& s) {
        s.iword(empty_slot()) = 0;
        detail::put(s, ';');
    }
    static void sequence_end_write(std::ostream& s) {
        --s.iword(depth_slot());
        if (!s.iword(empty_slot()))
            line(s);
        detail::put(s, ']');
        s.iword(empty_slot()) = 0;
    }
    // The count is unused whenever sequence_has_item is present.
    static std::size_t sequence_begin_read(std::istream& s) {
        detail::expect(s, '[');
        return 0;
    }
    static bool sequence_has_item(std::istream& s) {
        s >> std::ws;
        if (s.peek() == EOF)
            throw Error("truncated sequence");
        return s.peek() != ']';
    }
    static void tree_class_write(std::ostream& s, std::string_view name, const Context& c) {
        if (name.size() > c.max_string)
            throw Error("tree class name limit exceeded");
        string_write(s, name);
        if (!name.empty())
            detail::put(s, ' ');
    }
    static std::string tree_class_read(std::istream& s, const Context& c) {
        return string_read(s, c.max_string);
    }
    static void tree_finish_write(std::ostream& s) {
        detail::put(s, '\n');
    }
    static void tree_section_separator_read(std::istream& s) {
        s >> std::ws;
    }
    static const InlineGraphFraming& inline_graph_codec();
    static void write_generic(std::ostream&, const GenericValue&, const Context&);
};
namespace detail {
inline const TextSyntax& text_syntax(const Context& c) {
    static const TextSyntax native;
    return c.stream_text_syntax ? *c.stream_text_syntax : native;
}
inline void text_line(std::ostream& s, const Context& c) {
    put(s, '\n');
    const auto& syntax = text_syntax(c);
    for (long i = 0; i < s.iword(Text::depth_slot()); ++i)
        literal(s, syntax.indentation);
}
inline void text_object_begin(std::ostream& s, const Context& c) {
    put(s, text_syntax(c).object_open);
    ++s.iword(Text::depth_slot());
}
inline void text_object_end(std::ostream& s, const Context& c) {
    --s.iword(Text::depth_slot());
    text_line(s, c);
    put(s, text_syntax(c).object_close);
}
inline void text_object_field(std::ostream& s, std::string_view name, const Context& c) {
    text_line(s, c);
    quoted_write(s, name);
    put(s, ' ');
    put(s, text_syntax(c).assignment);
    put(s, ' ');
}
inline std::optional<FieldHeader> text_object_header(std::istream& in, const Context& c) {
    const auto& syntax = text_syntax(c);
    if (syntax.native_grammar())
        return Text::next_field_header(in, c);
    in >> std::ws;
    if (in.peek() == syntax.object_close)
        return std::nullopt;
    auto name = quoted_read(in, c.max_string);
    if (name.empty())
        throw Error("empty field name");
    expect(in, syntax.assignment);
    return FieldHeader{std::move(name), {}};
}
} // namespace detail
// Transitional spelling is a source alias, not a competing format identity.
using MergeText = Text;
struct Binary {
    static constexpr std::string_view id = "binary", label = "Packed Binary";
    static constexpr bool human_readable = false;
    // Semantic enumeration names, not native ordinal values, are persistent.
    static constexpr bool named_enumerations = true;
    static constexpr bool self_describing_tree = true;
    static void begin_write(std::ostream&) {}
    static void end_write(std::ostream&) {}
    static void field_write(std::ostream&, std::string_view) {}
    static void field_end_write(std::ostream&) {}
    static void begin_read(std::istream&) {}
    static void end_read(std::istream&) {}
    static void field_read(std::istream&, std::string_view) {}
    static void field_end_read(std::istream&) {}
    template <class T> static void scalar_write(std::ostream& s, T v) {
        if constexpr (std::same_as<T, bool>)
            detail::put(s, v ? 1 : 0);
        else if constexpr (std::integral<T>)
            detail::fixed_write(s, std::bit_cast<std::make_unsigned_t<T>>(v));
        else if constexpr (sizeof(T) == 4) {
            static_assert(std::numeric_limits<T>::is_iec559);
            detail::fixed_write(s, std::bit_cast<std::uint32_t>(v));
        } else {
            static_assert(sizeof(T) == 8 && std::numeric_limits<T>::is_iec559);
            detail::fixed_write(s, std::bit_cast<std::uint64_t>(v));
        }
    }
    template <class T> static T scalar_read(std::istream& s) {
        if constexpr (std::same_as<T, bool>) {
            auto b = detail::get(s);
            if (b != 0 && b != 1)
                throw Error("invalid boolean");
            return b != 0;
        } else if constexpr (std::integral<T>)
            return std::bit_cast<T>(detail::fixed_read<std::make_unsigned_t<T>>(s));
        else if constexpr (sizeof(T) == 4)
            return std::bit_cast<T>(detail::fixed_read<std::uint32_t>(s));
        else
            return std::bit_cast<T>(detail::fixed_read<std::uint64_t>(s));
    }
    static void sequence_begin_write(std::ostream& s, std::size_t n) {
        if (n > UINT32_MAX)
            throw Error("sequence too large");
        scalar_write(s, static_cast<std::uint32_t>(n));
    }
    static std::size_t sequence_begin_read(std::istream& s) {
        return scalar_read<std::uint32_t>(s);
    }
    static void sequence_item_write(std::ostream&) {}
    static void sequence_end_write(std::ostream&) {}
    static void sequence_item_read(std::istream&) {}
    static void sequence_end_read(std::istream&) {}
    static void string_write(std::ostream& s, std::string_view v) {
        sequence_begin_write(s, v.size());
        detail::literal(s, v);
    }
    template <class S> static S string_read_into(std::istream& s, std::size_t max, S v) {
        return detail::sized_string_read(s, sequence_begin_read(s), max, std::move(v));
    }
    static std::string string_read(std::istream& s, std::size_t max) {
        return string_read_into(s, max, std::string{});
    }
};
struct Wire : Binary {
    static constexpr std::string_view id = "wire", label = "Network Wire";
    template <class T> static void scalar_write(std::ostream& s, T v) {
        if constexpr (std::integral<T> && !std::same_as<T, bool>) {
            using U = std::make_unsigned_t<T>;
            U u = static_cast<U>(v);
            if constexpr (std::is_signed_v<T>)
                u = static_cast<U>(static_cast<U>(u << 1) ^
                                   static_cast<U>(v < 0 ? std::numeric_limits<U>::max() : 0));
            detail::var_write(s, u);
        } else
            Binary::scalar_write(s, v);
    }
    template <class T> static T scalar_read(std::istream& s) {
        if constexpr (std::integral<T> && !std::same_as<T, bool>) {
            using U = std::make_unsigned_t<T>;
            U u = detail::var_read<U>(s);
            if constexpr (std::is_signed_v<T>)
                u = static_cast<U>((u >> 1) ^
                                   static_cast<U>(u & 1 ? std::numeric_limits<U>::max() : 0));
            return std::bit_cast<T>(u);
        } else
            return Binary::scalar_read<T>(s);
    }
    static void sequence_begin_write(std::ostream& s, std::size_t n) {
        if (n > UINT32_MAX)
            throw Error("sequence too large");
        scalar_write(s, static_cast<std::uint32_t>(n));
    }
    static std::size_t sequence_begin_read(std::istream& s) {
        return scalar_read<std::uint32_t>(s);
    }
    static void string_write(std::ostream& s, std::string_view v) {
        sequence_begin_write(s, v.size());
        detail::literal(s, v);
    }
    template <class S> static S string_read_into(std::istream& s, std::size_t max, S v) {
        return detail::sized_string_read(s, sequence_begin_read(s), max, std::move(v));
    }
    static std::string string_read(std::istream& s, std::size_t max) {
        return string_read_into(s, max, std::string{});
    }
};
namespace detail {
// A cursor accommodates both counted and terminator-framed formats. Check the
// limit before decoding each item, including for streams that cannot seek.
class SequenceReader {
    std::istream& in_;
    std::size_t count_, limit_, consumed_{};
    bool (*has_item_)(std::istream&);
    void (*item_)(std::istream&);
    void (*end_)(std::istream&);
    const Context* context_{};
    void (*prefix_)(std::istream&, const Context&, std::size_t){};
    const StreamCollectionAccess* collection_{};
    bool probe_{};

public:
    SequenceReader(std::istream& in, std::size_t limit, std::size_t count,
                   bool (*has_item)(std::istream&), void (*item)(std::istream&),
                   void (*end)(std::istream&), const Context* context = nullptr,
                   void (*prefix)(std::istream&, const Context&, std::size_t) = nullptr)
        : in_(in), count_(count), limit_(limit), has_item_(has_item), item_(item), end_(end),
          context_(context), prefix_(prefix) {
        if (!has_item_ && count_ > limit_)
            throw Error("collection limit exceeded");
    }
    SequenceReader(std::istream& in, std::size_t limit, const Context& context)
        : in_(in), count_(0), limit_(limit), has_item_(nullptr), item_(nullptr), end_(nullptr),
          context_(&context), collection_(context.stream_collections) {
        auto count = collection_->begin_read(in, context);
        probe_ = !count;
        count_ = count.value_or(0);
        if (!probe_ && count_ > limit_)
            throw Error("collection limit exceeded");
    }
    std::size_t reserve_hint() const {
        return (collection_ ? probe_ : has_item_ != nullptr) ? 0 : count_;
    }
    bool next() {
        const bool more =
            collection_ ? (probe_ ? collection_->has_item(in_, *context_) : consumed_ < count_)
                        : (has_item_ ? has_item_(in_) : consumed_ < count_);
        if (!more)
            return false;
        if (consumed_ >= limit_)
            throw Error("collection limit exceeded");
        return true;
    }
    // Kept separate from next(): next() also probes for excess items in finish().
    void begin_item() {
        if (collection_)
            collection_->item_begin_read(in_, *context_, consumed_);
        else if (prefix_)
            prefix_(in_, *context_, consumed_);
    }
    void item() {
        if (collection_)
            collection_->item_end_read(in_, *context_);
        else
            item_(in_);
        ++consumed_;
    }
    void finish() {
        if (next())
            throw Error("unexpected extra sequence item");
        if (collection_)
            collection_->end_read(in_, *context_);
        else
            end_(in_);
    }
};
template <class F> void sequence_begin(std::ostream& out, std::size_t count, const Context& c) {
    if (c.stream_collections) {
        c.stream_collections->begin_write(out, count, c);
        return;
    }
    if constexpr (std::same_as<F, Binary>)
        if (c.binary_document) {
            c.binary_document->write_count(out, count);
            return;
        }
    if constexpr (requires { F::sequence_begin_context_write(out, count, c); })
        F::sequence_begin_context_write(out, count, c);
    else
        F::sequence_begin_write(out, count);
}
template <class F> std::size_t sequence_count(std::istream& in, const Context& c) {
    if constexpr (std::same_as<F, Binary>)
        if (c.binary_document)
            return c.binary_document->read_count(in);
    if constexpr (requires { F::sequence_begin_context_read(in, c); })
        return F::sequence_begin_context_read(in, c);
    else
        return F::sequence_begin_read(in);
}
template <class F>
SequenceReader sequence_reader(std::istream& in, std::size_t limit, const Context& c) {
    if (c.stream_collections)
        return {in, limit, c};
    bool (*has_item)(std::istream&) = nullptr;
    if constexpr (requires { &F::sequence_has_item; })
        has_item = &F::sequence_has_item;
    void (*prefix)(std::istream&, const Context&, std::size_t) = nullptr;
    if constexpr (requires(std::istream& s, const Context& ctx, std::size_t i) {
                      F::sequence_item_prefix_read(s, ctx, i);
                  })
        prefix = [](std::istream& s, const Context& ctx, std::size_t i) {
            F::sequence_item_prefix_read(s, ctx, i);
        };
    return {
        in, limit, sequence_count<F>(in, c), has_item, F::sequence_item_read, F::sequence_end_read,
        &c, prefix};
}
template <class F>
void sequence_item_begin(std::ostream& out, const Context& c, std::size_t index) {
    if (c.stream_collections) {
        c.stream_collections->item_begin_write(out, c, index);
        return;
    }
    if constexpr (requires { &F::sequence_item_begin_write; })
        F::sequence_item_begin_write(out);
    if constexpr (requires { F::sequence_item_prefix_write(out, c, index); })
        F::sequence_item_prefix_write(out, c, index);
}
template <class F> void sequence_item_end(std::ostream& out, const Context& c) {
    if (c.stream_collections)
        c.stream_collections->item_end_write(out, c);
    else
        F::sequence_item_write(out);
}
template <class F> void sequence_end(std::ostream& out, const Context& c) {
    if (c.stream_collections)
        c.stream_collections->end_write(out, c);
    else
        F::sequence_end_write(out);
}
} // namespace detail
template <class F>
inline constexpr bool stream_value_format =
    std::same_as<F, Text> || std::same_as<F, Binary> || std::same_as<F, Wire>;
template <class T, class F> struct Codec;
template <class T, class F>
    requires((std::integral<T> && sizeof(T) <= 8) ||
             (std::floating_point<T> && (sizeof(T) == 4 || sizeof(T) == 8)))
struct Codec<T, F> {
    static void write(std::ostream& s, const T& v, const Context& c) {
        if constexpr (stream_value_format<F> && std::integral<T> && !std::same_as<T, bool>) {
            if (c.stream_values) {
                using U = std::make_unsigned_t<T>;
                c.stream_values->write_integer(s, static_cast<U>(v),
                                               {sizeof(T), std::is_signed_v<T>
                                                               ? StreamSignedness::signed_value
                                                               : StreamSignedness::unsigned_value});
                return;
            }
        }
        if constexpr (std::same_as<F, Binary>)
            if (c.binary_document &&
                c.binary_document->integer_encoding() == BinaryIntegerEncoding::zigzag_varuint) {
                Wire::template scalar_write<T>(s, v);
                return;
            }
        F::template scalar_write<T>(s, v);
    }
    static T read(std::istream& s, const Context& c) {
        if constexpr (stream_value_format<F> && std::integral<T> && !std::same_as<T, bool>) {
            if (c.stream_values) {
                using U = std::make_unsigned_t<T>;
                auto bits = c.stream_values->read_integer(
                    s, {sizeof(T), std::is_signed_v<T> ? StreamSignedness::signed_value
                                                       : StreamSignedness::unsigned_value});
                if (bits > std::numeric_limits<U>::max())
                    throw Error("stream integer width exceeded");
                return std::bit_cast<T>(static_cast<U>(bits));
            }
        }
        if constexpr (std::same_as<F, Binary>)
            if (c.binary_document &&
                c.binary_document->integer_encoding() == BinaryIntegerEncoding::zigzag_varuint)
                return Wire::template scalar_read<T>(s);
        return F::template scalar_read<T>(s);
    }
};
template <class F> struct Codec<std::string, F> {
    static void write(std::ostream& s, const std::string& v, const Context& c) {
        if (v.size() > c.max_string)
            throw Error("string limit exceeded");
        if constexpr (stream_value_format<F>)
            if (c.stream_values) {
                c.stream_values->write_string(s, v, c);
                return;
            }
        if constexpr (std::same_as<F, Binary>)
            if (c.binary_document) {
                c.binary_document->write_string(s, v, c);
                return;
            }
        F::string_write(s, v);
    }
    static std::string read(std::istream& s, const Context& c) {
        if constexpr (stream_value_format<F>)
            if (c.stream_values)
                return c.stream_values->read_string(s, c);
        if constexpr (std::same_as<F, Binary>)
            if (c.binary_document)
                return c.binary_document->read_string(s, c);
        return F::string_read(s, c.max_string);
    }
};
// Built-ins fill managed storage directly. Custom formats retain their existing
// native string codec, including explicit specializations.
template <class A, class F>
    requires(std::same_as<A, memory::Allocator<char>> ||
             std::same_as<A, std::pmr::polymorphic_allocator<char>>)
struct Codec<std::basic_string<char, std::char_traits<char>, A>, F> {
    using S = std::basic_string<char, std::char_traits<char>, A>;
    static constexpr bool builtin = std::same_as<F, Text> || std::same_as<F, LegacyText> ||
                                    std::same_as<F, Binary> || std::same_as<F, Wire>;
    static void write(std::ostream& s, const S& v, const Context& c) {
        if (v.size() > c.max_string)
            throw Error("string limit exceeded");
        if constexpr (stream_value_format<F>)
            if (c.stream_values) {
                c.stream_values->write_string(s, v, c);
                return;
            }
        if constexpr (std::same_as<F, Binary>)
            if (c.binary_document) {
                c.binary_document->write_string(s, v, c);
                return;
            }
        if constexpr (builtin)
            F::string_write(s, v);
        else
            Codec<std::string, F>::write(s, std::string(v), c);
    }
    static S read(std::istream& s, const Context& c) {
        S result = [] {
            if constexpr (std::same_as<A, std::pmr::polymorphic_allocator<char>>)
                return S(memory::resource());
            else
                return S{};
        }();
        if constexpr (stream_value_format<F>)
            if (c.stream_values) {
                auto v = c.stream_values->read_string(s, c);
                result.assign(v.data(), v.size());
                return result;
            }
        if constexpr (std::same_as<F, Binary>)
            if (c.binary_document) {
                auto v = c.binary_document->read_string(s, c);
                result.assign(v.data(), v.size());
                return result;
            }
        if constexpr (builtin)
            return F::string_read_into(s, c.max_string, std::move(result));
        else {
            auto native = Codec<std::string, F>::read(s, c);
            if (native.size() > c.max_string)
                throw Error("string limit exceeded");
            result.assign(native.data(), native.size());
            return result;
        }
    }
};
template <class T, class F>
concept SerializableIn = requires(std::ostream& o, std::istream& i, const T& t, const Context& c) {
    { Codec<T, F>::write(o, t, c) } -> std::same_as<void>;
    { Codec<T, F>::read(i, c) } -> std::same_as<T>;
};
template <class T, class F>
    requires std::is_enum_v<T> && SerializableIn<std::underlying_type_t<T>, F>
struct Codec<T, F> {
    using U = std::underlying_type_t<T>;
    static void write(std::ostream& s, const T& v, const Context& c) {
        Codec<U, F>::write(s, static_cast<U>(v), c);
    }
    static T read(std::istream& s, const Context& c) {
        return static_cast<T>(Codec<U, F>::read(s, c));
    }
};
template <class T, std::size_t N, class F>
    requires SerializableIn<T, F>
struct Codec<std::array<T, N>, F> {
    static void write(std::ostream& s, const std::array<T, N>& v, const Context& c) {
        auto child = c.sequence_element();
        if (N > c.max_collection)
            throw Error("collection limit exceeded");
        detail::sequence_begin<F>(s, N, c);
        std::size_t index = 0;
        for (auto& x : v) {
            detail::sequence_item_begin<F>(s, c, index++);
            Codec<T, F>::write(s, x, child);
            detail::sequence_item_end<F>(s, c);
        }
        detail::sequence_end<F>(s, c);
    }
    static std::array<T, N> read(std::istream& s, const Context& c) {
        auto child = c.sequence_element();
        if (N > c.max_collection)
            throw Error("array size mismatch");
        auto sequence = detail::sequence_reader<F>(s, N, c);
        auto item = [&] {
            if (!sequence.next())
                throw Error("array size mismatch");
            sequence.begin_item();
            auto value = Codec<T, F>::read(s, child);
            sequence.item();
            return value;
        };
        auto v = [&]<std::size_t... I>(std::index_sequence<I...>) {
            return std::array<T, N>{((void)I, item())...};
        }(std::make_index_sequence<N>{});
        sequence.finish();
        return v;
    }
};
template <class T, class A, class F>
    requires SerializableIn<T, F> && (!std::same_as<T, bool>) && std::default_initializable<A> &&
             (std::allocator_traits<A>::is_always_equal::value || memory::is_pmr_allocator<A, T>)
struct Codec<std::vector<T, A>, F> {
    static void write(std::ostream& s, const std::vector<T, A>& v, const Context& c) {
        auto child = c.sequence_element();
        if (v.size() > c.max_collection)
            throw Error("collection limit exceeded");
        detail::sequence_begin<F>(s, v.size(), c);
        std::size_t index = 0;
        for (auto& x : v) {
            detail::sequence_item_begin<F>(s, c, index++);
            Codec<T, F>::write(s, x, child);
            detail::sequence_item_end<F>(s, c);
        }
        detail::sequence_end<F>(s, c);
    }
    static std::vector<T, A> read(std::istream& s, const Context& c) {
        auto child = c.sequence_element();
        auto sequence = detail::sequence_reader<F>(s, c.max_collection, c);
        std::vector<T, A> v = [] {
            if constexpr (memory::is_pmr_allocator<A, T>)
                return std::vector<T, A>(memory::resource());
            else
                return std::vector<T, A>{};
        }();
        v.reserve(sequence.reserve_hint());
        while (sequence.next()) {
            sequence.begin_item();
            v.push_back(Codec<T, F>::read(s, child));
            sequence.item();
        }
        sequence.finish();
        return v;
    }
};
template <class T, class F>
    requires SerializableIn<T, F>
struct Codec<std::optional<T>, F> {
    static void write(std::ostream& s, const std::optional<T>& v, const Context& c) {
        auto child = c.sequence_element();
        if (v && !c.max_collection)
            throw Error("collection limit exceeded");
        detail::sequence_begin<F>(s, v ? 1 : 0, c);
        if (v) {
            detail::sequence_item_begin<F>(s, c, 0);
            Codec<T, F>::write(s, *v, child);
            detail::sequence_item_end<F>(s, c);
        }
        detail::sequence_end<F>(s, c);
    }
    static std::optional<T> read(std::istream& s, const Context& c) {
        auto child = c.sequence_element();
        auto sequence = detail::sequence_reader<F>(s, c.max_collection ? 1 : 0, c);
        std::optional<T> v;
        if (sequence.next()) {
            sequence.begin_item();
            v.emplace(Codec<T, F>::read(s, child));
            sequence.item();
        }
        sequence.finish();
        return v;
    }
};
namespace detail {
inline std::uint32_t address_identity(std::string_view id) {
    if (id.empty())
        return 0;
    std::uint32_t n{};
    auto parsed = std::from_chars(id.data(), id.data() + id.size(), n);
    if (parsed.ec != std::errc{} || parsed.ptr != id.data() + id.size() || !n ||
        std::to_string(n) != id)
        throw Error("invalid 32-bit object identity");
    return n;
}
template <class F>
void write_object_identity(std::ostream& s, const std::string& id, const Context& c) {
    if constexpr (std::same_as<F, Binary>)
        if (c.binary_document) {
            c.binary_document->write_reference(s, id, c);
            return;
        }
    if constexpr (requires { F::graph_reference_write(s, std::string_view(id), c); }) {
        F::graph_reference_write(s, std::string_view(id), c);
        return;
    }
    if (c.object_identity == ObjectIdentityEncoding::address32)
        Codec<std::uint32_t, F>::write(s, address_identity(id), c);
    else
        Codec<std::string, F>::write(s, id, c);
}
template <class F> std::string read_object_identity(std::istream& s, const Context& c) {
    if constexpr (std::same_as<F, Binary>)
        if (c.binary_document)
            return c.binary_document->read_reference(s, c);
    if constexpr (requires { F::graph_reference_read(s, c); })
        return F::graph_reference_read(s, c);
    if (c.object_identity == ObjectIdentityEncoding::address32) {
        auto n = Codec<std::uint32_t, F>::read(s, c);
        return n ? std::to_string(n) : std::string{};
    }
    return Codec<std::string, F>::read(s, c);
}
} // namespace detail
struct Format {
    std::type_index type;
    std::string_view id, label;
    bool human_readable;
    void (*begin_write)(std::ostream&);
    void (*end_write)(std::ostream&);
    void (*field_write)(std::ostream&, std::string_view);
    void (*field_end_write)(std::ostream&);
    void (*begin_read)(std::istream&);
    void (*end_read)(std::istream&);
    void (*field_read)(std::istream&, std::string_view);
    void (*field_end_read)(std::istream&);
    void (*sequence_begin_write)(std::ostream&, std::size_t);
    void (*sequence_item_write)(std::ostream&);
    void (*sequence_end_write)(std::ostream&);
    std::size_t (*sequence_begin_read)(std::istream&);
    void (*sequence_item_read)(std::istream&);
    void (*sequence_end_read)(std::istream&);
    std::optional<std::string> (*next_field)(std::istream&, const Context&){};
    GenericValue (*read_generic)(std::istream&, const Context&){};
    void (*write_generic)(std::ostream&, const GenericValue&, const Context&){};
    std::optional<FieldHeader> (*next_field_header)(std::istream&, const Context&){};
    void (*write_preserved_header)(std::ostream&, std::string_view, std::string_view,
                                   const Context&){};
    bool generic_reference_scan{};
    const NamedFieldLayoutCodec* field_layout{};
    // The candidate decoder receives the captured value alone. The format
    // decides whether any unconsumed bytes are acceptable (e.g. whitespace).
    bool (*complete_generic_value)(std::istream&){};
    bool (*sequence_has_item)(std::istream&){};
    void (*sequence_item_begin_write)(std::ostream&){};
    void (*tree_class_write)(std::ostream&, std::string_view, const Context&){};
    std::string (*tree_class_read)(std::istream&, const Context&){};
    void (*tree_finish_write)(std::ostream&){};
    bool named_enumerations{};
    const InlineGraphFraming* inline_graph{};
    // Optional prefix before each collection element, after ordinary item
    // opening/indentation and before the element codec. Graph tables are not
    // property collections and do not use these hooks.
    void (*sequence_item_prefix_write)(std::ostream&, const Context&, std::size_t){};
    void (*sequence_item_prefix_read)(std::istream&, const Context&, std::size_t){};
    // Optional inter-root/trailing separator for a bounded tree section.
    void (*tree_section_separator_read)(std::istream&){};
    // Optional replacement for property collection opening/count framing.
    // Envelope tables and string lengths retain their own ordinary codecs.
    void (*sequence_begin_context_write)(std::ostream&, std::size_t, const Context&){};
    std::size_t (*sequence_begin_context_read)(std::istream&, const Context&){};
    // Optional tree-only class header replacement. Null declared class means
    // a root; nested values receive their declared native class descriptor.
    void (*tree_class_context_write)(std::ostream&, std::string_view, const CClassInfo*,
                                     const Context&){};
    std::string (*tree_class_context_read)(std::istream&, const CClassInfo*, const Context&){};
    // Optional construction parameters following a non-null tree class header.
    // The owned reader returns a fresh object; the embedded reader receives
    // the staged native value. All three hooks are required together.
    void (*tree_parameters_write)(std::ostream&, const CObject&, const Context&){};
    std::unique_ptr<CObject> (*tree_construct_read)(std::istream&, const CClassInfo&,
                                                    const Context&){};
    void (*tree_embedded_parameters_read)(std::istream&, CObject&, const Context&){};
    // Optional tree body framing around the ordinary reflected body. The
    // synchronous continuation must be invoked exactly once on success.
    void (*tree_body_write)(std::ostream&, const CObject&, const Context&,
                            const std::function<void()>&){};
    void (*tree_body_read)(std::istream&, CObject&, const Context&, const std::function<void()>&){};
    // Independent staged graph envelopes exchange bounded root-first records.
    // The consumer determines physical order and class/identity representation.
    void (*graph_envelope_write)(std::ostream&, std::span<const InlineGraphRecord>,
                                 const Context&){};
    memory::Vector<InlineGraphRecord> (*graph_envelope_read)(std::istream&, const Context&){};
    std::string (*graph_allocate_identity)(const CObject&, std::size_t, const Context&){};
    void (*graph_reference_write)(std::ostream&, std::string_view, const Context&){};
    std::string (*graph_reference_read)(std::istream&, const Context&){};
    // Staged graph records may prefix the reflected body with constructor
    // parameters, then wrap it with format-specific payloads.
    void (*graph_parameters_write)(std::ostream&, const CObject&, const Context&){};
    std::unique_ptr<CObject> (*graph_construct_read)(std::istream&, const CClassInfo&,
                                                     const Context&){};
    void (*graph_body_write)(std::ostream&, const CObject&, const Context&,
                             const std::function<void()>&){};
    void (*graph_body_read)(std::istream&, CObject&, const Context&,
                            const std::function<void()>&){};
    // Interleave format-specific data around each selected reflected field.
    // Unknown-field capture is separate and must delimit the entire payload.
    void (*field_payload_write)(std::ostream&, const Context&, const std::function<void()>&){};
    void (*field_payload_read)(std::istream&, const Context&, const std::function<void()>&){};
    // Stable key for the physical context needed to interpret opaque values.
    std::string (*opaque_context_key)(const Context&){};
    // Trusted proof of equivalence between a complete captured value and the
    // staged candidate. A format may use the witness encoding or inspect the
    // native value directly. Without this opt-in, inference is unavailable.
    bool (*candidate_value_equivalent)(const RuntimeValue&, std::string_view, std::string_view,
                                       const Context&){};
};
namespace detail {
inline bool tree_headers(const Format& f) {
    return (f.tree_class_context_write && f.tree_class_context_read) ||
           (f.tree_class_write && f.tree_class_read);
}
inline void tree_header_write(std::ostream& out, const Format& f, std::string_view name,
                              const CClassInfo* declared, const Context& c) {
    if (f.type == typeid(Binary) && c.binary_document)
        c.binary_document->write_class(out, name, c);
    else if (f.tree_class_context_write)
        f.tree_class_context_write(out, name, declared, c);
    else
        f.tree_class_write(out, name, c);
}
inline std::string tree_header_read(std::istream& in, const Format& f, const CClassInfo* declared,
                                    const Context& c) {
    if (f.type == typeid(Binary) && c.binary_document)
        return c.binary_document->read_class(in, c);
    if (f.tree_class_context_read)
        return f.tree_class_context_read(in, declared, c);
    return f.tree_class_read(in, c);
}
inline void table_count_write(std::ostream& out, const Format& f, std::size_t count,
                              const Context& c) {
    if (f.type == typeid(Binary) && c.binary_document)
        c.binary_document->write_count(out, count);
    else
        f.sequence_begin_write(out, count);
}
inline std::size_t table_count_read(std::istream& in, const Format& f, const Context& c) {
    return f.type == typeid(Binary) && c.binary_document ? c.binary_document->read_count(in)
                                                         : f.sequence_begin_read(in);
}
inline SequenceReader sequence_reader(std::istream& in, const Format& f, std::size_t limit,
                                      const Context& c) {
    if (c.stream_collections)
        return {in, limit, c};
    return {in,
            limit,
            f.type == typeid(Binary) && c.binary_document ? c.binary_document->read_count(in)
            : f.sequence_begin_context_read               ? f.sequence_begin_context_read(in, c)
                                                          : f.sequence_begin_read(in),
            f.sequence_has_item,
            f.sequence_item_read,
            f.sequence_end_read,
            &c,
            f.sequence_item_prefix_read};
}
inline void sequence_begin(std::ostream& out, const Format& f, std::size_t count,
                           const Context& c) {
    if (c.stream_collections)
        c.stream_collections->begin_write(out, count, c);
    else if (f.type == typeid(Binary) && c.binary_document)
        c.binary_document->write_count(out, count);
    else if (f.sequence_begin_context_write)
        f.sequence_begin_context_write(out, count, c);
    else
        f.sequence_begin_write(out, count);
}
inline void sequence_item_begin(std::ostream& out, const Format& f, const Context& c,
                                std::size_t index) {
    if (c.stream_collections) {
        c.stream_collections->item_begin_write(out, c, index);
        return;
    }
    if (f.sequence_item_begin_write)
        f.sequence_item_begin_write(out);
    if (f.sequence_item_prefix_write)
        f.sequence_item_prefix_write(out, c, index);
}
inline void sequence_item_end(std::ostream& out, const Format& f, const Context& c) {
    if (c.stream_collections)
        c.stream_collections->item_end_write(out, c);
    else
        f.sequence_item_write(out);
}
inline void sequence_end(std::ostream& out, const Format& f, const Context& c) {
    if (c.stream_collections)
        c.stream_collections->end_write(out, c);
    else
        f.sequence_end_write(out);
}
} // namespace detail
template <class F> const Format& format() {
    static const Format result = [] {
        Format result{typeid(F),
                      F::id,
                      F::label,
                      F::human_readable,
                      F::begin_write,
                      F::end_write,
                      F::field_write,
                      F::field_end_write,
                      F::begin_read,
                      F::end_read,
                      F::field_read,
                      F::field_end_read,
                      F::sequence_begin_write,
                      F::sequence_item_write,
                      F::sequence_end_write,
                      F::sequence_begin_read,
                      F::sequence_item_read,
                      F::sequence_end_read};
        if constexpr (requires {
                          &F::next_field;
                          &F::read_generic;
                          &F::write_generic;
                      }) {
            result.next_field = &F::next_field;
            result.read_generic = &F::read_generic;
            result.write_generic = &F::write_generic;
        }
        if constexpr (requires {
                          &F::next_field;
                          &F::next_field_header;
                          &F::write_preserved_header;
                      }) {
            // A derived format that overrides field parsing but inherits LegacyText's
            // optional lexical hook must not silently bypass its custom parser.
            if constexpr (&F::next_field_header != &LegacyText::next_field_header ||
                          &F::next_field == &LegacyText::next_field) {
                result.next_field_header = &F::next_field_header;
                result.write_preserved_header = &F::write_preserved_header;
            }
        }
        if constexpr (requires {
                          F::layout_codec();
                          &F::next_field_header;
                          &F::next_field;
                      }) {
            // Inherited layout hooks must not replace a custom framing grammar.
            constexpr auto same_layout_grammar = []<class Base>() {
                return &F::begin_write == &Base::begin_write && &F::end_write == &Base::end_write &&
                       &F::field_write == &Base::field_write &&
                       &F::field_end_write == &Base::field_end_write &&
                       &F::begin_read == &Base::begin_read && &F::end_read == &Base::end_read &&
                       &F::field_read == &Base::field_read &&
                       &F::field_end_read == &Base::field_end_read &&
                       &F::next_field == &Base::next_field &&
                       &F::next_field_header == &Base::next_field_header;
            };
            if constexpr ((&F::layout_codec != &LegacyText::layout_codec &&
                           &F::layout_codec != &Text::layout_codec) ||
                          (&F::layout_codec == &LegacyText::layout_codec &&
                           same_layout_grammar.template operator()<LegacyText>()) ||
                          (&F::layout_codec == &Text::layout_codec &&
                           same_layout_grammar.template operator()<Text>()))
                result.field_layout = &F::layout_codec();
        }
        if constexpr (requires {
                          &F::complete_generic_value;
                          &F::read_generic;
                      }) {
            // Do not automatically apply LegacyText's end rules to another grammar.
            if constexpr (&F::complete_generic_value != &LegacyText::complete_generic_value ||
                          &F::read_generic == &LegacyText::read_generic)
                result.complete_generic_value = &F::complete_generic_value;
        }
        if constexpr (requires { F::generic_reference_scan; })
            result.generic_reference_scan = F::generic_reference_scan;
        if constexpr (requires { &F::sequence_has_item; })
            result.sequence_has_item = &F::sequence_has_item;
        if constexpr (requires { &F::sequence_item_begin_write; })
            result.sequence_item_begin_write = &F::sequence_item_begin_write;
        if constexpr (requires(std::ostream& s, const Context& c, std::size_t i) {
                          F::sequence_item_prefix_write(s, c, i);
                      })
            result.sequence_item_prefix_write = [](std::ostream& s, const Context& c,
                                                   std::size_t i) {
                F::sequence_item_prefix_write(s, c, i);
            };
        if constexpr (requires(std::istream& s, const Context& c, std::size_t i) {
                          F::sequence_item_prefix_read(s, c, i);
                      })
            result.sequence_item_prefix_read = [](std::istream& s, const Context& c,
                                                  std::size_t i) {
                F::sequence_item_prefix_read(s, c, i);
            };
        constexpr bool contextual_begin_write =
            requires(std::ostream& s, std::size_t n, const Context& c) {
                F::sequence_begin_context_write(s, n, c);
            };
        constexpr bool contextual_begin_read = requires(std::istream& s, const Context& c) {
            { F::sequence_begin_context_read(s, c) } -> std::convertible_to<std::size_t>;
        };
        static_assert(contextual_begin_write == contextual_begin_read,
                      "contextual sequence opening requires paired read/write hooks");
        if constexpr (contextual_begin_write && contextual_begin_read) {
            result.sequence_begin_context_write = [](std::ostream& s, std::size_t n,
                                                     const Context& c) {
                F::sequence_begin_context_write(s, n, c);
            };
            result.sequence_begin_context_read = [](std::istream& s,
                                                    const Context& c) -> std::size_t {
                return F::sequence_begin_context_read(s, c);
            };
        }
        constexpr bool contextual_class_write =
            requires(std::ostream& s, std::string_view name, const CClassInfo* base,
                     const Context& c) { F::tree_class_context_write(s, name, base, c); };
        constexpr bool contextual_class_read =
            requires(std::istream& s, const CClassInfo* base, const Context& c) {
                { F::tree_class_context_read(s, base, c) } -> std::convertible_to<std::string>;
            };
        static_assert(contextual_class_write == contextual_class_read,
                      "contextual tree class headers require paired read/write hooks");
        if constexpr (contextual_class_write && contextual_class_read) {
            result.tree_class_context_write = [](std::ostream& s, std::string_view name,
                                                 const CClassInfo* base, const Context& c) {
                F::tree_class_context_write(s, name, base, c);
            };
            result.tree_class_context_read = [](std::istream& s, const CClassInfo* base,
                                                const Context& c) -> std::string {
                return F::tree_class_context_read(s, base, c);
            };
        }
        constexpr bool parameters_write = requires { &F::tree_parameters_write; };
        constexpr bool construct_read = requires { &F::tree_construct_read; };
        constexpr bool embedded_read = requires { &F::tree_embedded_parameters_read; };
        static_assert(parameters_write == construct_read && construct_read == embedded_read,
                      "tree construction parameters require all three hooks");
        if constexpr (parameters_write && construct_read && embedded_read) {
            result.tree_parameters_write = &F::tree_parameters_write;
            result.tree_construct_read = &F::tree_construct_read;
            result.tree_embedded_parameters_read = &F::tree_embedded_parameters_read;
        }
        constexpr bool body_write = requires { &F::tree_body_write; };
        constexpr bool body_read = requires { &F::tree_body_read; };
        static_assert(body_write == body_read, "tree body framing requires paired hooks");
        if constexpr (body_write && body_read) {
            result.tree_body_write = &F::tree_body_write;
            result.tree_body_read = &F::tree_body_read;
        }
        if constexpr (requires {
                          &F::tree_class_write;
                          &F::tree_class_read;
                      }) {
            result.tree_class_write = &F::tree_class_write;
            result.tree_class_read = &F::tree_class_read;
        } else if constexpr (requires { F::self_describing_tree; }) {
            if constexpr (F::self_describing_tree) {
                result.tree_class_write = [](std::ostream& out, std::string_view name,
                                             const Context& c) {
                    Codec<std::string, F>::write(out, std::string(name), c);
                };
                result.tree_class_read = [](std::istream& in, const Context& c) {
                    return Codec<std::string, F>::read(in, c);
                };
            }
        }
        if constexpr (requires { &F::tree_finish_write; })
            result.tree_finish_write = &F::tree_finish_write;
        if constexpr (requires { &F::tree_section_separator_read; })
            result.tree_section_separator_read = &F::tree_section_separator_read;
        if constexpr (requires { F::named_enumerations; })
            result.named_enumerations = F::named_enumerations;
        if constexpr (requires { F::inline_graph_codec(); })
            result.inline_graph = &F::inline_graph_codec();
        constexpr bool envelope_write = requires { &F::graph_envelope_write; };
        constexpr bool envelope_read = requires { &F::graph_envelope_read; };
        constexpr bool reference_write = requires { &F::graph_reference_write; };
        constexpr bool reference_read = requires { &F::graph_reference_read; };
        constexpr bool identity_allocate = requires { &F::graph_allocate_identity; };
        static_assert(envelope_write == envelope_read, "graph envelope requires paired hooks");
        static_assert(reference_write == reference_read, "graph references require paired hooks");
        static_assert(envelope_write || (!reference_write && !identity_allocate),
                      "custom graph identities require an independent envelope");
        if constexpr (envelope_write && envelope_read) {
            result.graph_envelope_write = &F::graph_envelope_write;
            result.graph_envelope_read = &F::graph_envelope_read;
            result.inline_graph = nullptr;
        }
        if constexpr (identity_allocate)
            result.graph_allocate_identity = &F::graph_allocate_identity;
        if constexpr (reference_write && reference_read) {
            result.graph_reference_write = &F::graph_reference_write;
            result.graph_reference_read = &F::graph_reference_read;
        }
        constexpr bool graph_parameters_write = requires { &F::graph_parameters_write; };
        constexpr bool graph_construct_read = requires { &F::graph_construct_read; };
        constexpr bool graph_body_write = requires { &F::graph_body_write; };
        constexpr bool graph_body_read = requires { &F::graph_body_read; };
        static_assert(graph_parameters_write == graph_construct_read,
                      "graph construction parameters require paired hooks");
        static_assert(graph_body_write == graph_body_read,
                      "graph body framing requires paired hooks");
        static_assert(envelope_write || (!graph_parameters_write && !graph_body_write),
                      "custom graph construction and bodies require a staged envelope");
        if constexpr (graph_parameters_write && graph_construct_read) {
            result.graph_parameters_write = &F::graph_parameters_write;
            result.graph_construct_read = &F::graph_construct_read;
        }
        if constexpr (graph_body_write && graph_body_read) {
            result.graph_body_write = &F::graph_body_write;
            result.graph_body_read = &F::graph_body_read;
        }
        constexpr bool field_payload_write = requires { &F::field_payload_write; };
        constexpr bool field_payload_read = requires { &F::field_payload_read; };
        static_assert(field_payload_write == field_payload_read,
                      "field payload framing requires paired hooks");
        if constexpr (field_payload_write && field_payload_read) {
            if constexpr (requires { F::generic_reference_scan; })
                static_assert(
                    !F::generic_reference_scan,
                    "field payload wrappers need a separate structural discovery grammar");
            result.field_payload_write = &F::field_payload_write;
            result.field_payload_read = &F::field_payload_read;
        }
        if constexpr (requires { &F::opaque_context_key; })
            result.opaque_context_key = &F::opaque_context_key;
        if constexpr (requires { &F::candidate_value_equivalent; })
            result.candidate_value_equivalent = &F::candidate_value_equivalent;
        else if constexpr (std::same_as<F, Text> || std::same_as<F, LegacyText>)
            result.candidate_value_equivalent = &detail::text_candidate_equivalent;
        return result;
    }();
    return result;
}
namespace detail {
// Use immutable, totally ordered value keys. In particular, floating point
// NaNs, references, mutable object keys and identity-dependent comparators are
// not safe portable associative identities.
template <class K>
concept AssociativeKey = std::integral<K> || std::is_enum_v<K> || std::same_as<K, std::string> ||
                         std::same_as<K, memory::String> || std::same_as<K, std::pmr::string>;
template <class A, class K, class V>
concept AssociativeAllocator =
    std::default_initializable<A> && (std::allocator_traits<A>::is_always_equal::value ||
                                      memory::is_pmr_allocator<A, std::pair<const K, V>>);
template <class M> M make_associative() {
    if constexpr (memory::is_pmr_value<M>)
        return M(memory::resource());
    else
        return M{};
}
template <class M> constexpr bool ordered_associative = requires { typename M::key_compare; };
template <class M> auto sorted_entries(const M& values) {
    memory::Vector<const typename M::value_type*> result;
    result.reserve(values.size());
    for (const auto& entry : values)
        result.push_back(&entry);
    if constexpr (!ordered_associative<M>)
        std::sort(result.begin(), result.end(), [](auto a, auto b) {
            return std::less<typename M::key_type>{}(a->first, b->first);
        });
    return result;
}
// A map is a collection of exactly-two-element collections. The same
// framing functions are used by raw and descriptor-directed codecs.
template <class M, class KeyWriter, class ValueWriter>
void write_associative(std::ostream& out, const M& values, const Format& f, const Context& c,
                       KeyWriter key, ValueWriter value) {
    if (values.size() > c.max_collection || (!values.empty() && c.max_collection < 2))
        throw Error("associative collection limit exceeded");
    auto entry = c.sequence_element();
    auto item = entry.sequence_element();
    sequence_begin(out, f, values.size(), c);
    std::size_t index = 0;
    for (auto p : sorted_entries(values)) {
        sequence_item_begin(out, f, c, index++);
        sequence_begin(out, f, 2, entry);
        sequence_item_begin(out, f, entry, 0);
        key(p->first, item);
        sequence_item_end(out, f, entry);
        sequence_item_begin(out, f, entry, 1);
        value(p->second, item);
        sequence_item_end(out, f, entry);
        sequence_end(out, f, entry);
        sequence_item_end(out, f, c);
    }
    sequence_end(out, f, c);
}
template <class KeyReader, class ValueReader, class Insert>
void read_associative(std::istream& in, const Format& f, const Context& c, KeyReader key,
                      ValueReader value, Insert insert) {
    auto entry = c.sequence_element();
    auto item = entry.sequence_element();
    auto outer = sequence_reader(in, f, c.max_collection, c);
    while (outer.next()) {
        outer.begin_item();
        if (c.max_collection < 2)
            throw Error("associative entry limit exceeded");
        auto pair = sequence_reader(in, f, 2, entry);
        if (!pair.next())
            throw Error("missing associative key");
        pair.begin_item();
        auto k = key(item);
        pair.item();
        if (!pair.next())
            throw Error("missing associative value");
        pair.begin_item();
        auto v = value(item);
        pair.item();
        pair.finish();
        if (!insert(std::move(k), std::move(v)))
            throw Error("duplicate associative key");
        outer.item();
    }
    outer.finish();
}
template <class M, class F> struct AssociativeCodec {
    using K = typename M::key_type;
    using V = typename M::mapped_type;
    static void write(std::ostream& s, const M& v, const Context& c) {
        write_associative(
            s, v, format<F>(), c,
            [&](const K& key, const Context& child) { Codec<K, F>::write(s, key, child); },
            [&](const V& value, const Context& child) { Codec<V, F>::write(s, value, child); });
    }
    static M read(std::istream& s, const Context& c) {
        auto result = make_associative<M>();
        read_associative(
            s, format<F>(), c, [&](const Context& child) { return Codec<K, F>::read(s, child); },
            [&](const Context& child) { return Codec<V, F>::read(s, child); },
            [&](K key, V value) {
                return result.emplace(std::move(key), std::move(value)).second;
            });
        return result;
    }
};
} // namespace detail
template <class K, class V, class C, class A, class F>
    requires detail::AssociativeKey<K> && detail::AssociativeAllocator<A, K, V> &&
             (std::same_as<C, std::less<K>> || std::same_as<C, std::less<>>) &&
             SerializableIn<K, F> && SerializableIn<V, F>
struct Codec<std::map<K, V, C, A>, F> : detail::AssociativeCodec<std::map<K, V, C, A>, F> {};
template <class K, class V, class H, class E, class A, class F>
    requires detail::AssociativeKey<K> && detail::AssociativeAllocator<A, K, V> &&
             std::is_empty_v<H> && std::default_initializable<H> &&
             (std::same_as<E, std::equal_to<K>> || std::same_as<E, std::equal_to<>>) &&
             SerializableIn<K, F> && SerializableIn<V, F>
struct Codec<std::unordered_map<K, V, H, E, A>, F>
    : detail::AssociativeCodec<std::unordered_map<K, V, H, E, A>, F> {};
} // namespace lo6rs::serialization
#include <lo6rs/detail/merge_text_graph.hpp>
// Optional header must define lo6rs::serialization::ConfiguredFormats as a tuple of format types.
#ifdef LO6RS_FORMAT_CONFIG
#include LO6RS_FORMAT_CONFIG
#else
namespace lo6rs::serialization {
using ConfiguredFormats = std::tuple<Text, Binary, Wire>;
}
#endif
namespace lo6rs::serialization {
template <class T, class... F> consteval bool supports(std::tuple<F...>*) {
    return (SerializableIn<T, F> && ...);
}
template <class T>
concept FullySerializable = supports<T>(static_cast<ConfiguredFormats*>(nullptr));
template <class... F> auto make_formats(std::tuple<F...>*) {
    return std::array<const Format*, sizeof...(F)>{&format<F>()...};
}
inline const auto& formats() {
    static const auto f = make_formats(static_cast<ConfiguredFormats*>(nullptr));
    return f;
}
template <class T, class... F>
void write_dispatch(std::tuple<F...>*, const Format& f, std::ostream& s, const T& v,
                    const Context& c) {
    bool matched = ((f.type == typeid(F) ? (Codec<T, F>::write(s, v, c), true) : false) || ...);
    if (!matched)
        throw Error("format not configured");
}
template <class T, class... F>
T read_dispatch(std::tuple<F...>*, const Format& f, std::istream& s, const Context& c) {
    // Direct return via a temporary optional avoids requiring a default constructor.
    std::optional<T> result;
    bool matched =
        ((f.type == typeid(F) ? (result.emplace(Codec<T, F>::read(s, c)), true) : false) || ...);
    if (!matched)
        throw Error("format not configured");
    return std::move(*result);
}
} // namespace lo6rs::serialization
