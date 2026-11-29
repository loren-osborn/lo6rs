#pragma once
#include <lo6rs/graph.hpp>
#include <lo6rs/stream_components.hpp>
#include <lo6rs/tree.hpp>
#include <lo6rs/lists.hpp>
#include <lo6rs/cstring.hpp>
#include <lo6rs/image.hpp>
#include <lo6rs/bitfield.hpp>

namespace lo6rs::serialization {
// Physical section order is independent of discovery order and dependencies.
enum class BinarySection { strings, classes, objects };
enum class StringRepresentation { length32, length_varuint, terminated, dictionary };
enum class BinaryIndexEncoding { fixed32, varuint };
enum class BinaryOffsetEncoding { fixed32, fixed64 };
enum class BinaryReferenceEncoding { legacy_string, numeric };
enum class BinarySchemaSource { external, versioned_external, embedded };
enum class BinaryFieldFraming { positional, length_prefixed };
enum class BinarySchemaEvolution { exact, compatible };

// Semantic wire shape, not native memory layout or RTTI. Custom descriptors
// must supply a stable shape identifier and parameters for their own codecs.
struct BinaryTypeLayout {
    std::string tag;
    memory::Vector<std::string> settings;
    memory::Vector<BinaryTypeLayout> children;
    bool operator==(const BinaryTypeLayout&) const = default;
};
struct BinaryPropertyLayout {
    std::string name;
    BinaryTypeLayout type;
    bool operator==(const BinaryPropertyLayout&) const = default;
};
struct BinaryClassLayout {
    std::string name;
    std::optional<std::size_t> parent;
    memory::Vector<BinaryPropertyLayout> properties;
};
struct BinaryDocumentInfo {
    memory::Vector<std::string> strings;
    memory::Vector<BinaryClassLayout> classes;
    memory::Vector<BinaryPropertyLayout> dynamic_types;
    std::array<std::uint64_t, 3> section_offsets{};
    memory::Map<std::string, std::uint64_t> extra_section_offsets;
    std::uint64_t size{};
};
// The semantic header is independent of the physical header encoding.
// Offsets use canonical slots (strings, classes, objects, then extra sections).
// A header component has a fixed extent for a compiled section inventory.
struct StreamBinaryHeader {
    std::string magic;
    std::uint32_t revision{};
    std::uint32_t flags{};
    memory::Vector<std::uint64_t> offsets;
    std::uint64_t total{};
};
class StreamBinaryHeaderCodec {
public:
    virtual ~StreamBinaryHeaderCodec() = default;
    virtual std::size_t extent(std::size_t extra_sections) const = 0;
    virtual StreamRepresentation representation() const noexcept = 0;
    virtual void write(std::ostream&, const StreamBinaryHeader&) const = 0;
    virtual StreamBinaryHeader read(std::istream&, std::size_t extra_sections) const = 0;
};
namespace binary_detail {
class DefaultHeader final : public StreamBinaryHeaderCodec {
public:
    std::size_t extent(std::size_t extra) const override {
        if (extra > (std::numeric_limits<std::size_t>::max() - 48) / 8)
            throw Error("binary header size overflow");
        return 44 + (extra ? 4 + 8 * extra : 0);
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::binary_only;
    }
    void write(std::ostream& out, const StreamBinaryHeader& h) const override {
        detail::literal(out, h.magic);
        detail::fixed_write(out, h.revision);
        detail::fixed_write(out, h.flags);
        for (std::size_t i = 0; i < 3; ++i)
            detail::fixed_write(out, h.offsets.at(i));
        detail::fixed_write(out, h.total);
        if (h.offsets.size() > 3) {
            detail::fixed_write(out, static_cast<std::uint32_t>(h.offsets.size() - 3));
            for (std::size_t i = 3; i < h.offsets.size(); ++i)
                detail::fixed_write(out, h.offsets[i]);
        }
    }
    StreamBinaryHeader read(std::istream& in, std::size_t extra) const override {
        StreamBinaryHeader h;
        h.magic = detail::sized_string_read(in, 4, 4, std::string{});
        h.revision = detail::fixed_read<std::uint32_t>(in);
        h.flags = detail::fixed_read<std::uint32_t>(in);
        for (std::size_t i = 0; i < 3; ++i)
            h.offsets.push_back(detail::fixed_read<std::uint64_t>(in));
        h.total = detail::fixed_read<std::uint64_t>(in);
        if (extra) {
            if (detail::fixed_read<std::uint32_t>(in) != extra)
                throw Error("custom stream section count mismatch");
            for (std::size_t i = 0; i < extra; ++i)
                h.offsets.push_back(detail::fixed_read<std::uint64_t>(in));
        }
        return h;
    }
};
} // namespace binary_detail
inline std::shared_ptr<const StreamBinaryHeaderCodec> default_binary_header() {
    static const auto header = std::make_shared<const binary_detail::DefaultHeader>();
    return header;
}
struct BinaryConfiguration {
    std::string magic = "LO6B";
    std::uint32_t revision = 1;
    memory::Vector<BinarySection> sections{BinarySection::strings, BinarySection::classes,
                                           BinarySection::objects};
    StringRepresentation strings = StringRepresentation::dictionary;
    std::optional<StringRepresentation> class_names, schema_strings, enum_names, resource_names;
    BinaryOffsetEncoding string_offsets = BinaryOffsetEncoding::fixed32;
    BinaryIndexEncoding indices = BinaryIndexEncoding::varuint;
    BinaryIndexEncoding collection_counts = BinaryIndexEncoding::varuint;
    BinaryIntegerEncoding integers = BinaryIntegerEncoding::fixed_little_endian;
    BinaryReferenceEncoding references = BinaryReferenceEncoding::numeric;
    BinarySchemaSource schemas = BinarySchemaSource::embedded;
    BinaryFieldFraming framing = BinaryFieldFraming::length_prefixed;
    BinarySchemaEvolution evolution = BinarySchemaEvolution::compatible;
    // Empty magic selects an externally framed/bare positional document.
    memory::Map<std::string, std::uint32_t> class_versions;
    std::function<std::uint32_t(const CClassInfo&)> class_version;
    std::function<std::optional<BinaryTypeLayout>(const CType&)> describe_type;
    // Consumer-defined representations require a distinct externally agreed revision.
    std::optional<StreamValueConfiguration> value_components;
    std::shared_ptr<const StreamIndexCodec> index_component, count_component;
    std::shared_ptr<const StreamBinaryHeaderCodec> header_component;
    std::shared_ptr<const StreamFieldCodec> field_component;
    std::shared_ptr<const StreamCollectionCodec> collection_component;
    std::shared_ptr<const StreamGraphEnvelopeCodec> graph_envelope = table_graph_envelope();
    bool custom_components() const {
        return value_components.has_value() || index_component || count_component ||
               header_component || field_component || collection_component ||
               (graph_envelope && graph_envelope != table_graph_envelope());
    }
    memory::Vector<std::shared_ptr<const StreamSectionComponent>> extra_sections;
    // Empty: legacy section order followed by additional registered sections.
    // Otherwise exactly one occurrence of every enabled section name.
    memory::Vector<std::string> section_order;
    StringRepresentation representation(BinaryStringRole role) const noexcept {
        switch (role) {
        case BinaryStringRole::class_name:
            return class_names.value_or(strings);
        case BinaryStringRole::schema:
            return schema_strings.value_or(strings);
        case BinaryStringRole::enum_name:
            return enum_names.value_or(strings);
        case BinaryStringRole::resource_name:
            return resource_names.value_or(strings);
        default:
            return strings;
        }
    }
    bool uses_string_dictionary() const noexcept {
        if (value_components || !extra_sections.empty())
            return std::find(sections.begin(), sections.end(), BinarySection::strings) !=
                   sections.end();
        return strings == StringRepresentation::dictionary ||
               class_names == StringRepresentation::dictionary ||
               schema_strings == StringRepresentation::dictionary ||
               enum_names == StringRepresentation::dictionary ||
               resource_names == StringRepresentation::dictionary;
    }
    static BinaryConfiguration dictionary() {
        return {};
    }
    static BinaryConfiguration packed() {
        BinaryConfiguration c;
        c.magic.clear();
        c.sections = {BinarySection::objects};
        c.strings = StringRepresentation::length32;
        c.indices = BinaryIndexEncoding::fixed32;
        c.collection_counts = BinaryIndexEncoding::fixed32;
        c.references = BinaryReferenceEncoding::legacy_string;
        c.schemas = BinarySchemaSource::external;
        c.framing = BinaryFieldFraming::positional;
        c.evolution = BinarySchemaEvolution::exact;
        return c;
    }
};
namespace binary_detail {
inline std::shared_ptr<const StreamIndexCodec> index_component(BinaryIndexEncoding mode) {
    switch (mode) {
    case BinaryIndexEncoding::fixed32:
        return little_endian_index32();
    case BinaryIndexEncoding::varuint:
        return varuint_index();
    }
    throw Error("invalid binary index encoding");
}
inline std::shared_ptr<const StreamStringCodec> string_component(StringRepresentation mode) {
    switch (mode) {
    case StringRepresentation::length32:
        return length_prefixed_string(little_endian_index32());
    case StringRepresentation::length_varuint:
        return length_prefixed_string(varuint_index());
    case StringRepresentation::terminated:
        return terminated_string();
    case StringRepresentation::dictionary:
        return dictionary_string();
    }
    throw Error("invalid binary string representation");
}
inline StreamValueConfiguration value_configuration(const BinaryConfiguration& f) {
    if (f.value_components)
        return *f.value_components;
    StreamValueConfiguration c;
    c.strings = string_component(f.strings);
    for (std::size_t i = 1; i < c.roles.size(); ++i)
        c.roles[i] = string_component(f.representation(static_cast<StreamStringRole>(i)));
    c.integers = f.integers == BinaryIntegerEncoding::zigzag_varuint ? zigzag_integer()
                                                                     : little_endian_integer();
    return c;
}
struct SectionLayout {
    StreamSectionPlan plan;
    memory::Vector<std::size_t> slots;
    memory::Vector<std::string> extra_names;
};
inline SectionLayout section_layout(const BinaryConfiguration& f,
                                    const CompiledStreamValues& values) {
    memory::Vector<StreamSectionSpec> specs;
    memory::Vector<std::size_t> slots;
    memory::Vector<std::string> extra_names;
    auto add_dependencies = [&](StreamSectionSpec& spec, StreamStringRole role) {
        for (auto& name : values.dependencies(role))
            if (std::find(spec.read_dependencies.begin(), spec.read_dependencies.end(), name) ==
                spec.read_dependencies.end())
                spec.read_dependencies.push_back(name);
    };
    for (auto section : f.sections) {
        switch (section) {
        case BinarySection::strings:
            specs.push_back({"strings", {}});
            slots.push_back(0);
            break;
        case BinarySection::classes: {
            StreamSectionSpec entry{"classes", {}};
            if (f.uses_string_dictionary())
                entry.read_dependencies.push_back("strings");
            add_dependencies(entry, StreamStringRole::class_name);
            add_dependencies(entry, StreamStringRole::schema);
            specs.push_back(std::move(entry));
            slots.push_back(1);
            break;
        }
        case BinarySection::objects: {
            StreamSectionSpec entry{"objects", {}};
            if (f.uses_string_dictionary())
                entry.read_dependencies.push_back("strings");
            if (f.schemas == BinarySchemaSource::embedded)
                entry.read_dependencies.push_back("classes");
            for (std::size_t i = 0; i < 5; ++i)
                add_dependencies(entry, static_cast<StreamStringRole>(i));
            specs.push_back(std::move(entry));
            slots.push_back(2);
            break;
        }
        default:
            throw Error("invalid binary section");
        }
    }
    if (f.extra_sections.size() > UINT32_MAX)
        throw Error("too many configured stream sections");
    for (const auto& section : f.extra_sections) {
        if (!section)
            throw Error("missing stream section component");
        require_stream_representation(section->representation(), StreamDocumentKind::binary);
        auto spec = section->specification();
        if (spec.name == "strings" || spec.name == "classes" || spec.name == "objects")
            throw Error("reserved binary section name");
        // Object reconstruction is not a section-state service. Do not accept
        // dependencies on reconstructed objects that would run too early.
        if (std::find(spec.read_dependencies.begin(), spec.read_dependencies.end(), "objects") !=
            spec.read_dependencies.end())
            throw Error("custom section cannot depend on reconstructed objects");
        slots.push_back(3 + extra_names.size());
        extra_names.push_back(spec.name);
        specs.push_back(std::move(spec));
    }
    // Validate name uniqueness and dependency graph before applying ordering.
    (void)StreamSectionPlan(specs);
    if (!f.section_order.empty()) {
        if (f.section_order.size() != specs.size())
            throw Error("incomplete stream section order");
        memory::Vector<StreamSectionSpec> ordered;
        memory::Vector<std::size_t> ordered_slots;
        for (const auto& name : f.section_order) {
            auto found = std::find_if(specs.begin(), specs.end(),
                                      [&](const auto& spec) { return spec.name == name; });
            if (found == specs.end())
                throw Error("unknown stream section in physical order");
            ordered.push_back(*found);
            ordered_slots.push_back(slots[static_cast<std::size_t>(found - specs.begin())]);
        }
        specs = std::move(ordered);
        slots = std::move(ordered_slots);
    }
    return {StreamSectionPlan(std::move(specs)), std::move(slots), std::move(extra_names)};
}
inline std::size_t slot(BinarySection s) {
    switch (s) {
    case BinarySection::strings:
        return 0;
    case BinarySection::classes:
        return 1;
    case BinarySection::objects:
        return 2;
    }
    throw Error("invalid binary section");
}
inline void validate(const BinaryConfiguration& f) {
    std::array<bool, 3> have{};
    for (auto s : f.sections) {
        auto i = slot(s);
        if (have[i])
            throw Error("duplicate binary section");
        have[i] = true;
    }
    if (!have[2] || have[0] != f.uses_string_dictionary() ||
        have[1] != (f.schemas == BinarySchemaSource::embedded))
        throw Error("binary configuration has missing or unused sections");
    if ((!f.magic.empty() && f.magic.size() != 4) || (f.magic.empty() && f.sections.size() != 1))
        throw Error("binary dictionaries require a four-byte magic and section header");
    if (f.magic.empty() &&
        (!f.extra_sections.empty() || !f.section_order.empty() || f.header_component))
        throw Error("bare binary cannot contain additional sections");
    if (!f.magic.empty() &&
        (f.custom_components() || !f.extra_sections.empty() || !f.section_order.empty()) &&
        f.revision <= 1)
        throw Error("custom binary components require a distinct sectioned format revision");
    if (f.schemas == BinarySchemaSource::versioned_external &&
        (f.class_versions.empty() == !f.class_version))
        throw Error("versioned binary schema requires exactly one version map or provider");
    if (f.schemas != BinarySchemaSource::versioned_external &&
        (!f.class_versions.empty() || f.class_version))
        throw Error("unused external class-version configuration");
    if (f.schemas != BinarySchemaSource::embedded && f.evolution != BinarySchemaEvolution::exact)
        throw Error("external schema requires exact positional layout");
    for (auto mode :
         {f.strings, f.representation(BinaryStringRole::class_name),
          f.representation(BinaryStringRole::schema), f.representation(BinaryStringRole::enum_name),
          f.representation(BinaryStringRole::resource_name)}) {
        switch (mode) {
        case StringRepresentation::length32:
        case StringRepresentation::length_varuint:
        case StringRepresentation::terminated:
        case StringRepresentation::dictionary:
            break;
        default:
            throw Error("invalid string representation");
        }
    }
    if (f.string_offsets != BinaryOffsetEncoding::fixed32 &&
        f.string_offsets != BinaryOffsetEncoding::fixed64)
        throw Error("invalid string offset encoding");
    switch (f.schemas) {
    case BinarySchemaSource::external:
    case BinarySchemaSource::versioned_external:
    case BinarySchemaSource::embedded:
        break;
    default:
        throw Error("invalid schema source");
    }
    auto valid_index = [](BinaryIndexEncoding e) {
        return e == BinaryIndexEncoding::fixed32 || e == BinaryIndexEncoding::varuint;
    };
    if (!valid_index(f.indices) || !valid_index(f.collection_counts))
        throw Error("invalid index or collection count encoding");
    if (f.integers != BinaryIntegerEncoding::fixed_little_endian &&
        f.integers != BinaryIntegerEncoding::zigzag_varuint)
        throw Error("invalid integer encoding");
    if (f.references != BinaryReferenceEncoding::legacy_string &&
        f.references != BinaryReferenceEncoding::numeric)
        throw Error("invalid reference encoding");
    if (f.framing != BinaryFieldFraming::positional &&
        f.framing != BinaryFieldFraming::length_prefixed)
        throw Error("invalid field framing");
    if (f.evolution != BinarySchemaEvolution::exact &&
        f.evolution != BinarySchemaEvolution::compatible)
        throw Error("invalid schema evolution policy");
}
inline std::uint32_t flags(const BinaryConfiguration& f, bool graph, const Context& c) {
    // Stable bit assignments within revision 1. Evolution policy is reader-local.
    return static_cast<std::uint32_t>(f.strings) | (static_cast<std::uint32_t>(f.indices) << 3) |
           (static_cast<std::uint32_t>(f.schemas) << 4) |
           (static_cast<std::uint32_t>(f.framing) << 6) | (std::uint32_t(graph) << 7) |
           (std::uint32_t(dynamic_property_schema() != nullptr) << 8) |
           (static_cast<std::uint32_t>(f.collection_counts) << 9) |
           (static_cast<std::uint32_t>(f.integers) << 10) |
           (static_cast<std::uint32_t>(f.references) << 11) |
           (std::uint32_t(graph && c.object_identity == ObjectIdentityEncoding::address32) << 12) |
           (std::uint32_t(c.legacy_resource_name_domain) << 13) |
           (static_cast<std::uint32_t>(f.string_offsets) << 14) |
           (static_cast<std::uint32_t>(f.representation(BinaryStringRole::class_name)) << 15) |
           (static_cast<std::uint32_t>(f.representation(BinaryStringRole::schema)) << 17) |
           (static_cast<std::uint32_t>(f.representation(BinaryStringRole::enum_name)) << 19) |
           (static_cast<std::uint32_t>(f.representation(BinaryStringRole::resource_name)) << 21) |
           (std::uint32_t(f.custom_components()) << 23) |
           (std::uint32_t(!f.extra_sections.empty()) << 24);
}
inline std::string bytes_read(std::istream& in, std::size_t n, std::size_t limit) {
    return detail::sized_string_read(in, n, limit, std::string{});
}
inline void require_end(std::istream& in) {
    if (!in || in.rdbuf()->sgetc() != EOF)
        throw Error("trailing or invalid binary section data");
}
inline std::string class_name(const CClassInfo& cls, const Context& c) {
    return std::string(detail::graph_class_name(cls, c).programmatic);
}
inline BinaryTypeLayout describe(const CType& t, const BinaryConfiguration& f, const Context& c,
                                 std::size_t depth) {
    if (!depth)
        throw Error("binary type description depth exceeded");
    if (f.describe_type)
        if (auto custom = f.describe_type(t))
            return std::move(*custom);
    auto nested = [&](const CType* p) {
        if (!p)
            throw Error("incomplete binary type descriptor");
        return describe(*p, f, c, depth - 1);
    };
    auto child = [&](std::string tag, const CType* p) {
        return BinaryTypeLayout{std::move(tag), {}, {nested(p)}};
    };
    auto n = t.native_type();
    switch (t.kind()) {
    case TypeKind::array: {
        auto extent = t.fixed_extent();
        if (!extent)
            throw Error("array requires an explicit binary extent");
        return {"array", {std::to_string(*extent)}, {nested(t.element_type())}};
    }
    case TypeKind::sequence:
        return child("sequence", t.element_type());
    case TypeKind::optional:
        return child("optional", t.element_type());
    case TypeKind::associative:
        return {"map", {}, {nested(t.key_type()), nested(t.mapped_type())}};
    case TypeKind::enumeration: {
        BinaryTypeLayout result{"named-enum", {}, {}};
        for (auto& name : t.choices())
            result.settings.emplace_back(name.programmatic);
        std::sort(result.settings.begin(), result.settings.end());
        return result;
    }
    case TypeKind::bitfield: {
        BinaryTypeLayout result{"bitfield", {std::to_string(t.size() * 8)}, {}};
        for (auto& m : t.bitfield_members()) {
            result.children.push_back({"member",
                                       {std::string(m.name.programmatic), std::to_string(m.offset),
                                        std::to_string(m.width)},
                                       {nested(m.type.get())}});
        }
        return result;
    }
    case TypeKind::pointer: {
        if (auto cls = t.referenced_class()) {
            std::string kind;
            switch (t.object_reference_kind()) {
            case ObjectReferenceKind::borrowed:
                kind = "borrowed";
                break;
            case ObjectReferenceKind::shared:
                kind = "shared";
                break;
            case ObjectReferenceKind::weak:
                kind = "weak";
                break;
            default:
                throw Error("unclassified object reference type");
            }
            return {"object-reference",
                    {class_name(*cls, c), kind, t.nullable() ? "nullable" : "nonnull",
                     t.pointee_const() ? "const" : "mutable"},
                    {}};
        }
        // A native pointer has no standard persistent representation.
        throw Error("native pointer requires a consumer binary type description");
    }
    case TypeKind::object:
        if (auto cls = t.referenced_class())
            return {"object", {class_name(*cls, c)}, {}};
        break;
    case TypeKind::list_item:
        if (auto list = t.target_list())
            return {"resource-name",
                    {std::string(list->name().programmatic), t.nullable() ? "nullable" : "nonnull"},
                    {}};
        break;
    case TypeKind::blob:
        if (n == typeid(ByteBuffer))
            return {"bytes", {}, {}};
        break;
    case TypeKind::image:
        if (n == typeid(Image))
            return {"image-v1", {}, {}};
        break;
    default:
        break;
    }
    if (n == typeid(std::string) || n == typeid(memory::String) || n == typeid(std::pmr::string))
        return {"string", {}, {}};
    if (n == typeid(CString))
        return {"cstring", {t.nullable() ? "nullable" : "nonnull"}, {}};
    if (n == typeid(bool))
        return {"bool", {}, {}};
    if (n == typeid(float))
        return {"float", {"ieee754", "32"}, {}};
    if (n == typeid(double))
        return {"float", {"ieee754", "64"}, {}};
    // Identify physical signedness and width without writing native RTTI names.
    auto integer = [&]<class T>() -> std::optional<BinaryTypeLayout> {
        if (n != typeid(T))
            return std::nullopt;
        return BinaryTypeLayout{
            "integer",
            {std::is_signed_v<T> ? "signed" : "unsigned", std::to_string(sizeof(T) * 8)},
            {}};
    };
    for (auto v :
         {integer.template operator()<char>(), integer.template operator()<signed char>(),
          integer.template operator()<unsigned char>(), integer.template operator()<short>(),
          integer.template operator()<unsigned short>(), integer.template operator()<int>(),
          integer.template operator()<unsigned int>(), integer.template operator()<long>(),
          integer.template operator()<unsigned long>(), integer.template operator()<long long>(),
          integer.template operator()<unsigned long long>()})
        if (v)
            return std::move(*v);
    throw Error("no stable binary description for property type; configure describe_type");
}

// The initial lossless recovery profile intentionally admits only the
// standard revision-1 framed dictionary encoding. Custom codec state requires its
// own explicit capture/replay contract before it can participate.
enum class RecoveryDocumentKind { tree, graph, direct_object };
struct RecoveryProvenance final : OpaqueStreamProvenance {
    RecoveryDocumentKind kind = RecoveryDocumentKind::tree;
    memory::Vector<std::string> strings;
    memory::Vector<BinaryClassLayout> classes;
    bool legacy_resource_names{};
};
// Direct bodies do not own the external object identity map. An opaque
// object or reference-shaped value might hide an ID that is not resolvable
// from the bytes alone. Only reference-independent standard shapes can be
// retained in this mode until a typed reference/provenance codec exists.
inline bool direct_opaque_shape(const BinaryTypeLayout& type, std::size_t depth) {
    if (!depth)
        return false;
    if (type.tag == "array" || type.tag == "sequence" || type.tag == "optional" ||
        type.tag == "map" || type.tag == "bitfield" || type.tag == "member")
        return std::all_of(type.children.begin(), type.children.end(), [&](const auto& child) {
            return direct_opaque_shape(child, depth - 1);
        });
    return type.children.empty() &&
           (type.tag == "integer" || type.tag == "float" || type.tag == "bool" ||
            type.tag == "string" || type.tag == "cstring" || type.tag == "named-enum" ||
            type.tag == "resource-name" || type.tag == "bytes" || type.tag == "image-v1");
}
inline bool supports_recovery(const BinaryConfiguration& f, const Context& c) {
    const auto d = BinaryConfiguration::dictionary();
    return f.magic == d.magic && f.revision == d.revision && f.sections == d.sections &&
           f.strings == d.strings && !f.class_names && !f.schema_strings && !f.enum_names &&
           !f.resource_names && f.string_offsets == d.string_offsets && f.indices == d.indices &&
           f.collection_counts == d.collection_counts && f.integers == d.integers &&
           f.references == d.references && f.schemas == d.schemas && f.framing == d.framing &&
           f.evolution == d.evolution && !f.describe_type && !f.custom_components() &&
           f.extra_sections.empty() && f.section_order.empty() && !c.format_state.has_value() &&
           !dynamic_property_schema();
}
// Shared dictionary index: deduplication and stable encounter-order identities
// are independent of the entry's representation and physical section layout.
class Session final : public BinaryDocumentSession, public StreamStringPool {
    const BinaryConfiguration& f_;
    memory::Vector<std::size_t> offsets_;
    std::string blob_;
    StreamDictionary<memory::String, memory::StringHash, std::equal_to<>> strings_;
    memory::Vector<BinaryClassLayout> classes_;
    memory::Vector<BinaryPropertyLayout> dynamic_types_;
    StreamDictionary<std::string> class_ids_;
    memory::UnorderedMap<const CClassInfo*, std::size_t> registered_;
    memory::UnorderedMap<const CClassInfo*, memory::Vector<std::string>> plans_;
    std::stringbuf class_buffer_;
    std::size_t class_remaining_;
    detail::LimitedOutput class_limit_;
    std::ostream class_out_;
    const StreamIndexCodec& index_;
    const StreamIndexCodec& collection_;
    const StreamFieldCodec& framing_;
    StreamSectionStates extra_states_;
    StreamValueSession values_;
    std::shared_ptr<const RecoveryProvenance> recovery_;
    bool writing_recovery_ = false;
    bool captured_opaque_ = false;

