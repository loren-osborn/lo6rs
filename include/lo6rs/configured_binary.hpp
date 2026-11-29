#pragma once
#include <lo6rs/graph.hpp>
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
    std::uint64_t size{};
};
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
    StringRepresentation representation(BinaryStringRole role) const noexcept {
        switch (role) {
        case BinaryStringRole::class_name: return class_names.value_or(strings);
        case BinaryStringRole::schema: return schema_strings.value_or(strings);
        case BinaryStringRole::enum_name: return enum_names.value_or(strings);
        case BinaryStringRole::resource_name: return resource_names.value_or(strings);
        default: return strings;
        }
    }
    bool uses_string_dictionary() const noexcept {
        return strings == StringRepresentation::dictionary || class_names == StringRepresentation::dictionary ||
               schema_strings == StringRepresentation::dictionary || enum_names == StringRepresentation::dictionary ||
               resource_names == StringRepresentation::dictionary;
    }
    static BinaryConfiguration dictionary() { return {}; }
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
inline constexpr std::uint64_t header_size = 44;
inline std::size_t slot(BinarySection s) {
    switch (s) {
    case BinarySection::strings: return 0;
    case BinarySection::classes: return 1;
    case BinarySection::objects: return 2;
    }
    throw Error("invalid binary section");
}
inline void validate(const BinaryConfiguration& f) {
    std::array<bool, 3> have{};
    for (auto s : f.sections) {
        auto i = slot(s);
        if (have[i]) throw Error("duplicate binary section");
        have[i] = true;
    }
    if (!have[2] || have[0] != f.uses_string_dictionary() ||
        have[1] != (f.schemas == BinarySchemaSource::embedded))
        throw Error("binary configuration has missing or unused sections");
    if ((!f.magic.empty() && f.magic.size() != 4) || (f.magic.empty() && f.sections.size() != 1))
        throw Error("binary dictionaries require a four-byte magic and section header");
    if (f.schemas == BinarySchemaSource::versioned_external &&
        (f.class_versions.empty() == !f.class_version))
        throw Error("versioned binary schema requires exactly one version map or provider");
    if (f.schemas != BinarySchemaSource::versioned_external &&
        (!f.class_versions.empty() || f.class_version))
        throw Error("unused external class-version configuration");
    if (f.schemas != BinarySchemaSource::embedded && f.evolution != BinarySchemaEvolution::exact)
        throw Error("external schema requires exact positional layout");
    for (auto mode : {f.strings, f.representation(BinaryStringRole::class_name),
                      f.representation(BinaryStringRole::schema), f.representation(BinaryStringRole::enum_name),
                      f.representation(BinaryStringRole::resource_name)}) {
        switch (mode) {
        case StringRepresentation::length32: case StringRepresentation::length_varuint:
        case StringRepresentation::terminated: case StringRepresentation::dictionary: break;
        default: throw Error("invalid string representation");
        }
    }
    if (f.string_offsets != BinaryOffsetEncoding::fixed32 && f.string_offsets != BinaryOffsetEncoding::fixed64)
        throw Error("invalid string offset encoding");
    switch (f.schemas) {
    case BinarySchemaSource::external: case BinarySchemaSource::versioned_external:
    case BinarySchemaSource::embedded: break;
    default: throw Error("invalid schema source");
    }
    auto valid_index = [](BinaryIndexEncoding e) { return e == BinaryIndexEncoding::fixed32 || e == BinaryIndexEncoding::varuint; };
    if (!valid_index(f.indices) || !valid_index(f.collection_counts))
        throw Error("invalid index or collection count encoding");
    if (f.integers != BinaryIntegerEncoding::fixed_little_endian && f.integers != BinaryIntegerEncoding::zigzag_varuint)
        throw Error("invalid integer encoding");
    if (f.references != BinaryReferenceEncoding::legacy_string && f.references != BinaryReferenceEncoding::numeric)
        throw Error("invalid reference encoding");
    if (f.framing != BinaryFieldFraming::positional && f.framing != BinaryFieldFraming::length_prefixed)
        throw Error("invalid field framing");
    if (f.evolution != BinarySchemaEvolution::exact && f.evolution != BinarySchemaEvolution::compatible)
        throw Error("invalid schema evolution policy");
}
inline std::uint32_t flags(const BinaryConfiguration& f, bool graph, const Context& c) {
    // Stable bit assignments within revision 1. Evolution policy is reader-local.
    return static_cast<std::uint32_t>(f.strings) |
           (static_cast<std::uint32_t>(f.indices) << 3) |
           (static_cast<std::uint32_t>(f.schemas) << 4) |
           (static_cast<std::uint32_t>(f.framing) << 6) |
           (std::uint32_t(graph) << 7) |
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
           (static_cast<std::uint32_t>(f.representation(BinaryStringRole::resource_name)) << 21);
}
inline void index_write(std::ostream& out, std::size_t n, BinaryIndexEncoding encoding) {
    if (n > UINT32_MAX) throw Error("binary index exceeds 32 bits");
    if (encoding == BinaryIndexEncoding::varuint)
        detail::var_write(out, static_cast<std::uint32_t>(n));
    else detail::fixed_write(out, static_cast<std::uint32_t>(n));
}
inline std::size_t index_read(std::istream& in, BinaryIndexEncoding encoding) {
    return encoding == BinaryIndexEncoding::varuint ? detail::var_read<std::uint32_t>(in)
                                                   : detail::fixed_read<std::uint32_t>(in);
}
inline std::size_t count_read(std::istream& in, BinaryIndexEncoding encoding, const Context& c) {
    auto n = index_read(in, encoding);
    if (n > c.max_collection) throw Error("binary dictionary collection limit exceeded");
    return n;
}
inline std::string bytes_read(std::istream& in, std::size_t n, std::size_t limit) {
    return detail::sized_string_read(in, n, limit, std::string{});
}
inline void require_end(std::istream& in) {
    if (!in || in.rdbuf()->sgetc() != EOF) throw Error("trailing or invalid binary section data");
}
inline std::string class_name(const CClassInfo& cls, const Context& c) {
    return std::string(detail::graph_class_name(cls, c).programmatic);
}
inline BinaryTypeLayout describe(const CType& t, const BinaryConfiguration& f,
                                 const Context& c, std::size_t depth) {
    if (!depth) throw Error("binary type description depth exceeded");
    if (f.describe_type)
        if (auto custom = f.describe_type(t)) return std::move(*custom);
    auto nested = [&](const CType* p) {
        if (!p) throw Error("incomplete binary type descriptor");
        return describe(*p, f, c, depth - 1);
    };
    auto child = [&](std::string tag, const CType* p) {
        return BinaryTypeLayout{std::move(tag), {}, {nested(p)}};
    };
    auto n = t.native_type();
    switch (t.kind()) {
    case TypeKind::array: {
        auto extent = t.fixed_extent();
        if (!extent) throw Error("array requires an explicit binary extent");
        return {"array", {std::to_string(*extent)}, {nested(t.element_type())}};
    }
    case TypeKind::sequence: return child("sequence", t.element_type());
    case TypeKind::optional: return child("optional", t.element_type());
    case TypeKind::associative: return {"map", {}, {nested(t.key_type()), nested(t.mapped_type())}};
    case TypeKind::enumeration: {
        BinaryTypeLayout result{"named-enum", {}, {}};
        for (auto& name : t.choices()) result.settings.emplace_back(name.programmatic);
        std::sort(result.settings.begin(), result.settings.end());
        return result;
    }
    case TypeKind::bitfield: {
        BinaryTypeLayout result{"bitfield", {std::to_string(t.size() * 8)}, {}};
        for (auto& m : t.bitfield_members()) {
            result.children.push_back({"member", {std::string(m.name.programmatic),
                std::to_string(m.offset), std::to_string(m.width)}, {nested(m.type.get())}});
        }
        return result;
    }
    case TypeKind::pointer: {
        if (auto cls = t.referenced_class()) {
            std::string kind;
            switch (t.object_reference_kind()) {
            case ObjectReferenceKind::borrowed: kind = "borrowed"; break;
            case ObjectReferenceKind::shared: kind = "shared"; break;
            case ObjectReferenceKind::weak: kind = "weak"; break;
            default: throw Error("unclassified object reference type");
            }
            return {"object-reference", {class_name(*cls, c), kind,
                t.nullable() ? "nullable" : "nonnull", t.pointee_const() ? "const" : "mutable"}, {}};
        }
        // A native pointer has no standard persistent representation.
        throw Error("native pointer requires a consumer binary type description");
    }
    case TypeKind::object:
        if (auto cls = t.referenced_class()) return {"object", {class_name(*cls, c)}, {}};
        break;
    case TypeKind::list_item:
        if (auto list = t.target_list()) return {"resource-name", {std::string(list->name().programmatic),
                                                t.nullable() ? "nullable" : "nonnull"}, {}};
        break;
    case TypeKind::blob: if (n == typeid(ByteBuffer)) return {"bytes", {}, {}}; break;
    case TypeKind::image: if (n == typeid(Image)) return {"image-v1", {}, {}}; break;
    default: break;
    }
    if (n == typeid(std::string) || n == typeid(memory::String) || n == typeid(std::pmr::string))
        return {"string", {}, {}};
    if (n == typeid(CString)) return {"cstring", {t.nullable() ? "nullable" : "nonnull"}, {}};
    if (n == typeid(bool)) return {"bool", {}, {}};
    if (n == typeid(float)) return {"float", {"ieee754", "32"}, {}};
    if (n == typeid(double)) return {"float", {"ieee754", "64"}, {}};
    // Identify physical signedness and width without writing native RTTI names.
    auto integer = [&]<class T>() -> std::optional<BinaryTypeLayout> {
        if (n != typeid(T)) return std::nullopt;
        return BinaryTypeLayout{"integer", {std::is_signed_v<T> ? "signed" : "unsigned",
                                             std::to_string(sizeof(T) * 8)}, {}};
    };
    for (auto v : {integer.template operator()<char>(), integer.template operator()<signed char>(),
                   integer.template operator()<unsigned char>(), integer.template operator()<short>(),
                   integer.template operator()<unsigned short>(), integer.template operator()<int>(),
                   integer.template operator()<unsigned int>(), integer.template operator()<long>(),
                   integer.template operator()<unsigned long>(), integer.template operator()<long long>(),
                   integer.template operator()<unsigned long long>()})
        if (v) return std::move(*v);
    throw Error("no stable binary description for property type; configure describe_type");
}

