/** @file
 * @brief Class schema encoding, encounter IDs and native layout reconciliation.
 */
#pragma once
#include <lo6rs/binary/type_description.hpp>
#include <lo6rs/binary/recovery.hpp>
#include <lo6rs/binary/io.hpp>
#include <lo6rs/serialization/field_selection.hpp>
#include <lo6rs/detail/bounded_stream.hpp>
#include <lo6rs/stream/dictionary.hpp>
#include <sstream>

namespace lo6rs::serialization::binary_detail {
/// Document-local class dictionary. Stored schemas are evidence, not native factories.
class CClassDictionary {
    const CBinaryConfiguration& f_;
    const CStreamIndexCodec& index_;
    const CStreamFieldCodec& framing_;
    const StreamValueSession& values_;
    memory::Vector<CBinaryClassLayout> classes_;
    memory::Vector<CBinaryPropertyLayout> dynamic_types_;
    CStreamDictionary<std::string> class_ids_;
    memory::UnorderedMap<const CClassInfo*, std::size_t> registered_;
    memory::UnorderedMap<const CClassInfo*, memory::Vector<std::string>> plans_;
    std::stringbuf class_buffer_;
    std::size_t class_remaining_;
    detail::CLimitedOutput class_limit_;
    std::ostream class_out_;
    void put_index(std::ostream& s, std::size_t n) const {
        index_.write(s, n);
    }
    std::size_t get_index(std::istream& s) const {
        return index_.read(s);
    }