    void put_index(std::ostream& s, std::size_t n) const {
        index_.write(s, n);
    }
    std::size_t get_index(std::istream& s) const {
        return index_.read(s);
    }
    std::size_t count(std::istream& s, const Context& c) const {
        auto n = get_index(s);
        if (n > c.max_collection)
            throw Error("binary dictionary collection limit exceeded");
        return n;
    }
    std::size_t intern(std::string_view value, const Context& c) {
        if (value.size() > c.max_string)
            throw Error("binary string limit exceeded");
        if (auto found = strings_.find(value))
            return *found;
        if (offsets_.size() >= c.max_collection || value.size() > c.max_graph_bytes - blob_.size())
            throw Error("binary string dictionary budget exceeded");
        auto id = strings_.append(memory::String(value), c.max_collection);
        offsets_.push_back(blob_.size());
        blob_.append(value);
        return id;
    }
    std::string_view string_at(std::size_t id) const {
        if (id >= offsets_.size())
            throw Error("invalid binary string index");
        auto start = offsets_[id];
        auto end = id + 1 == offsets_.size() ? blob_.size() : offsets_[id + 1];
        return std::string_view(blob_).substr(start, end - start);
    }
    void shape_write(std::ostream& out, const BinaryTypeLayout& t, const Context& c,
                     std::size_t depth) {
        if (!depth || t.tag.empty() || t.settings.size() > c.max_collection ||
            t.children.size() > c.max_collection)
            throw Error("invalid binary type description");
        write_string(out, t.tag, c, BinaryStringRole::schema);
        put_index(out, t.settings.size());
        for (auto& setting : t.settings)
            write_string(out, setting, c, BinaryStringRole::schema);
        put_index(out, t.children.size());
        for (auto& child : t.children)
            shape_write(out, child, c, depth - 1);
    }
    BinaryTypeLayout shape_read(std::istream& in, const Context& c, std::size_t depth) {
        if (!depth)
            throw Error("binary type description depth exceeded");
        BinaryTypeLayout t{read_string(in, c, BinaryStringRole::schema), {}, {}};
        if (t.tag.empty())
            throw Error("empty binary type tag");
        auto n = count(in, c);
        for (std::size_t i = 0; i < n; ++i)
            t.settings.push_back(read_string(in, c, BinaryStringRole::schema));
        n = count(in, c);
        for (std::size_t i = 0; i < n; ++i)
            t.children.push_back(shape_read(in, c, depth - 1));
        return t;
    }
    memory::Vector<BinaryPropertyLayout> own_fields(const CClassInfo& cls, const Context& c) {
        auto selected = detail::fields(cls, c);
        auto inherited = cls.parent() ? detail::fields(*cls.parent(), c).size() : 0;
        if (selected.size() > c.max_collection)
            throw Error("binary property count exceeded");
        memory::Vector<BinaryPropertyLayout> result;
        for (std::size_t i = inherited; i < selected.size(); ++i) {
            auto& field = selected[i];
            auto& type = field.adapter ? *field.adapter->type : field.property->type();
            result.push_back({std::string(field.name), describe(type, f_, c, c.max_depth)});
        }
        return result;
    }
    void emit_class(const BinaryClassLayout& entry, const Context& c) {
        write_string(class_out_, entry.name, c, BinaryStringRole::class_name);
        put_index(class_out_, entry.parent ? *entry.parent + 1 : 0);
        put_index(class_out_, entry.properties.size());
        for (auto& p : entry.properties) {
            write_string(class_out_, p.name, c, BinaryStringRole::schema);
            shape_write(class_out_, p.type, c, c.max_depth);
        }
        if (!class_out_)
            throw Error("binary class dictionary byte limit exceeded");
    }
    std::size_t register_class(const CClassInfo& cls, const Context& c, std::size_t depth) {
        if (!depth)
            throw Error("binary class inheritance depth exceeded");
        if (auto i = registered_.find(&cls); i != registered_.end())
            return i->second;
        std::optional<std::size_t> parent;
        if (cls.parent())
            parent = register_class(*cls.parent(), c, depth - 1);
        auto name = class_name(cls, c);
        if (auto existing = class_ids_.find(name);
            existing && writing_recovery_ && *existing < recovery_->classes.size()) {
            if (classes_[*existing].parent != parent)
                throw Error("retained binary class parent mismatch");
            (void)read_order(cls, c);
            registered_.emplace(&cls, *existing);
            return *existing;
        }
        if (name.empty() || class_ids_.find(name) || classes_.size() >= c.max_collection)
            throw Error("invalid or duplicate binary class name");
        auto id = classes_.size();
        classes_.push_back({name, parent, own_fields(cls, c)});
        (void)class_ids_.append(name, c.max_collection);
        registered_.emplace(&cls, id);
        emit_class(classes_.back(), c);
        return id;
    }
    std::uint32_t version(std::string_view name, const Context& c) const {
        if (f_.class_version)
            return f_.class_version(known_class(name, c));
        auto i = f_.class_versions.find(std::string(name));
        if (i == f_.class_versions.end())
            throw Error("missing external binary class version: " + std::string(name));
        return i->second;
    }
    const CClassInfo& known_class(std::string_view name, const Context& c) const {
        auto p = detail::graph_class(name, format<Binary>(), c);
        if (!p)
            throw Error("unknown binary class: " + std::string(name));
        return *p;
    }
    void flatten_impl(std::size_t id, memory::Vector<const BinaryPropertyLayout*>& fields,
                      memory::UnorderedSet<std::string_view>& names, const Context& c,
                      std::size_t depth) const {
        if (!depth)
            throw Error("binary class inheritance depth exceeded");
        auto& cls = classes_.at(id);
        if (cls.parent)
            flatten_impl(*cls.parent, fields, names, c, depth - 1);
        for (auto& p : cls.properties) {
            if (fields.size() >= c.max_collection)
                throw Error("binary class field count exceeded");
            if (!names.insert(p.name).second)
                throw Error("duplicate inherited binary property name");
            fields.push_back(&p);
        }
    }
    void flatten(std::size_t id, memory::Vector<const BinaryPropertyLayout*>& fields,
                 const Context& c, std::size_t depth) const {
        memory::UnorderedSet<std::string_view> names;
        flatten_impl(id, fields, names, c, depth);
    }

public:
    Session(const BinaryConfiguration& f, const CompiledStreamValues& plan,
            const SectionLayout& layout, const StreamIndexCodec& index,
            const StreamIndexCodec& collection, const StreamFieldCodec& framing,
            StreamDirection direction, const Context& limits)
        : f_(f), class_remaining_(limits.max_graph_bytes),
          class_limit_(&class_buffer_, class_remaining_), class_out_(&class_limit_), index_(index),
          collection_(collection), framing_(framing),
          values_(plan, {f.uses_string_dictionary() ? this : nullptr, &index_, &extra_states_}) {
        for (std::size_t i = 0; i < f.extra_sections.size(); ++i)
            extra_states_.add(layout.extra_names[i],
                              f.extra_sections[i]->create(direction, limits));
    }
    std::string encode_extra(std::string_view name, const Context& c) {
        std::stringbuf buffer;
        auto remaining = c.max_graph_bytes;
        detail::LimitedOutput limited(&buffer, remaining);
        std::ostream out(&limited);
        extra_states_.at(name).write(out, c, values_.services());
        if (!out)
            throw Error("invalid custom stream section");
        return std::move(buffer).str();
    }
    void decode_extra(std::string_view name, const std::string& bytes, const Context& c) {
        std::istringstream in(bytes);
        extra_states_.at(name).read(in, c, values_.services());
        require_end(in);
    }
    const StreamValueSession& values() const noexcept {
        return values_;
    }
    std::size_t intern_string(std::string_view value, const Context& c) override {
        return intern(value, c);
    }
    std::string_view lookup_string(std::size_t id) const override {
        return string_at(id);
    }
    BinaryIntegerEncoding integer_encoding() const noexcept override {
        return f_.integers;
    }
    bool requires_document_end() const noexcept override {
        return !f_.magic.empty();
    }
    void write_count(std::ostream& out, std::size_t n) override {
        collection_.write(out, n);
    }
    std::size_t read_count(std::istream& in) override {
        return collection_.read(in);
    }
    void write_reference(std::ostream& out, std::string_view id, const Context& c) override {
        if (f_.references == BinaryReferenceEncoding::numeric)
            put_index(out, detail::address_identity(id));
        else if (c.object_identity == ObjectIdentityEncoding::address32)
            Codec<std::uint32_t, Binary>::write(out, detail::address_identity(id), c);
        else
            write_string(out, id, c);
    }
    std::string read_reference(std::istream& in, const Context& c) override {
        if (f_.references == BinaryReferenceEncoding::numeric ||
            c.object_identity == ObjectIdentityEncoding::address32) {
            auto n = f_.references == BinaryReferenceEncoding::numeric
                         ? get_index(in)
                         : Codec<std::uint32_t, Binary>::read(in, c);
            return n ? std::to_string(n) : std::string{};
        }
        return read_string(in, c);
    }
    void write_string(std::ostream& out, std::string_view value, const Context& c,
                      BinaryStringRole role = BinaryStringRole::value) override {
        values_.write_string(out, value, c, role);
    }
    std::string read_string(std::istream& in, const Context& c,
                            BinaryStringRole role = BinaryStringRole::value) override {
        return values_.read_string(in, c, role);
    }
    void write_class(std::ostream& out, std::string_view name, const Context& c) override {
        if (f_.schemas == BinarySchemaSource::embedded) {
            put_index(out,
                      name.empty() ? 0 : register_class(known_class(name, c), c, c.max_depth) + 1);
        } else {
            write_string(out, name, c, BinaryStringRole::class_name);
            if (!name.empty() && f_.schemas == BinarySchemaSource::versioned_external)
                put_index(out, version(name, c));
        }
    }
    std::string read_class(std::istream& in, const Context& c) override {
        if (f_.schemas == BinarySchemaSource::embedded) {
            auto id = get_index(in);
            if (!id)
                return {};
            if (id > classes_.size())
                throw Error("invalid binary class index");
            return classes_[id - 1].name;
        }
        auto name = read_string(in, c, BinaryStringRole::class_name);
        if (!name.empty() && f_.schemas == BinarySchemaSource::versioned_external &&
            get_index(in) != version(name, c))
            throw Error("external binary class version mismatch: " + name);
        return name;
    }
    void register_object(const CClassInfo& cls, const Context& c) override {
        if (f_.schemas == BinarySchemaSource::embedded)
            (void)register_class(cls, c, c.max_depth);
    }
    const memory::Vector<std::string>* read_order(const CClassInfo& cls,
                                                  const Context& c) override {
        if (f_.schemas != BinarySchemaSource::embedded)
            return nullptr;
        if (auto i = plans_.find(&cls); i != plans_.end())
            return &i->second;
        auto name = class_name(cls, c);
        auto found = class_ids_.find(name);
        if (!found)
            throw Error("missing binary class definition: " + name);
        auto id = *found;
        // Compare inheritance before accepting an otherwise matching flat layout.
        auto parent = classes_[id].parent;
        auto current = cls.parent();
        while (parent && current) {
            if (classes_[*parent].name != class_name(*current, c))
                throw Error("binary class parent mismatch");
            parent = classes_[*parent].parent;
            current = current->parent();
        }
        if (parent || current)
            throw Error("binary class inheritance mismatch");
        memory::Vector<const BinaryPropertyLayout*> stored;
        flatten(id, stored, c, c.max_depth);
        auto native = detail::fields(cls, c);
        memory::Vector<std::string> order;
        for (auto p : stored) {
            auto i = std::find_if(native.begin(), native.end(),
                                  [&](auto& field) { return field.name == p->name; });
            if (i == native.end()) {
                if (f_.evolution != BinarySchemaEvolution::compatible ||
                    framing_.skipping() != StreamFieldSkipping::supported ||
                    (c.unknown_fields != UnknownFieldPolicy::ignore && !writing_recovery_ &&
                     !(recovery_ && c.unknown_fields == UnknownFieldPolicy::preserve)))
                    throw Error("unrecognized binary property: " + p->name);
                if (recovery_ && recovery_->kind == RecoveryDocumentKind::direct_object &&
                    !direct_opaque_shape(p->type, c.max_depth))
                    throw Error("opaque direct-object field may depend on external identities: " +
                                p->name);
            } else {
                auto& type = i->adapter ? *i->adapter->type : i->property->type();
                if (p->type != describe(type, f_, c, c.max_depth))
                    throw Error("incompatible binary property type: " + p->name);
            }
            order.push_back(p->name);
        }
        if (f_.evolution == BinarySchemaEvolution::exact &&
            (native.size() != order.size() ||
             !std::equal(native.begin(), native.end(), order.begin(),
                         [](auto& field, auto& n) { return field.name == n; })))
            throw Error("exact binary property layout mismatch");
        auto [i, inserted] = plans_.emplace(&cls, std::move(order));
        (void)inserted;
        return &i->second;
    }
    void prepare_recovery(const Context& c, RecoveryDocumentKind kind) {
        if (!supports_recovery(f_, c))
            throw Error(
                "configured binary recovery requires the default framed dictionary profile");
        auto state = memory::make_shared<RecoveryProvenance>();
        for (std::size_t i = 0; i < offsets_.size(); ++i)
            state->strings.emplace_back(string_at(i));
        state->classes = classes_;
        state->legacy_resource_names = c.legacy_resource_name_domain;
        state->kind = kind;
        recovery_ = std::move(state);
    }
    void seed_recovery(std::shared_ptr<const OpaqueStreamProvenance> state, const Context& c,
                       RecoveryDocumentKind kind) {
        if (!state)
            return;
        recovery_ = std::dynamic_pointer_cast<const RecoveryProvenance>(std::move(state));
        if (!recovery_ || !supports_recovery(f_, c) || recovery_->kind != kind ||
            recovery_->legacy_resource_names != c.legacy_resource_name_domain)
            throw Error("incompatible binary recovery provenance");
        writing_recovery_ = true;
        for (const auto& str : recovery_->strings)
            (void)intern(str, c);
        if (recovery_->classes.size() > c.max_collection)
            throw Error("retained binary class count exceeded");
        for (const auto& cls : recovery_->classes) {
            (void)class_ids_.append(cls.name, c.max_collection);
            classes_.push_back(cls);
            if (cls.properties.size() > c.max_collection)
                throw Error("retained binary field count exceeded");
            memory::Vector<const BinaryPropertyLayout*> fields;
            flatten(classes_.size() - 1, fields, c, c.max_depth);
            emit_class(classes_.back(), c);
        }
    }
    std::shared_ptr<const OpaqueStreamProvenance> opaque_provenance() const override {
        return recovery_;
    }
    std::string_view opaque_format_id() const noexcept override {
        return "LO6B:1";
    }
    std::shared_ptr<const OpaqueStreamProvenance> captured_provenance() const noexcept {
        return captured_opaque_ ? recovery_ : nullptr;
    }
    bool accepts_opaque(const GenericData& data) const noexcept override {
        return writing_recovery_ && data.stream_provenance == recovery_ &&
               data.format == opaque_format_id() && !data.unknown_class_name &&
               data.graph_identity_context == (recovery_->kind == RecoveryDocumentKind::graph);
    }
    GenericValue capture_opaque(std::istream& in, const Context& c) override {
        if (!recovery_ || writing_recovery_)
            throw Error("binary opaque capture unavailable");
        GenericValue value;
        value.kind = GenericValue::Kind::fragment;
        read_payload(in, c, [&](std::istream& source) {
            for (auto ch = source.rdbuf()->sbumpc(); ch != EOF; ch = source.rdbuf()->sbumpc()) {
                if (value.spelling.size() >= c.max_graph_bytes)
                    throw Error("opaque binary field byte limit exceeded");
                value.spelling.push_back(static_cast<char>(ch));
            }
        });
        captured_opaque_ = true;
        return value;
    }
    const memory::Vector<std::string>* write_order(const CObject& object,
                                                   const Context& c) override {
        if (!writing_recovery_)
            return nullptr;
        auto id = class_ids_.find(class_name(object.class_info(), c));
        if (!id || *id >= recovery_->classes.size())
            return nullptr;
        return read_order(object.class_info(), c);
    }
    void attach_root_provenance(CObject& root) const {
        if (!captured_opaque_ || root.generic_data())
            return;
        auto data = std::make_unique<GenericData>();
        data->format = opaque_format_id();
        data->stream_provenance = recovery_;
        root.replace_generic_data(std::move(data));
    }
    void write_payload(std::ostream& out, const Context& c,
                       const std::function<void(std::ostream&)>& value) override {
        unsigned invoked = 0;
        framing_.write(out, c, [&](std::ostream& target) {
            if (++invoked != 1)
                throw Error("field codec repeated write continuation");
            value(target);
        });
        if (invoked != 1 || !out)
            throw Error("field codec failed to write a complete value");
    }
    void read_payload(std::istream& in, const Context& c,
                      const std::function<void(std::istream&)>& value) override {
        unsigned invoked = 0;
        framing_.read(in, c, [&](std::istream& source) {
            if (++invoked != 1)
                throw Error("field codec repeated read continuation");
            value(source);
        });
        if (invoked != 1 || !in)
            throw Error("field codec failed to read a complete value");
    }
    void skip_payload(std::istream& in, const Context& c) override {
        if (framing_.skipping() != StreamFieldSkipping::supported)
            throw Error("cannot skip unframed binary field");
        framing_.skip(in, c);
        if (!in)
            throw Error("field codec failed to skip a value");
    }
    std::string encode_classes(const Context& c) {
        std::stringbuf buffer;
        auto remaining = c.max_graph_bytes;
        detail::LimitedOutput bounded(&buffer, remaining);
        std::ostream out(&bounded);
        put_index(out, classes_.size());
        detail::literal(out, std::move(class_buffer_).str());
        auto schema = dynamic_property_schema();
        auto types = schema ? schema->types() : std::span<const DynamicPropertyType>{};
        if (types.size() > c.max_collection)
            throw Error("binary dynamic type count exceeded");
        put_index(out, types.size());
        for (auto& t : types) {
            write_string(out, t.tag, c, BinaryStringRole::schema);
            shape_write(out, describe(*t.type, f_, c, c.max_depth), c, c.max_depth);
        }
        if (!out)
            throw Error("binary class dictionary byte limit exceeded");
        return std::move(buffer).str();
    }
    std::string encode_strings(const Context& c) const {
        auto width = f_.string_offsets == BinaryOffsetEncoding::fixed32 ? 4u : 8u;
        if (offsets_.size() >= c.max_graph_bytes / width ||
            blob_.size() > c.max_graph_bytes - (offsets_.size() + 1) * width)
            throw Error("binary string dictionary byte limit exceeded");
        std::ostringstream out;
        // N starts plus terminal offset. Equal adjacent offsets encode empty strings.
        put_index(out, offsets_.size());
        auto put_offset = [&](std::size_t offset) {
            if (width == 4) {
                if (offset > UINT32_MAX)
                    throw Error("32-bit string offset overflow");
                detail::fixed_write(out, static_cast<std::uint32_t>(offset));
            } else
                detail::fixed_write(out, static_cast<std::uint64_t>(offset));
        };
        for (auto offset : offsets_)
            put_offset(offset);
        put_offset(blob_.size());
        detail::literal(out, blob_);
        return std::move(out).str();
    }
    void decode_strings(std::string_view bytes, const Context& c) {
        std::istringstream in{std::string(bytes)};
        auto n = count(in, c);
        auto width = f_.string_offsets == BinaryOffsetEncoding::fixed32 ? 4u : 8u;
        if (n >= bytes.size() / width)
            throw Error("truncated binary string directory");
        auto get_offset = [&]() -> std::uint64_t {
            return width == 4 ? detail::fixed_read<std::uint32_t>(in)
                              : detail::fixed_read<std::uint64_t>(in);
        };
        for (std::size_t i = 0; i < n; ++i) {
            auto offset = get_offset();
            if (offset > bytes.size() || (i ? offset < offsets_.back() : offset != 0))
                throw Error("invalid binary string offset");
            offsets_.push_back(static_cast<std::size_t>(offset));
        }
        auto end = get_offset();
        if (end > bytes.size() || (n ? end < offsets_.back() : end != 0))
            throw Error("invalid terminal string offset");
        blob_ = bytes_read(in, static_cast<std::size_t>(end), c.max_graph_bytes);
        require_end(in);
        memory::UnorderedSet<std::string_view> unique;
        for (std::size_t i = 0; i < n; ++i) {
            auto v = string_at(i);
            if (v.size() > c.max_string || !unique.insert(v).second)
                throw Error("invalid or duplicate pooled string");
        }
    }
    void decode_classes(std::string_view bytes, const Context& c, bool dynamic_enabled) {
        std::istringstream in{std::string(bytes)};
        auto n = count(in, c);
        for (std::size_t i = 0; i < n; ++i) {
            auto name = read_string(in, c, BinaryStringRole::class_name);
            auto parent = get_index(in);
            if (name.empty() || parent > i)
                throw Error("invalid binary class definition");
            (void)class_ids_.append(name, c.max_collection);
            BinaryClassLayout cls{std::move(name),
                                  parent ? std::optional<std::size_t>(parent - 1) : std::nullopt,
                                  {}};
            auto size = count(in, c);
            for (std::size_t j = 0; j < size; ++j) {
                auto field = read_string(in, c, BinaryStringRole::schema);
                if (field.empty() || (dynamic_enabled && field == dynamic_section_name))
                    throw Error("invalid binary field name");
                cls.properties.push_back({std::move(field), shape_read(in, c, c.max_depth)});
            }
            classes_.push_back(std::move(cls));
            memory::Vector<const BinaryPropertyLayout*> flattened;
            flatten(i, flattened, c, c.max_depth);
        }
        auto types = count(in, c);
        memory::UnorderedSet<std::string> tags;
        for (std::size_t i = 0; i < types; ++i) {
            auto tag = read_string(in, c, BinaryStringRole::schema);
            if (tag.empty() || !tags.insert(tag).second)
                throw Error("invalid binary dynamic type tag");
            dynamic_types_.push_back({std::move(tag), shape_read(in, c, c.max_depth)});
        }
        if (!dynamic_enabled && !dynamic_types_.empty())
            throw Error("unexpected binary dynamic vocabulary");
        require_end(in);
    }
    void validate_dynamic_types(const Context& c) const {
        auto schema = dynamic_property_schema();
        for (auto& t : dynamic_types_) {
            auto native = schema ? schema->find(t.name) : nullptr;
            if (!native || t.type != describe(*native->type, f_, c, c.max_depth))
                throw Error("incompatible binary dynamic property type: " + t.name);
        }
        if (f_.evolution == BinarySchemaEvolution::exact && schema &&
            schema->types().size() != dynamic_types_.size())
            throw Error("exact binary dynamic type vocabulary mismatch");
    }
    BinaryDocumentInfo info() const {
        BinaryDocumentInfo result;
        for (std::size_t i = 0; i < offsets_.size(); ++i)
            result.strings.emplace_back(string_at(i));
        result.classes = classes_;
        result.dynamic_types = dynamic_types_;
        return result;
    }
};
} // namespace binary_detail

// Immutable validated format configuration; every operation owns its session.
// Legacy format<Binary>() remains byte-compatible while this format is qualified.
class CompiledBinaryFormat {
    enum class DocumentMode { graph, tree, forest, direct_object };
    BinaryConfiguration f_;
    CompiledStreamValues values_;
    binary_detail::SectionLayout layout_;
    std::shared_ptr<const StreamIndexCodec> index_, collection_;
    std::shared_ptr<const StreamFieldCodec> framing_;
    std::shared_ptr<const StreamCollectionCodec> property_collections_;
    std::shared_ptr<const StreamBinaryHeaderCodec> header_;
    std::size_t header_size_{};
    std::size_t header_size() const noexcept {
        return header_size_;
    }
    static void fresh(const Context& c) {
        if (c.binary_document || c.stream_values || c.stream_collections ||
            c.stream_graph_envelope || c.stream_text_syntax)
            throw Error("nested configured binary document session");
    }
    static binary_detail::RecoveryDocumentKind recovery_kind(DocumentMode mode) {
        using Kind = binary_detail::RecoveryDocumentKind;
        switch (mode) {
        case DocumentMode::graph:
            return Kind::graph;
        case DocumentMode::direct_object:
            return Kind::direct_object;
        case DocumentMode::tree:
        case DocumentMode::forest:
            return Kind::tree;
        }
        throw Error("invalid document mode");
    }
    static std::shared_ptr<const OpaqueStreamProvenance> root_provenance(const CObject& root) {
        return root.generic_data() ? root.generic_data()->stream_provenance : nullptr;
    }
    static std::shared_ptr<const OpaqueStreamProvenance>
    forest_provenance(std::span<const CObject* const> roots) {
        std::shared_ptr<const OpaqueStreamProvenance> state;
        for (auto* root : roots) {
            if (!root)
                throw Error("null tree section root");
            auto current = root_provenance(*root);
            if (current && state && current != state)
                throw Error("mixed binary recovery provenance");
            if (current)
                state = std::move(current);
        }
        return state;
    }
    template <class Write>
    void write_document(std::ostream& out, const Context& options, DocumentMode mode, Write write,
                        std::shared_ptr<const OpaqueStreamProvenance> provenance = {}) const {
        fresh(options);
        binary_detail::Session session(f_, values_, layout_, *index_, *collection_, *framing_,
                                       StreamDirection::write, options);
        Context c = options;
        if (provenance && mode == DocumentMode::direct_object)
            detail::graph_context(c);
        session.seed_recovery(std::move(provenance), c, recovery_kind(mode));
        c.binary_document = &session;
        c.stream_values = &session.values();
        c.stream_collections = property_collections_.get();
        c.stream_graph_envelope = f_.graph_envelope.get();
        memory::Vector<std::string> sections(3 + f_.extra_sections.size());
        std::stringbuf buffer;
        auto remaining = c.max_graph_bytes;
        detail::LimitedOutput bounded(&buffer, remaining);
        std::ostream payload(&bounded);
        write(payload, c);
        if (!payload)
            throw Error("configured binary object byte budget exceeded");
        sections[2] = std::move(buffer).str();
        if (f_.magic.empty()) {
            detail::literal(out, sections[2]);
            if (!out)
                throw Error("configured binary document write failed");
            return;
        }
        // Schemas may intern additional strings. Finalize them before the pool,
        // independent of physical section order; never revisit an object.
        for (auto i : layout_.plan.finalization_order()) {
            auto slot = layout_.slots[i];
            switch (slot) {
            case 2:
                break; // staged by the single traversal
            case 1:
                sections[1] = session.encode_classes(c);
                break;
            case 0:
                sections[0] = session.encode_strings(c);
                break;
            default:
                sections[slot] = session.encode_extra(layout_.extra_names[slot - 3], c);
                break;
            }
        }
        memory::Vector<std::uint64_t> offsets(sections.size());
        std::uint64_t total = header_size();
        for (auto slot : layout_.slots) {
            offsets[slot] = total;
            if (total > c.max_graph_bytes || sections[slot].size() > c.max_graph_bytes - total)
                throw Error("configured binary document byte budget exceeded");
            total += sections[slot].size();
        }
        StreamBinaryHeader header{f_.magic, f_.revision,
                                  binary_detail::flags(f_, mode == DocumentMode::graph, c) |
                                      (std::uint32_t(mode == DocumentMode::direct_object) << 25),
                                  std::move(offsets), total};
        // Stage and check the header before touching the destination, just like
        // the object payload. The component cannot overrun its declared extent.
        std::stringbuf header_buffer;
        auto header_remaining = header_size();
        detail::LimitedOutput header_limit(&header_buffer, header_remaining);
        std::ostream header_out(&header_limit);
        header_->write(header_out, header);
        if (!header_out || header_remaining)
            throw Error("binary header extent mismatch");
        detail::literal(out, std::move(header_buffer).str());
        for (auto slot : layout_.slots)
            detail::literal(out, sections[slot]);
        if (!out)
            throw Error("configured binary document write failed");
    }
    struct Parsed {
        std::string objects;
        BinaryDocumentInfo info;
    };
    Parsed parse(std::istream& in, binary_detail::Session& session, const Context& c,
                 std::optional<DocumentMode> mode) const {
        const bool inspect = !mode;
        const bool allow_empty_objects = inspect || mode == DocumentMode::forest;
        if (f_.magic.empty())
            throw Error("bare binary has no inspectable document header");
        if (c.max_graph_bytes < header_size())
            throw Error("binary header byte limit exceeded");
        detail::LimitedInput header_limit(in.rdbuf(), header_size());
        std::istream header_in(&header_limit);
        auto header = header_->read(header_in, f_.extra_sections.size());
        if (!header_in || header_limit.remaining() || header.magic != f_.magic ||
            header.revision != f_.revision)
            throw Error("invalid binary header, magic or revision");
        if (header.offsets.size() != 3 + f_.extra_sections.size())
            throw Error("binary header offset inventory mismatch");
        auto flags = header.flags;
        auto expected_flags =
            binary_detail::flags(f_, inspect ? bool(flags & 128) : mode == DocumentMode::graph, c) |
            (std::uint32_t(inspect ? bool(flags & (1u << 25)) : mode == DocumentMode::direct_object)
             << 25);
        if ((flags & 128) && (flags & (1u << 25)))
            throw Error("invalid binary document mode");
        constexpr std::uint32_t context_bits = (1u << 8) | (1u << 12) | (1u << 13);
        if ((flags ^ expected_flags) & ~(inspect ? context_bits : 0u))
            throw Error("binary document configuration or mode mismatch");
        auto offsets = std::move(header.offsets);
        auto total = header.total;
        if (total > c.max_graph_bytes || total < header_size())
            throw Error("binary document size limit exceeded");
        memory::Vector<std::string> sections(offsets.size());
        memory::Vector<bool> seen(offsets.size());
        std::uint64_t cursor = header_size();
        for (std::size_t j = 0; j < layout_.slots.size(); ++j) {
            auto i = layout_.slots[j];
            auto end = j + 1 == layout_.slots.size() ? total : offsets[layout_.slots[j + 1]];
            if (offsets[i] != cursor || end < cursor || end > total ||
                (end == cursor && i < 3 && !(allow_empty_objects && i == 2 && !(flags & 128))))
                throw Error("invalid binary section offsets");
            auto size = static_cast<std::size_t>(end - cursor);
            if (inspect && i == 2) {
                std::array<char, 4096> scratch{};
                while (size) {
                    auto chunk = std::min(size, scratch.size());
                    if (!in.read(scratch.data(), static_cast<std::streamsize>(chunk)))
                        throw Error("truncated binary object section");
                    size -= chunk;
                }
            } else
                sections[i] = binary_detail::bytes_read(in, size, c.max_graph_bytes);
            cursor = end;
            seen[i] = true;
        }
        for (std::size_t i = 0; i < offsets.size(); ++i)
            if (!seen[i] && offsets[i])
                throw Error("unexpected binary section offset");
        for (auto i : layout_.plan.read_order()) {
            auto slot = layout_.slots[i];
            switch (slot) {
            case 0:
                session.decode_strings(sections[0], c);
                break;
            case 1:
                session.decode_classes(sections[1], c, bool(flags & (1u << 8)));
                if (!inspect)
                    session.validate_dynamic_types(c);
                break;
            case 2:
                break; // reconstruction after schema preparation
            default:
                session.decode_extra(layout_.extra_names[slot - 3], sections[slot], c);
                break;
            }
        }
        BinaryDocumentInfo info;
        if (inspect)
            info = session.info();
        std::copy_n(offsets.begin(), 3, info.section_offsets.begin());
        if (inspect)
            for (std::size_t i = 3; i < offsets.size(); ++i)
                info.extra_section_offsets.emplace(layout_.extra_names[i - 3], offsets[i]);
        info.size = total;
        return {std::move(sections[2]), std::move(info)};
    }

public:
    explicit CompiledBinaryFormat(BinaryConfiguration f)
        : f_(std::move(f)),
          values_(binary_detail::value_configuration(f_), StreamDocumentKind::binary,
                  f_.uses_string_dictionary() ? StreamPoolAvailability::available
                                              : StreamPoolAvailability::absent),
          layout_(binary_detail::section_layout(f_, values_)),
          index_(f_.index_component ? f_.index_component
                                    : binary_detail::index_component(f_.indices)),
          collection_(f_.count_component ? f_.count_component
                                         : binary_detail::index_component(f_.collection_counts)),
          framing_(f_.field_component                             ? f_.field_component
                   : f_.framing == BinaryFieldFraming::positional ? positional_field()
                                                                  : length_framed_field(index_)),
          property_collections_(f_.collection_component ? f_.collection_component
                                                        : counted_collection(collection_)),
          header_(f_.header_component ? f_.header_component : default_binary_header()) {
        binary_detail::validate(f_);
        require_stream_representation(header_->representation(), StreamDocumentKind::binary);
        if (!f_.magic.empty()) {
            header_size_ = header_->extent(f_.extra_sections.size());
            if (!header_size_)
                throw Error("sectioned binary header requires a nonzero extent");
        }
        require_stream_representation(index_->representation(), StreamDocumentKind::binary);
        require_stream_representation(collection_->representation(), StreamDocumentKind::binary);
        require_stream_representation(framing_->representation(), StreamDocumentKind::binary);
        require_stream_representation(property_collections_->representation(),
                                      StreamDocumentKind::binary);
        require_stream_boundary(property_collections_->boundary_contract(),
                                StreamBoundaryContext::consecutive_values);
        require_stream_index_boundary(index_->boundary_contract());
        require_stream_index_boundary(collection_->boundary_contract());
        require_stream_boundary(framing_->boundary_contract(),
                                StreamBoundaryContext::payload_frame);
        if (framing_->skipping() != StreamFieldSkipping::supported &&
            framing_->skipping() != StreamFieldSkipping::unsupported)
            throw Error("invalid field skipping capability");
        if (framing_->skipping() == StreamFieldSkipping::supported &&
            framing_->boundary_contract().kind == StreamBoundaryKind::delegated)
            throw Error("delegated field cannot advertise independent skipping");
        if (f_.extra_sections.empty() && values_.needs_pool() != f_.uses_string_dictionary())
            throw Error("binary string section does not match component dependencies");
        if (f_.graph_envelope)
            require_stream_representation(f_.graph_envelope->representation(),
                                          StreamDocumentKind::binary);
        detail::check_format(format<Binary>());
    }
    const BinaryConfiguration& configuration() const noexcept {
        return f_;
    }
    void write_graph(std::ostream& out, const CObject& root, const Context& c = {}) const {
        write_document(out, c, DocumentMode::graph, [&](auto& body, auto& options) {
            serialization::write_graph(body, root, format<Binary>(), options);
        });
    }
    void write_graph(std::ostream& out, const ObjectGraph& graph, const Context& c = {}) const {
        write_document(
            out, c, DocumentMode::graph,
            [&](auto& body, auto& options) {
                serialization::write_graph(body, graph, format<Binary>(), options);
            },
            graph.stream_provenance_);
    }
    ObjectGraph read_graph(std::istream& in, const Context& options = {}) const {
        fresh(options);
        binary_detail::Session session(f_, values_, layout_, *index_, *collection_, *framing_,
                                       StreamDirection::read, options);
        Context c = options;
        c.binary_document = &session;
        c.stream_values = &session.values();
        c.stream_collections = property_collections_.get();
        c.stream_graph_envelope = f_.graph_envelope.get();
        if (c.unknown_fields == UnknownFieldPolicy::preserve &&
            !binary_detail::supports_recovery(f_, c))
            throw Error(
                "configured binary recovery requires the default framed dictionary profile");
        if (f_.magic.empty())
            return serialization::read_graph(in, format<Binary>(), c);
        auto document = parse(in, session, c, DocumentMode::graph);
        if (c.unknown_fields == UnknownFieldPolicy::preserve)
            session.prepare_recovery(c, binary_detail::RecoveryDocumentKind::graph);
        std::istringstream body(std::move(document.objects));
        auto result = serialization::read_graph(body, format<Binary>(), c);
        binary_detail::require_end(body);
        result.stream_provenance_ = session.captured_provenance();
        return result;
    }
    ObjectGraph read_graph_strict(std::istream& in, const Context& options = {}) const {
        return read_graph(in, detail::strict_read_options(options));
    }
    void write_tree(std::ostream& out, const CObject& root, const Context& c = {}) const {
        write_document(
            out, c, DocumentMode::tree,
            [&](auto& body, auto& options) {
                serialization::write_tree(body, root, format<Binary>(), options);
            },
            root.generic_data() ? root.generic_data()->stream_provenance : nullptr);
    }
    std::shared_ptr<CObject>
    read_tree(std::istream& in, const Context& options = {},
              const CClassInfo& expected = CObject::static_class_info()) const {
        fresh(options);
        binary_detail::Session session(f_, values_, layout_, *index_, *collection_, *framing_,
                                       StreamDirection::read, options);
        Context c = options;
        c.binary_document = &session;
        c.stream_values = &session.values();
        c.stream_collections = property_collections_.get();
        c.stream_graph_envelope = f_.graph_envelope.get();
        if (c.unknown_fields == UnknownFieldPolicy::preserve &&
            !binary_detail::supports_recovery(f_, c))
            throw Error(
                "configured binary recovery requires the default framed dictionary profile");
        if (f_.magic.empty())
            return serialization::read_tree(in, format<Binary>(), c, expected);
        auto document = parse(in, session, c, DocumentMode::tree);
        if (c.unknown_fields == UnknownFieldPolicy::preserve)
            session.prepare_recovery(c, binary_detail::RecoveryDocumentKind::tree);
        std::istringstream body(std::move(document.objects));
        auto result = serialization::read_tree(body, format<Binary>(), c, expected);
        binary_detail::require_end(body);
        session.attach_root_provenance(*result);
        return result;
    }
    std::shared_ptr<CObject>
    read_tree_strict(std::istream& in, const Context& options = {},
                     const CClassInfo& expected = CObject::static_class_info()) const {
        return read_tree(in, detail::strict_read_options(options), expected);
    }
    std::string encode_tree_section(std::span<const CObject* const> roots,
                                    const Context& c = {}) const {
        std::ostringstream out;
        write_document(
            out, c, DocumentMode::forest,
            [&](auto& body, auto& options) {
                detail::literal(
                    body, serialization::encode_tree_section(roots, format<Binary>(), options));
            },
            forest_provenance(roots));
        return std::move(out).str();
    }
    memory::Vector<std::shared_ptr<CObject>>
    read_tree_section(std::istream& in, std::size_t size, const Context& options = {},
                      const CClassInfo& expected = CObject::static_class_info()) const {
        fresh(options);
        if (size > options.max_graph_bytes)
            throw Error("tree section byte limit exceeded");
        Context c = options;
        binary_detail::Session session(f_, values_, layout_, *index_, *collection_, *framing_,
                                       StreamDirection::read, options);
        c.binary_document = &session;
        c.stream_values = &session.values();
        c.stream_collections = property_collections_.get();
        c.stream_graph_envelope = f_.graph_envelope.get();
        if (c.unknown_fields == UnknownFieldPolicy::preserve &&
            !binary_detail::supports_recovery(f_, c))
            throw Error(
                "configured binary recovery requires the default framed dictionary profile");
        if (f_.magic.empty())
            return serialization::read_tree_section(in, size, format<Binary>(), c, expected);
        detail::LimitedInput limited(in.rdbuf(), size);
        std::istream bounded(&limited);
        auto document = parse(bounded, session, c, DocumentMode::forest);
        if (limited.remaining())
            throw Error("configured binary section extent mismatch");
        if (c.unknown_fields == UnknownFieldPolicy::preserve)
            session.prepare_recovery(c, binary_detail::RecoveryDocumentKind::tree);
        auto body_size = document.objects.size();
        std::istringstream body(std::move(document.objects));
        auto roots =
            serialization::read_tree_section(body, body_size, format<Binary>(), c, expected);
        for (auto& root : roots)
            session.attach_root_provenance(*root);
        return roots;
    }
    memory::Vector<std::shared_ptr<CObject>>
    read_tree_section_strict(std::istream& in, std::size_t size, const Context& options = {},
                             const CClassInfo& expected = CObject::static_class_info()) const {
        return read_tree_section(in, size, detail::strict_read_options(options), expected);
    }
    std::string encode_object(const CObject& object, const Context& c = {}) const {
        std::ostringstream out;
        write_document(
            out, c, DocumentMode::direct_object,
            [&](auto& body, auto& options) {
                if (!f_.magic.empty())
                    options.binary_document->write_class(
                        body, binary_detail::class_name(object.class_info(), options), options);
                serialization::write_object(body, object, format<Binary>(), options);
            },
            root_provenance(object));
        return std::move(out).str();
    }
    void read_object(std::istream& in, std::size_t size, CObject& object,
                     const Context& options = {}) const {
        fresh(options);
        if (size > options.max_graph_bytes)
            throw Error("object byte limit exceeded");
        if (object.class_info().recovery_only() ||
            (object.generic_data() && object.generic_data()->unknown_class_name))
            throw Error(
                "configured binary direct reconstruction requires an authoritative object class");
        Context c = options;
        if (c.unknown_fields == UnknownFieldPolicy::preserve) {
            detail::graph_context(c);
            if (!binary_detail::supports_recovery(f_, c))
                throw Error(
                    "configured binary recovery requires the default framed dictionary profile");
        }
        binary_detail::Session session(f_, values_, layout_, *index_, *collection_, *framing_,
                                       StreamDirection::read, c);
        c.binary_document = &session;
        c.stream_values = &session.values();
        c.stream_collections = property_collections_.get();
        c.stream_graph_envelope = f_.graph_envelope.get();
        detail::LimitedInput limited(in.rdbuf(), size);
        std::istream bounded(&limited);
        if (f_.magic.empty()) {
            detail::read_object_checked(bounded, object, format<Binary>(), c, [&] {
                if (limited.remaining())
                    throw Error("direct object extent mismatch");
            });
            return;
        }
        auto document = parse(bounded, session, c, DocumentMode::direct_object);
        if (limited.remaining())
            throw Error("configured binary object extent mismatch");
        if (c.unknown_fields == UnknownFieldPolicy::preserve)
            session.prepare_recovery(c, binary_detail::RecoveryDocumentKind::direct_object);
        std::istringstream body(std::move(document.objects));
        if (session.read_class(body, c) != binary_detail::class_name(object.class_info(), c))
            throw Error("direct binary object class mismatch");
        detail::read_object_checked(
            body, object, format<Binary>(), c, [&] { binary_detail::require_end(body); },
            [&] { session.attach_root_provenance(object); });
    }
    void read_object_strict(std::istream& in, std::size_t size, CObject& object,
                            const Context& options = {}) const {
        read_object(in, size, object, detail::strict_read_options(options));
    }
    BinaryDocumentInfo inspect(std::istream& in, const Context& c = {}) const {
        fresh(c);
        binary_detail::Session session(f_, values_, layout_, *index_, *collection_, *framing_,
                                       StreamDirection::read, c);
        return parse(in, session, c, std::nullopt).info;
    }
};
inline const CompiledBinaryFormat& default_binary_format() {
    static const CompiledBinaryFormat value(BinaryConfiguration::dictionary());
    return value;
}
} // namespace lo6rs::serialization