// Shared dictionary index: deduplication and stable encounter-order identities
// are independent of the entry's representation and physical section layout.
template<class Key, class Hash = std::hash<Key>, class Equal = std::equal_to<Key>>
class EncounterIndex {
    memory::UnorderedMap<Key, std::size_t, Hash, Equal> ids_;
public:
    template<class Lookup> std::optional<std::size_t> find(const Lookup& key) const {
        auto i = ids_.find(key);
        return i == ids_.end() ? std::nullopt : std::optional<std::size_t>(i->second);
    }
    std::size_t append(Key key, std::size_t limit) {
        auto id = ids_.size();
        if (id >= limit || !ids_.emplace(std::move(key), id).second)
            throw Error("duplicate or excessive binary dictionary entry");
        return id;
    }
};

class Session final : public BinaryDocumentSession {
    const BinaryConfiguration& f_;
    memory::Vector<std::size_t> offsets_;
    std::string blob_;
    EncounterIndex<memory::String, memory::StringHash, std::equal_to<>> strings_;
    memory::Vector<BinaryClassLayout> classes_;
    memory::Vector<BinaryPropertyLayout> dynamic_types_;
    EncounterIndex<std::string> class_ids_;
    memory::UnorderedMap<const CClassInfo*, std::size_t> registered_;
    memory::UnorderedMap<const CClassInfo*, memory::Vector<std::string>> plans_;
    std::stringbuf class_buffer_;
    std::size_t class_remaining_;
    detail::LimitedOutput class_limit_;
    std::ostream class_out_;