    void write_string(std::ostream& out, std::string_view value, const Context& c,
                      BinaryStringRole role) {
        values_.write_string(out, value, c, role);
    }
    std::string read_string(std::istream& in, const Context& c, BinaryStringRole role) {
        return values_.read_string(in, c, role);
    }
    void shape_write(std::ostream& out, const CBinaryTypeLayout& t, const Context& c,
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
    CBinaryTypeLayout shape_read(std::istream& in, const Context& c, std::size_t depth) {
        if (!depth)
            throw Error("binary type description depth exceeded");
        CBinaryTypeLayout t{read_string(in, c, BinaryStringRole::schema), {}, {}};
        if (t.tag.empty())
            throw Error("empty binary type tag");
        auto n = read_dictionary_count(in, index_, c);
        for (std::size_t i = 0; i < n; ++i)
            t.settings.push_back(read_string(in, c, BinaryStringRole::schema));
        n = read_dictionary_count(in, index_, c);
        for (std::size_t i = 0; i < n; ++i)
            t.children.push_back(shape_read(in, c, depth - 1));
        return t;
    }
    memory::Vector<CBinaryPropertyLayout> own_fields(const CClassInfo& cls, const Context& c) {
        auto selected = detail::fields(cls, c);
        auto inherited = cls.parent() ? detail::fields(*cls.parent(), c).size() : 0;
        if (selected.size() > c.max_collection)
            throw Error("binary property count exceeded");
        memory::Vector<CBinaryPropertyLayout> result;
        for (std::size_t i = inherited; i < selected.size(); ++i) {
            auto& field = selected[i];
            auto& type = field.type();
            result.push_back({std::string(field.name), describe(type, f_, c, c.max_depth)});
        }
        return result;
    }
    void emit_class(const CBinaryClassLayout& entry, const Context& c) {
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
    std::size_t register_class(const CClassInfo& cls, const Context& c, std::size_t depth,
                               const RecoveryProvenance* recovery) {
        if (!depth)
            throw Error("binary class inheritance depth exceeded");
        if (auto i = registered_.find(&cls); i != registered_.end())
            return i->second;
        std::optional<std::size_t> parent;
        if (cls.parent())
            parent = register_class(*cls.parent(), c, depth - 1, recovery);
        auto name = class_name(cls, c);
        if (auto existing = class_ids_.find(name);
            existing && recovery && *existing < recovery->classes.size()) {
            if (classes_[*existing].parent != parent)
                throw Error("retained binary class parent mismatch");
            (void)read_order(cls, c, recovery, StreamDirection::write);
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
    void flatten_impl(std::size_t id, memory::Vector<const CBinaryPropertyLayout*>& fields,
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
    void flatten(std::size_t id, memory::Vector<const CBinaryPropertyLayout*>& fields,
                 const Context& c, std::size_t depth) const {
        memory::UnorderedSet<std::string_view> names;
        flatten_impl(id, fields, names, c, depth);
    }

public:
    CClassDictionary(const CBinaryConfiguration& f, const CStreamIndexCodec& index,
                    const CStreamFieldCodec& framing, const StreamValueSession& values,
                    const Context& limits)
        : f_(f), index_(index), framing_(framing), values_(values),
          class_remaining_(limits.max_graph_bytes), class_limit_(&class_buffer_, class_remaining_),
          class_out_(&class_limit_) {}
    void write_class(std::ostream& out, std::string_view name, const Context& c,
                     const RecoveryProvenance* recovery) {
        if (f_.schemas == BinarySchemaSource::embedded) {
            put_index(out,
                      name.empty()
                          ? 0
                          : register_class(known_class(name, c), c, c.max_depth, recovery) + 1);
        } else {
            write_string(out, name, c, BinaryStringRole::class_name);
            if (!name.empty() && f_.schemas == BinarySchemaSource::versioned_external)
                put_index(out, version(name, c));
        }
    }
    std::string read_class(std::istream& in, const Context& c) {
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
    void register_object(const CClassInfo& cls, const Context& c,
                         const RecoveryProvenance* recovery) {
        if (f_.schemas == BinarySchemaSource::embedded)
            (void)register_class(cls, c, c.max_depth, recovery);
    }
    /// Cache a profile-specific native field plan only after full reconciliation.
    const memory::Vector<std::string>* read_order(const CClassInfo& cls, const Context& c,
                                                  const RecoveryProvenance* recovery,
                                                  StreamDirection direction) {
        const bool writing_recovery = recovery && direction == StreamDirection::write;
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
        memory::Vector<const CBinaryPropertyLayout*> stored;
        flatten(id, stored, c, c.max_depth);
        auto native = detail::fields(cls, c);
        memory::Vector<std::string> order;
        for (auto p : stored) {
            auto i = std::find_if(native.begin(), native.end(),
                                  [&](auto& field) { return field.name == p->name; });
            if (i == native.end()) {
                if (f_.evolution != BinarySchemaEvolution::compatible ||
                    framing_.skipping() != StreamFieldSkipping::supported ||
                    (c.unknown_fields != UnknownFieldPolicy::ignore && !writing_recovery &&
                     !(recovery && c.unknown_fields == UnknownFieldPolicy::preserve)))
                    throw Error("unrecognized binary property: " + p->name);
                if (recovery && recovery->kind == RecoveryDocumentKind::direct_object &&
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
    std::string encode_classes(const Context& c) {
        std::stringbuf buffer;
        auto remaining = c.max_graph_bytes;
        detail::CLimitedOutput bounded(&buffer, remaining);
        std::ostream out(&bounded);
        put_index(out, classes_.size());
        detail::literal(out, std::move(class_buffer_).str());
        auto schema = dynamic_property_schema();
        auto types = schema ? schema->types() : std::span<const CDynamicPropertyType>{};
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
    void decode_classes(std::string_view bytes, const Context& c, bool dynamic_enabled) {
        std::istringstream in{std::string(bytes)};
        auto n = read_dictionary_count(in, index_, c);
        for (std::size_t i = 0; i < n; ++i) {
            auto name = read_string(in, c, BinaryStringRole::class_name);
            auto parent = get_index(in);
            if (name.empty() || parent > i)
                throw Error("invalid binary class definition");
            (void)class_ids_.append(name, c.max_collection);
            CBinaryClassLayout cls{std::move(name),
                                  parent ? std::optional<std::size_t>(parent - 1) : std::nullopt,
                                  {}};
            auto size = read_dictionary_count(in, index_, c);
            for (std::size_t j = 0; j < size; ++j) {
                auto field = read_string(in, c, BinaryStringRole::schema);
                if (field.empty() || (dynamic_enabled && field == dynamic_section_name))
                    throw Error("invalid binary field name");
                cls.properties.push_back({std::move(field), shape_read(in, c, c.max_depth)});
            }
            classes_.push_back(std::move(cls));
            memory::Vector<const CBinaryPropertyLayout*> flattened;
            flatten(i, flattened, c, c.max_depth);
        }
        auto types = read_dictionary_count(in, index_, c);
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
    const auto& classes() const noexcept {
        return classes_;
    }
    const auto& dynamic_types() const noexcept {
        return dynamic_types_;
    }
    bool retained(const std::string& name, const RecoveryProvenance& recovery) const {
        auto id = class_ids_.find(name);
        return id && *id < recovery.classes.size();
    }
    /// Replay original class IDs in order before discovering any new classes.
    void seed(const RecoveryProvenance& recovery, const Context& c) {
        if (recovery.classes.size() > c.max_collection)
            throw Error("retained binary class count exceeded");
        for (const auto& cls : recovery.classes) {
            (void)class_ids_.append(cls.name, c.max_collection);
            classes_.push_back(cls);
            if (cls.properties.size() > c.max_collection)
                throw Error("retained binary field count exceeded");
            memory::Vector<const CBinaryPropertyLayout*> fields;
            flatten(classes_.size() - 1, fields, c, c.max_depth);
            emit_class(classes_.back(), c);
        }
    }
};
} // namespace lo6rs::serialization::binary_detail