    void put_index(std::ostream& s, std::size_t n) const { index_write(s, n, f_.indices); }
    std::size_t get_index(std::istream& s) const { return index_read(s, f_.indices); }
    std::size_t count(std::istream& s, const Context& c) const { return count_read(s, f_.indices, c); }
    std::size_t intern(std::string_view value, const Context& c) {
        if (value.size() > c.max_string) throw Error("binary string limit exceeded");
        if (auto found = strings_.find(value)) return *found;
        if (offsets_.size() >= c.max_collection || value.size() > c.max_graph_bytes - blob_.size())
            throw Error("binary string dictionary budget exceeded");
        auto id = strings_.append(memory::String(value), c.max_collection);
        offsets_.push_back(blob_.size());
        blob_.append(value);
        return id;
    }
    std::string_view string_at(std::size_t id) const {
        if (id >= offsets_.size()) throw Error("invalid binary string index");
        auto start = offsets_[id];
        auto end = id + 1 == offsets_.size() ? blob_.size() : offsets_[id + 1];
        return std::string_view(blob_).substr(start, end - start);
    }
    void shape_write(std::ostream& out, const BinaryTypeLayout& t, const Context& c, std::size_t depth) {
        if (!depth || t.tag.empty() || t.settings.size() > c.max_collection || t.children.size() > c.max_collection)
            throw Error("invalid binary type description");
        write_string(out, t.tag, c, BinaryStringRole::schema);
        put_index(out, t.settings.size());
        for (auto& setting : t.settings) write_string(out, setting, c, BinaryStringRole::schema);
        put_index(out, t.children.size());
        for (auto& child : t.children) shape_write(out, child, c, depth - 1);
    }
    BinaryTypeLayout shape_read(std::istream& in, const Context& c, std::size_t depth) {
        if (!depth) throw Error("binary type description depth exceeded");
        BinaryTypeLayout t{read_string(in, c, BinaryStringRole::schema), {}, {}};
        if (t.tag.empty()) throw Error("empty binary type tag");
        auto n = count(in, c);
        for (std::size_t i = 0; i < n; ++i) t.settings.push_back(read_string(in, c, BinaryStringRole::schema));
        n = count(in, c);
        for (std::size_t i = 0; i < n; ++i) t.children.push_back(shape_read(in, c, depth - 1));
        return t;
    }
    memory::Vector<BinaryPropertyLayout> own_fields(const CClassInfo& cls, const Context& c) {
        auto selected = detail::fields(cls, c);
        auto inherited = cls.parent() ? detail::fields(*cls.parent(), c).size() : 0;
        if (selected.size() > c.max_collection) throw Error("binary property count exceeded");
        memory::Vector<BinaryPropertyLayout> result;
        for (std::size_t i = inherited; i < selected.size(); ++i) {
            auto& field = selected[i];
            auto& type = field.adapter ? *field.adapter->type : field.property->type();
            result.push_back({std::string(field.name), describe(type, f_, c, c.max_depth)});
        }
        return result;
    }
    std::size_t register_class(const CClassInfo& cls, const Context& c, std::size_t depth) {
        if (!depth) throw Error("binary class inheritance depth exceeded");
        if (auto i = registered_.find(&cls); i != registered_.end()) return i->second;
        std::optional<std::size_t> parent;
        if (cls.parent()) parent = register_class(*cls.parent(), c, depth - 1);
        auto name = class_name(cls, c);
        if (name.empty() || class_ids_.find(name) || classes_.size() >= c.max_collection)
            throw Error("invalid or duplicate binary class name");
        auto id = classes_.size();
        classes_.push_back({name, parent, own_fields(cls, c)});
        (void)class_ids_.append(name, c.max_collection);
        registered_.emplace(&cls, id);
        auto& entry = classes_.back();
        write_string(class_out_, entry.name, c, BinaryStringRole::class_name);
        put_index(class_out_, entry.parent ? *entry.parent + 1 : 0);
        put_index(class_out_, entry.properties.size());
        for (auto& p : entry.properties) {
            write_string(class_out_, p.name, c, BinaryStringRole::schema);
            shape_write(class_out_, p.type, c, c.max_depth);
        }
        if (!class_out_) throw Error("binary class dictionary byte limit exceeded");
        return id;
    }
    std::uint32_t version(std::string_view name, const Context& c) const {
        if (f_.class_version) return f_.class_version(known_class(name, c));
        auto i = f_.class_versions.find(std::string(name));
        if (i == f_.class_versions.end()) throw Error("missing external binary class version: " + std::string(name));
        return i->second;
    }
    const CClassInfo& known_class(std::string_view name, const Context& c) const {
        auto p = detail::graph_class(name, format<Binary>(), c);
        if (!p) throw Error("unknown binary class: " + std::string(name));
        return *p;
    }
    void flatten_impl(std::size_t id, memory::Vector<const BinaryPropertyLayout*>& fields,
                      memory::UnorderedSet<std::string_view>& names,
                      const Context& c, std::size_t depth) const {
        if (!depth) throw Error("binary class inheritance depth exceeded");
        auto& cls = classes_.at(id);
        if (cls.parent) flatten_impl(*cls.parent, fields, names, c, depth - 1);
        for (auto& p : cls.properties) {
            if (fields.size() >= c.max_collection) throw Error("binary class field count exceeded");
            if (!names.insert(p.name).second) throw Error("duplicate inherited binary property name");
            fields.push_back(&p);
        }
    }
    void flatten(std::size_t id, memory::Vector<const BinaryPropertyLayout*>& fields,
                 const Context& c, std::size_t depth) const {
        memory::UnorderedSet<std::string_view> names;
        flatten_impl(id, fields, names, c, depth);
    }
public:
    Session(const BinaryConfiguration& f, const Context& limits)
        : f_(f), class_remaining_(limits.max_graph_bytes),
          class_limit_(&class_buffer_, class_remaining_), class_out_(&class_limit_) {}
    BinaryIntegerEncoding integer_encoding() const noexcept override { return f_.integers; }
    bool requires_document_end() const noexcept override { return !f_.magic.empty(); }
    void write_count(std::ostream& out, std::size_t n) override { index_write(out, n, f_.collection_counts); }
    std::size_t read_count(std::istream& in) override { return index_read(in, f_.collection_counts); }
    void write_reference(std::ostream& out, std::string_view id, const Context& c) override {
        if (f_.references == BinaryReferenceEncoding::numeric)
            put_index(out, detail::address_identity(id));
        else if (c.object_identity == ObjectIdentityEncoding::address32)
            Codec<std::uint32_t, Binary>::write(out, detail::address_identity(id), c);
        else
            write_string(out, id, c);
    }
    std::string read_reference(std::istream& in, const Context& c) override {
        if (f_.references == BinaryReferenceEncoding::numeric || c.object_identity == ObjectIdentityEncoding::address32) {
            auto n = f_.references == BinaryReferenceEncoding::numeric ? get_index(in) : Codec<std::uint32_t, Binary>::read(in, c);
            return n ? std::to_string(n) : std::string{};
        }
        return read_string(in, c);
    }
    void write_string(std::ostream& out, std::string_view value, const Context& c,
                      BinaryStringRole role = BinaryStringRole::value) override {
        if (value.size() > c.max_string) throw Error("binary string limit exceeded");
        switch (f_.representation(role)) {
        case StringRepresentation::dictionary: put_index(out, intern(value, c)); return;
        case StringRepresentation::terminated:
            if (value.find('\0') != std::string_view::npos) throw Error("embedded NUL in terminated string");
            detail::literal(out, value); detail::put(out, 0); return;
        case StringRepresentation::length32: index_write(out, value.size(), BinaryIndexEncoding::fixed32); break;
        case StringRepresentation::length_varuint: index_write(out, value.size(), BinaryIndexEncoding::varuint); break;
        }
        detail::literal(out, value);
    }
    std::string read_string(std::istream& in, const Context& c,
                            BinaryStringRole role = BinaryStringRole::value) override {
        auto mode = f_.representation(role);
        if (mode == StringRepresentation::dictionary) {
            auto value = string_at(get_index(in));
            if (value.size() > c.max_string) throw Error("binary string limit exceeded");
            return std::string(value);
        }
        if (mode == StringRepresentation::terminated) {
            std::string result;
            for (;;) {
                auto ch = detail::get(in);
                if (!ch) return result;
                if (result.size() >= c.max_string) throw Error("binary string limit exceeded");
                result.push_back(ch);
            }
        }
        auto n = index_read(in, mode == StringRepresentation::length32 ? BinaryIndexEncoding::fixed32 : BinaryIndexEncoding::varuint);
        return bytes_read(in, n, c.max_string);
    }
    void write_class(std::ostream& out, std::string_view name, const Context& c) override {
        if (f_.schemas == BinarySchemaSource::embedded) {
            put_index(out, name.empty() ? 0 : register_class(known_class(name, c), c, c.max_depth) + 1);
        } else {
            write_string(out, name, c, BinaryStringRole::class_name);
            if (!name.empty() && f_.schemas == BinarySchemaSource::versioned_external)
                put_index(out, version(name, c));
        }
    }
    std::string read_class(std::istream& in, const Context& c) override {
        if (f_.schemas == BinarySchemaSource::embedded) {
            auto id = get_index(in);
            if (!id) return {};
            if (id > classes_.size()) throw Error("invalid binary class index");
            return classes_[id - 1].name;
        }
        auto name = read_string(in, c, BinaryStringRole::class_name);
        if (!name.empty() && f_.schemas == BinarySchemaSource::versioned_external &&
            get_index(in) != version(name, c))
            throw Error("external binary class version mismatch: " + name);
        return name;
    }
    void register_object(const CClassInfo& cls, const Context& c) override {
        if (f_.schemas == BinarySchemaSource::embedded) (void)register_class(cls, c, c.max_depth);
    }
    const memory::Vector<std::string>* read_order(const CClassInfo& cls, const Context& c) override {
        if (f_.schemas != BinarySchemaSource::embedded) return nullptr;
        if (auto i = plans_.find(&cls); i != plans_.end()) return &i->second;
        auto name = class_name(cls, c);
        auto found = class_ids_.find(name);
        if (!found) throw Error("missing binary class definition: " + name);
        auto id = *found;
        // Compare inheritance before accepting an otherwise matching flat layout.
        auto parent = classes_[id].parent;
        auto current = cls.parent();
        while (parent && current) {
            if (classes_[*parent].name != class_name(*current, c)) throw Error("binary class parent mismatch");
            parent = classes_[*parent].parent;
            current = current->parent();
        }
        if (parent || current) throw Error("binary class inheritance mismatch");
        memory::Vector<const BinaryPropertyLayout*> stored;
        flatten(id, stored, c, c.max_depth);
        auto native = detail::fields(cls, c);
        memory::Vector<std::string> order;
        for (auto p : stored) {
            auto i = std::find_if(native.begin(), native.end(), [&](auto& field){return field.name == p->name;});
            if (i == native.end()) {
                if (f_.evolution != BinarySchemaEvolution::compatible || f_.framing != BinaryFieldFraming::length_prefixed || c.unknown_fields != UnknownFieldPolicy::ignore)
                    throw Error("unrecognized binary property: " + p->name);
            } else {
                auto& type = i->adapter ? *i->adapter->type : i->property->type();
                if (p->type != describe(type, f_, c, c.max_depth)) throw Error("incompatible binary property type: " + p->name);
            }
            order.push_back(p->name);
        }
        if (f_.evolution == BinarySchemaEvolution::exact &&
            (native.size() != order.size() || !std::equal(native.begin(), native.end(), order.begin(),
                [](auto& field, auto& n){return field.name == n;})))
            throw Error("exact binary property layout mismatch");
        auto [i, inserted] = plans_.emplace(&cls, std::move(order));
        (void)inserted;
        return &i->second;
    }
    void write_payload(std::ostream& out, const Context& c, const std::function<void(std::ostream&)>& value) override {
        if (f_.framing == BinaryFieldFraming::positional) { value(out); return; }
        std::stringbuf buffer;
        auto remaining = c.max_graph_bytes;
        detail::LimitedOutput bounded(&buffer, remaining);
        std::ostream staged(&bounded);
        value(staged);
        if (!staged) throw Error("binary field write budget exceeded");
        auto bytes = std::move(buffer).str();
        put_index(out, bytes.size());
        detail::literal(out, bytes);
    }
    void read_payload(std::istream& in, const Context& c, const std::function<void(std::istream&)>& value) override {
        if (f_.framing == BinaryFieldFraming::positional) { value(in); return; }
        auto n = get_index(in);
        if (n > c.max_graph_bytes) throw Error("binary field byte limit exceeded");
        detail::LimitedInput bounded(in.rdbuf(), n);
        std::istream field(&bounded);
        value(field);
        if (!field || bounded.remaining()) throw Error("binary field length mismatch");
    }
    void skip_payload(std::istream& in, const Context& c) override {
        if (f_.framing != BinaryFieldFraming::length_prefixed) throw Error("cannot skip unframed binary field");
        auto n = get_index(in);
        if (n > c.max_graph_bytes) throw Error("binary field byte limit exceeded");
        // Do not allocate attacker-controlled opaque field sizes.
        std::array<char, 4096> scratch{};
        while (n) {
            auto chunk = std::min(n, scratch.size());
            if (!in.read(scratch.data(), static_cast<std::streamsize>(chunk))) throw Error("truncated binary field");
            n -= chunk;
        }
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
        if (types.size() > c.max_collection) throw Error("binary dynamic type count exceeded");
        put_index(out, types.size());
        for (auto& t : types) {
            write_string(out, t.tag, c, BinaryStringRole::schema);
            shape_write(out, describe(*t.type, f_, c, c.max_depth), c, c.max_depth);
        }
        if (!out) throw Error("binary class dictionary byte limit exceeded");
        return std::move(buffer).str();
    }
    std::string encode_strings(const Context& c) const {
        auto width = f_.string_offsets == BinaryOffsetEncoding::fixed32 ? 4u : 8u;
        if (offsets_.size() >= c.max_graph_bytes / width || blob_.size() > c.max_graph_bytes - (offsets_.size() + 1) * width)
            throw Error("binary string dictionary byte limit exceeded");
        std::ostringstream out;
        // N starts plus terminal offset. Equal adjacent offsets encode empty strings.
        put_index(out, offsets_.size());
        auto put_offset = [&](std::size_t offset) {
            if (width == 4) {
                if (offset > UINT32_MAX) throw Error("32-bit string offset overflow");
                detail::fixed_write(out, static_cast<std::uint32_t>(offset));
            } else detail::fixed_write(out, static_cast<std::uint64_t>(offset));
        };
        for (auto offset : offsets_) put_offset(offset);
        put_offset(blob_.size());
        detail::literal(out, blob_);
        return std::move(out).str();
    }
    void decode_strings(std::string_view bytes, const Context& c) {
        std::istringstream in{std::string(bytes)};
        auto n = count(in, c);
        auto width = f_.string_offsets == BinaryOffsetEncoding::fixed32 ? 4u : 8u;
        if (n >= bytes.size() / width) throw Error("truncated binary string directory");
        auto get_offset = [&]() -> std::uint64_t {
            return width == 4 ? detail::fixed_read<std::uint32_t>(in) : detail::fixed_read<std::uint64_t>(in);
        };
        for (std::size_t i = 0; i < n; ++i) {
            auto offset = get_offset();
            if (offset > bytes.size() || (i ? offset < offsets_.back() : offset != 0))
                throw Error("invalid binary string offset");
            offsets_.push_back(static_cast<std::size_t>(offset));
        }
        auto end = get_offset();
        if (end > bytes.size() || (n ? end < offsets_.back() : end != 0)) throw Error("invalid terminal string offset");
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
            if (name.empty() || parent > i) throw Error("invalid binary class definition");
            (void)class_ids_.append(name, c.max_collection);
            BinaryClassLayout cls{std::move(name), parent ? std::optional<std::size_t>(parent - 1) : std::nullopt, {}};
            auto size = count(in, c);
            for (std::size_t j = 0; j < size; ++j) {
                auto field = read_string(in, c, BinaryStringRole::schema);
                if (field.empty() || (dynamic_enabled && field == dynamic_section_name)) throw Error("invalid binary field name");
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
            if (tag.empty() || !tags.insert(tag).second) throw Error("invalid binary dynamic type tag");
            dynamic_types_.push_back({std::move(tag), shape_read(in, c, c.max_depth)});
        }
        if (!dynamic_enabled && !dynamic_types_.empty()) throw Error("unexpected binary dynamic vocabulary");
        require_end(in);
    }
    void validate_dynamic_types(const Context& c) const {
        auto schema = dynamic_property_schema();
        for (auto& t : dynamic_types_) {
            auto native = schema ? schema->find(t.name) : nullptr;
            if (!native || t.type != describe(*native->type, f_, c, c.max_depth))
                throw Error("incompatible binary dynamic property type: " + t.name);
        }
        if (f_.evolution == BinarySchemaEvolution::exact && schema && schema->types().size() != dynamic_types_.size())
            throw Error("exact binary dynamic type vocabulary mismatch");
    }
    BinaryDocumentInfo info() const {
        BinaryDocumentInfo result;
        for (std::size_t i = 0; i < offsets_.size(); ++i) result.strings.emplace_back(string_at(i));
        result.classes = classes_;
        result.dynamic_types = dynamic_types_;
        return result;
    }
};
} // namespace binary_detail

// Immutable validated format configuration; every operation owns its session.
// Legacy format<Binary>() remains byte-compatible while this format is qualified.
class CompiledBinaryFormat {
    BinaryConfiguration f_;
    static void fresh(const Context& c) {
        if (c.binary_document) throw Error("nested configured binary document session");
    }
    template<class Write>
    void write_document(std::ostream& out, const Context& options, bool graph, Write write) const {
        fresh(options);
        binary_detail::Session session(f_, options);
        Context c = options;
        c.binary_document = &session;
        std::array<std::string, 3> sections;
        std::stringbuf buffer;
        auto remaining = c.max_graph_bytes;
        detail::LimitedOutput bounded(&buffer, remaining);
        std::ostream payload(&bounded);
        write(payload, c);
        if (!payload) throw Error("configured binary object byte budget exceeded");
        sections[2] = std::move(buffer).str();
        if (f_.magic.empty()) {
            detail::literal(out, sections[2]);
            if (!out) throw Error("configured binary document write failed");
            return;
        }
        // Schemas may intern additional strings. Finalize them before the pool,
        // independent of physical section order; never revisit an object.
        if (f_.schemas == BinarySchemaSource::embedded) sections[1] = session.encode_classes(c);
        if (f_.uses_string_dictionary()) sections[0] = session.encode_strings(c);
        std::array<std::uint64_t, 3> offsets{};
        std::uint64_t total = binary_detail::header_size;
        for (auto s : f_.sections) {
            auto i = binary_detail::slot(s);
            offsets[i] = total;
            if (total > c.max_graph_bytes || sections[i].size() > c.max_graph_bytes - total)
                throw Error("configured binary document byte budget exceeded");
            total += sections[i].size();
        }
        detail::literal(out, f_.magic);
        detail::fixed_write(out, f_.revision);
        detail::fixed_write(out, binary_detail::flags(f_, graph, c));
        for (auto offset : offsets) detail::fixed_write(out, offset);
        detail::fixed_write(out, total);
        for (auto s : f_.sections) detail::literal(out, sections[binary_detail::slot(s)]);
        if (!out) throw Error("configured binary document write failed");
    }
    struct Parsed {
        std::string objects;
        BinaryDocumentInfo info;
    };
    Parsed parse(std::istream& in, binary_detail::Session& session, const Context& c,
                 std::optional<bool> graph, bool inspect = false) const {
        if (f_.magic.empty()) throw Error("bare binary has no inspectable document header");
        if (c.max_graph_bytes < binary_detail::header_size ||
            binary_detail::bytes_read(in, 4, 4) != f_.magic || detail::fixed_read<std::uint32_t>(in) != f_.revision)
            throw Error("invalid binary magic or revision");
        auto flags = detail::fixed_read<std::uint32_t>(in);
        auto expected_flags = binary_detail::flags(f_, graph.value_or(bool(flags & 128)), c);
        constexpr std::uint32_t context_bits = (1u << 8) | (1u << 12) | (1u << 13);
        if ((flags ^ expected_flags) & ~(inspect ? context_bits : 0u))
            throw Error("binary document configuration or mode mismatch");
        std::array<std::uint64_t, 3> offsets{};
        for (auto& offset : offsets) offset = detail::fixed_read<std::uint64_t>(in);
        auto total = detail::fixed_read<std::uint64_t>(in);
        if (total > c.max_graph_bytes || total < binary_detail::header_size) throw Error("binary document size limit exceeded");
        std::array<std::string, 3> sections;
        std::array<bool, 3> seen{};
        std::uint64_t cursor = binary_detail::header_size;
        for (std::size_t j = 0; j < f_.sections.size(); ++j) {
            auto i = binary_detail::slot(f_.sections[j]);
            auto end = j + 1 == f_.sections.size() ? total : offsets[binary_detail::slot(f_.sections[j + 1])];
            if (offsets[i] != cursor || end <= cursor || end > total) throw Error("invalid binary section offsets");
            auto size = static_cast<std::size_t>(end - cursor);
            if (inspect && i == 2) {
                std::array<char, 4096> scratch{};
                while (size) {
                    auto chunk = std::min(size, scratch.size());
                    if (!in.read(scratch.data(), static_cast<std::streamsize>(chunk)))
                        throw Error("truncated binary object section");
                    size -= chunk;
                }
            } else sections[i] = binary_detail::bytes_read(in, size, c.max_graph_bytes);
            cursor = end; seen[i] = true;
        }
        for (std::size_t i = 0; i < 3; ++i) if (!seen[i] && offsets[i]) throw Error("unexpected binary section offset");
        if (seen[0]) session.decode_strings(sections[0], c);
        if (seen[1]) {
            session.decode_classes(sections[1], c, bool(flags & (1u << 8)));
            if (!inspect) session.validate_dynamic_types(c);
        }
        BinaryDocumentInfo info;
        if (inspect) info = session.info();
        info.section_offsets = offsets; info.size = total;
        return {std::move(sections[2]), std::move(info)};
    }
public:
    explicit CompiledBinaryFormat(BinaryConfiguration f) : f_(std::move(f)) {
        binary_detail::validate(f_);
        detail::check_format(format<Binary>());
    }
    const BinaryConfiguration& configuration() const noexcept { return f_; }
    void write_graph(std::ostream& out, const CObject& root, const Context& c = {}) const {
        write_document(out, c, true, [&](auto& body, auto& options){ serialization::write_graph(body, root, format<Binary>(), options); });
    }
    void write_graph(std::ostream& out, const ObjectGraph& graph, const Context& c = {}) const {
        write_document(out, c, true, [&](auto& body, auto& options){ serialization::write_graph(body, graph, format<Binary>(), options); });
    }
    ObjectGraph read_graph(std::istream& in, const Context& options = {}) const {
        fresh(options);
        binary_detail::Session session(f_, options);
        Context c = options; c.binary_document = &session;
        if (f_.magic.empty()) return serialization::read_graph(in, format<Binary>(), c);
        auto document = parse(in, session, c, true);
        std::istringstream body(std::move(document.objects));
        auto result = serialization::read_graph(body, format<Binary>(), c);
        binary_detail::require_end(body);
        return result;
    }
    ObjectGraph read_graph_strict(std::istream& in, const Context& options = {}) const {
        return read_graph(in, detail::strict_read_options(options));
    }
    void write_tree(std::ostream& out, const CObject& root, const Context& c = {}) const {
        write_document(out, c, false, [&](auto& body, auto& options){ serialization::write_tree(body, root, format<Binary>(), options); });
    }
    std::shared_ptr<CObject> read_tree(std::istream& in, const Context& options = {}, const CClassInfo& expected = CObject::static_class_info()) const {
        fresh(options);
        binary_detail::Session session(f_, options);
        Context c = options; c.binary_document = &session;
        if (f_.magic.empty()) return serialization::read_tree(in, format<Binary>(), c, expected);
        auto document = parse(in, session, c, false);
        std::istringstream body(std::move(document.objects));
        auto result = serialization::read_tree(body, format<Binary>(), c, expected);
        binary_detail::require_end(body);
        return result;
    }
    std::shared_ptr<CObject> read_tree_strict(std::istream& in, const Context& options = {},
                                             const CClassInfo& expected = CObject::static_class_info()) const {
        return read_tree(in, detail::strict_read_options(options), expected);
    }
    BinaryDocumentInfo inspect(std::istream& in, const Context& c = {}) const {
        fresh(c);
        binary_detail::Session session(f_, c);
        return parse(in, session, c, std::nullopt, true).info;
    }
};
inline const CompiledBinaryFormat& default_binary_format() {
    static const CompiledBinaryFormat value(BinaryConfiguration::dictionary());
    return value;
}
} // namespace lo6rs::serialization
