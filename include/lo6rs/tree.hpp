/** @file
 * @brief Tree, forest and direct-object reconstruction built on serialization.
 *
 * Tree ownership and native storage constraints are kept explicit so inline
 * derived objects cannot silently violate their C++ representation.
 */
#pragma once
#include <lo6rs/graph.hpp>
#include <span>
namespace lo6rs::serialization {
namespace detail {
inline void write_tree_body(std::ostream& out, const CObject& object, const Format& f,
                            const Context& c) {
    if (!f.tree_body_write)
        return write_object(out, object, f, c);
    reflected_body([&](const auto& next) { f.tree_body_write(out, object, c, next); },
                   [&] { write_object(out, object, f, c); });
    if (!out)
        throw Error("custom tree body write failed");
}
inline void read_tree_body(std::istream& in, CObject& object, const Format& f, const Context& c) {
    if (!f.tree_body_read)
        return read_object(in, object, f, c);
    reflected_body([&](const auto& next) { f.tree_body_read(in, object, c, next); },
                   [&] { read_object(in, object, f, c); });
    if (in.bad() || in.fail())
        throw Error("custom tree body read failed");
}
// Unresolved classes can use ordinary named-field framing only. A custom
// construction/body contract may depend on the missing class's schema.
inline bool recoverable_tree_class(const Format& f) {
    return f.next_field && f.read_generic && f.write_generic && !f.tree_parameters_write &&
           !f.tree_construct_read && !f.tree_embedded_parameters_read && !f.tree_body_write &&
           !f.tree_body_read;
}
using TreeUnknownBases = memory::UnorderedMap<std::string, const CClassInfo*>;
inline void remember_tree_unknown_base(TreeUnknownBases& bases, std::string_view name,
                                       const CClassInfo& base) {
    auto [it, fresh] = bases.emplace(std::string(name), &base);
    if (!fresh && it->second != &base)
        throw Error("inconsistent unknown tree class base: " + std::string(name));
}
inline bool allow_unknown_tree_class(std::string_view name, const CClassInfo& base,
                                     const Context& c) {
    return (!c.allow_graph_class || c.allow_unknown_graph_class) &&
           (!c.allow_unknown_graph_class || c.allow_unknown_graph_class(name, base));
}
// A capable named format can discover all structural base constraints before
// allocating a placeholder. Capture only the bytes consumed by one root; the
// enclosing LimitedInput still owns the section/document byte budget.
class TreeCaptureInput final : public std::streambuf {
    std::streambuf* source_;
    std::string bytes_;

protected:
    int_type underflow() override {
        return source_->sgetc();
    }
    int_type uflow() override {
        auto ch = source_->sbumpc();
        if (!traits_type::eq_int_type(ch, traits_type::eof()))
            bytes_.push_back(traits_type::to_char_type(ch));
        return ch;
    }
    std::streamsize xsgetn(char* p, std::streamsize n) override {
        if (n <= 0)
            return 0;
        auto read = source_->sgetn(p, n);
        if (read > 0)
            bytes_.append(p, static_cast<std::size_t>(read));
        return read;
    }

public:
    explicit TreeCaptureInput(std::streambuf* source) : source_(source) {}
    std::string take() {
        return std::move(bytes_);
    }
};
inline bool tree_discovery_supported(const Format& f, const Context& c) {
    // This capability describes generic field/item delimitation. Contextual
    // headers/prefixes require their own discovery contract and are not guessed.
    return c.unknown_classes == UnknownClassPolicy::preserve && f.generic_reference_scan &&
           recoverable_tree_class(f) && f.tree_class_read && !f.tree_class_context_read &&
           !f.sequence_begin_context_read && !f.sequence_item_prefix_read;
}
class TreeDiscovery {
    struct Field {
        std::string key;
        GenericValue value;
        bool scanned = false;
    };
    struct Record : memory::Allocated {
        std::string name;
        std::size_t depth;
        const CClassInfo* known;
        const CClassInfo* scanned = nullptr;
        memory::Vector<Field> fields;
        Record(std::string n, std::size_t d, const CClassInfo* k)
            : name(std::move(n)), depth(d), known(k) {}
    };
    struct Population {
        const CClassInfo* base = nullptr;
        bool hinted = false;
        memory::Vector<std::size_t> members;
    };
    const Format& f_;
    const Context& c_;
    memory::Vector<std::unique_ptr<Record>> records_;
    memory::Vector<std::size_t> work_;
    memory::UnorderedMap<std::string, Population> groups_;

    void narrow(Population& group, const CClassInfo& expected, std::string_view name) {
        if (group.base && group.base->is_a(expected))
            return;
        if (group.hinted || (group.base && !expected.is_a(*group.base)))
            throw Error("incompatible unknown tree class base constraints: " + std::string(name));
        group.base = &expected;
        for (auto index : group.members)
            work_.push_back(index);
    }
    void capture_record(std::istream& in, std::string name, const CClassInfo& expected,
                        const Context& c, bool root, bool embedded) {
        if (name.empty() || !c.max_depth || records_.size() >= c.max_collection)
            throw Error("invalid tree class or object limit exceeded during discovery");
        auto cls = graph_class(name, f_, c);
        if (!cls && c.load_graph_class && !groups_.contains(name)) {
            c.load_graph_class(name, f_);
            cls = graph_class(name, f_, c);
        }
        if (cls) {
            if (groups_.contains(name) || !cls->is_a(expected) || (embedded && cls != &expected))
                throw Error("incompatible tree class during discovery: " + name);
        } else if (embedded) {
            throw Error("incompatible embedded tree class");
        }
        auto record = std::make_unique<Record>(std::move(name), c.max_depth, cls);
        auto index = records_.size();
        if (!cls) {
            auto [it, fresh] = groups_.try_emplace(record->name);
            auto& group = it->second;
            if (fresh && c.unknown_base_for) {
                group.base = c.unknown_base_for(record->name);
                group.hinted = bool(group.base);
            }
            narrow(group, expected, record->name);
            if (root && c.unknown_root_base)
                narrow(group, *c.unknown_root_base, record->name);
            group.members.push_back(index);
        }
        auto opaque = c;
        opaque.max_string = c.max_graph_bytes;
        f_.begin_read(in);
        memory::UnorderedSet<std::string> keys;
        while (auto key = f_.next_field(in, c)) {
            if (record->fields.size() >= c.max_collection || !keys.insert(*key).second)
                throw Error("duplicate tree field or field limit exceeded during discovery");
            record->fields.push_back({std::move(*key), f_.read_generic(in, opaque)});
            f_.field_end_read(in);
        }
        f_.end_read(in);
        if (in.bad() || in.fail())
            throw Error("invalid tree body during discovery");
        records_.push_back(std::move(record));
        work_.push_back(index);
    }
    void scan_value(std::istream& in, const CType& type, const Context& c) {
        if (type.class_accessor() &&
            (type.kind() == TypeKind::object || type.kind() == TypeKind::pointer)) {
            auto name = f_.tree_class_read(in, c);
            if (name.empty() && type.kind() == TypeKind::pointer)
                return;
            capture_record(in, std::move(name), *type.referenced_class(), c.nested(), false,
                           type.kind() == TypeKind::object);
        } else if (type.kind() == TypeKind::associative) {
            auto capture = [&](const Context& child) {
                auto opaque = child;
                opaque.max_string = c.max_graph_bytes;
                return f_.read_generic(in, opaque);
            };
            read_associative(in, f_, c, capture, capture, [&](GenericValue, GenericValue value) {
                std::istringstream body(value.render());
                scan_value(body, *type.mapped_type(), c.sequence_element().sequence_element());
                return true;
            });
        } else if (type.element_type() &&
                   (type.kind() == TypeKind::array || type.kind() == TypeKind::sequence ||
                    type.kind() == TypeKind::optional)) {
            auto child = c.sequence_element();
            auto opaque = child;
            opaque.max_string = c.max_graph_bytes;
            auto sequence = sequence_reader(in, f_,
                                            type.kind() == TypeKind::optional
                                                ? std::min<std::size_t>(1, c.max_collection)
                                                : c.max_collection,
                                            c);
            while (sequence.next()) {
                sequence.begin_item();
                auto value = f_.read_generic(in, opaque);
                sequence.item();
                std::istringstream body(value.render());
                scan_value(body, *type.element_type(), child);
            }
            sequence.finish();
        }
    }

public:
    TreeDiscovery(const Format& f, const Context& c) : f_(f), c_(c) {}
    std::string capture_root(std::istream& in, const CClassInfo& expected) {
        TreeCaptureInput capture(in.rdbuf());
        std::istream stream(&capture);
        auto name = f_.tree_class_read(stream, c_);
        capture_record(stream, std::move(name), expected, c_, true, false);
        return capture.take();
    }
    void finish(TreeUnknownBases& bases) {
        // Narrowing only moves down a finite native inheritance hierarchy.
        // A newly exposed field is scanned once per occurrence; previous
        // constraints remain valid and no opaque field is guessed to be an object.
        for (std::size_t next = 0; next < work_.size(); ++next) {
            auto& record = *records_[work_[next]];
            auto base = record.known ? record.known : groups_.at(record.name).base;
            if (record.scanned == base)
                continue;
            record.scanned = base;
            auto c = c_;
            c.max_depth = record.depth;
            auto schema = fields(*base, c);
            for (auto& field : record.fields) {
                if (field.scanned)
                    continue;
                auto found = std::find_if(schema.begin(), schema.end(),
                                          [&](const auto& item) { return item.name == field.key; });
                if (found == schema.end()) {
                    if (field.key == dynamic_section_name && dynamic_property_schema()) {
                        field.scanned = true;
                        std::istringstream body(field.value.render());
                        auto opaque = c;
                        opaque.max_string = c.max_graph_bytes;
                        read_dynamic_entries(
                            body, f_, c, [&](auto&, auto&, const CType& type, const Context& item) {
                                auto captured = f_.read_generic(body, opaque);
                                std::istringstream member(captured.render());
                                scan_value(member, type, item);
                            });
                        field.value = {};
                    }
                    continue;
                }
                field.scanned = true;
                auto& type = found->adapter ? *found->adapter->type : found->property->type();
                std::istringstream body(field.value.render());
                scan_value(body, type, c);
                field.value = {};
            }
        }
        for (auto& [name, group] : groups_)
            bases.emplace(name, group.base);
    }
};
} // namespace detail
// Tree documents own their children through shared_ptr or embedded values.
// They do not represent aliases, cycles or non-null borrowed references.
// A section is an ordered forest: one traversal budget and identity set
// across its roots. The enclosing format owns the length prefix, if any.
inline std::string encode_tree_section(std::span<const CObject* const> roots, const Format& f,
                                       const Context& options = {}) {
    detail::check_format(f);
    detail::graph_context(options);
    if (!detail::tree_headers(f))
        throw Error("format does not support self-describing trees");
    Context c = options;
    memory::UnorderedSet<const CObject*> seen;
    detail::TreeUnknownBases unknown_bases;
    c.write_tree_object = [&](std::ostream& out, const CObject* object, const Context& child,
                              const CClassInfo* declared) {
        if (!object) {
            detail::tree_header_write(out, f, {}, declared, child);
            return;
        }
        if (!child.max_depth || seen.size() >= child.max_collection)
            throw Error("tree object limit exceeded");
        if (!seen.insert(object).second)
            throw Error("tree cannot represent repeated object identity");
        const auto& cls = object->class_info();
        if (auto data = object->generic_data(); data && data->graph_identity_context)
            throw Error("graph opaque data requires original graph identity context");
        if (auto data = object->generic_data(); data && data->unknown_class_name) {
            auto& name = *data->unknown_class_name;
            auto base = data->unknown_base;
            if (child.unknown_classes != UnknownClassPolicy::preserve ||
                !detail::recoverable_tree_class(f) || data->format != f.id || !base ||
                !cls.is_a(*base) || (declared && !base->is_a(*declared)) ||
                !detail::allow_unknown_tree_class(name, *base, child))
                throw Error("unresolved tree class cannot be written: " + std::string(name));
            detail::remember_tree_unknown_base(unknown_bases, name, *base);
            detail::tree_header_write(out, f, name, declared, child);
            detail::write_tree_body(out, *object, f, child);
            return;
        }
        const auto& names = detail::graph_class_name(cls, child);
        auto name = f.human_readable ? names.human : names.programmatic;
        if (cls.recovery_only() || name.empty() || detail::graph_class(name, f, child) != &cls ||
            (child.allow_graph_class && !child.allow_graph_class(cls)))
            throw Error("unregistered or rejected tree class");
        detail::tree_header_write(out, f, name, declared, child);
        if (f.tree_parameters_write)
            f.tree_parameters_write(out, *object, child);
        detail::write_tree_body(out, *object, f, child);
    };
    // Stage the complete document so an alias or invalid property does not
    // leave a partially serialized tree in the destination stream.
    std::stringbuf buffer;
    auto remaining = c.max_graph_bytes;
    detail::LimitedOutput bounded(&buffer, remaining);
    std::ostream out(&bounded);
    for (auto root : roots) {
        if (!root)
            throw Error("null tree root");
        auto before = remaining;
        c.write_tree_object(out, root, c, nullptr);
        if (f.tree_finish_write)
            f.tree_finish_write(out);
        if (remaining >= before)
            throw Error("tree section writer made no progress");
    }
    if (!out)
        throw Error("tree write failed or byte budget exceeded");
    return std::move(buffer).str();
}
inline void write_tree(std::ostream& s, const CObject& root, const Format& f,
                       const Context& options = {}) {
    const CObject* roots[] = {&root};
    detail::literal(s, encode_tree_section(roots, f, options));
}
namespace detail {
// Retain owning instances until the entire tree/forest has been read. Embedded
// values can move during staged assignment; the finalizer discovers their final addresses.
using TreePopulation = memory::Vector<std::shared_ptr<CObject>>;
inline void finalize_tree_population(const TreePopulation& nodes, const Format& f,
                                     const Context& c) {
    memory::Vector<std::shared_ptr<const CUnknownClass>> classes;
    memory::Vector<std::shared_ptr<const CUnknownPropertySet>> properties;
    UnknownPopulationBuilder::finalize(nodes, f, c, classes, properties);
}
inline void install_tree_reader(Context& c, const Format& f, std::size_t& count,
                                TreeUnknownBases& unknown_bases, TreePopulation& nodes,
                                bool discovered = false) {
    c.defer_unknown_population = true;
    const bool recover = c.unknown_classes == UnknownClassPolicy::preserve ||
                         c.unknown_fields == UnknownFieldPolicy::preserve ||
                         c.unknown_fields == UnknownFieldPolicy::delegate;
    auto resolve = [&f, &count, &unknown_bases](std::string_view name,
                                                const Context& child) -> const CClassInfo* {
        if (!child.max_depth || count >= child.max_collection)
            throw Error("tree object limit exceeded");
        ++count;
        auto cls = detail::graph_class(name, f, child);
        if (!cls && child.load_graph_class && !unknown_bases.contains(std::string(name))) {
            child.load_graph_class(name, f);
            cls = detail::graph_class(name, f, child);
        }
        if (cls && (unknown_bases.contains(std::string(name)) ||
                    (child.allow_graph_class && !child.allow_graph_class(*cls))))
            throw Error("rejected tree class: " + std::string(name));
        return cls;
    };
    c.read_tree_object = [&f, resolve, &unknown_bases, &nodes, recover,
                          discovered](std::istream& in, const CClassInfo& base,
                                      const Context& child, bool root) -> std::shared_ptr<CObject> {
        auto name = tree_header_read(in, f, root ? nullptr : &base, child);
        if (name.empty())
            return {};
        auto known = resolve(name, child);
        if (!known) {
            if (child.unknown_classes != UnknownClassPolicy::preserve || !recoverable_tree_class(f))
                throw Error("unknown tree class: " + name);
            auto prior = unknown_bases.find(name);
            auto native = discovered && prior != unknown_bases.end() ? prior->second : nullptr;
            if (!native && child.unknown_base_for)
                native = child.unknown_base_for(name);
            if (!native && root)
                native = child.unknown_root_base;
            if (!native)
                native = prior == unknown_bases.end() ? &base : prior->second;
            if (!native->is_a(base) || !allow_unknown_tree_class(name, *native, child))
                throw Error("incompatible or rejected unknown tree class: " + name);
            remember_tree_unknown_base(unknown_bases, name, *native);
            auto object = memory::share(::lo6rs::detail::make_unknown(*native));
            if (!object->class_info().is_a(*native))
                throw Error("rejected unknown tree placeholder: " + name);
            auto data = std::make_unique<GenericData>();
            data->format = f.id;
            data->unknown_class_name = name;
            data->unknown_base = native;
            object->replace_generic_data(std::move(data));
            read_tree_body(in, *object, f, child);
            nodes.push_back(object);
            return object;
        }
        const auto& cls = *known;
        if (!cls.is_a(base) || !cls.constructible())
            throw Error("incompatible or nonconstructible tree class: " + name);
        auto constructed =
            f.tree_construct_read ? f.tree_construct_read(in, cls, child) : cls.create();
        if (!constructed || &constructed->class_info() != &cls || !in)
            throw Error("invalid tree construction result or parameters: " + name);
        if (f.tree_construct_read)
            cls.validate_factory_result(*constructed);
        auto object = memory::share(std::move(constructed));
        read_tree_body(in, *object, f, child);
        if (recover)
            nodes.push_back(object);
        return object;
    };
    c.read_tree_value = [&f, resolve](std::istream& in, CObject& object, const Context& child) {
        auto name = tree_header_read(in, f, &object.class_info(), child);
        if (name.empty() || resolve(name, child) != &object.class_info())
            throw Error("incompatible embedded tree class");
        if (f.tree_embedded_parameters_read) {
            f.tree_embedded_parameters_read(in, object, child);
            if (!in)
                throw Error("invalid embedded tree construction parameters");
        }
        read_tree_body(in, object, f, child);
    };
}
inline void check_tree_read(const std::istream& s, const Format& f, const Context& options) {
    check_format(f);
    graph_context(options);
    if (!tree_headers(f))
        throw Error("format does not support self-describing trees");
    if (!s)
        throw Error("tree input stream is invalid");
}
inline std::shared_ptr<CObject> read_tree_root(std::istream& in, const CClassInfo& expected,
                                               const Context& c) {
    auto root = c.read_tree_object(in, expected, c, true);
    if (!root || in.bad() || in.fail())
        throw Error("invalid tree root or input");
    return root;
}
} // namespace detail
inline std::shared_ptr<CObject>
read_tree(std::istream& s, const Format& f, const Context& options = {},
          const CClassInfo& expected = CObject::static_class_info()) {
    detail::check_tree_read(s, f, options);
    std::size_t count = 0;
    Context c = options;
    detail::TreeUnknownBases unknown_bases;
    detail::TreePopulation nodes;
    detail::LimitedInput bounded(s.rdbuf(), c.max_graph_bytes);
    std::istream in(&bounded);
    std::optional<std::string> captured;
    if (detail::tree_discovery_supported(f, options)) {
        detail::TreeDiscovery discovery(f, options);
        captured = discovery.capture_root(in, expected);
        discovery.finish(unknown_bases);
    }
    detail::install_tree_reader(c, f, count, unknown_bases, nodes, captured.has_value());
    std::shared_ptr<CObject> root;
    if (captured) {
        std::istringstream replay(std::move(*captured));
        root = detail::read_tree_root(replay, expected, c);
        if (replay.rdbuf()->sgetc() != EOF)
            throw Error("trailing captured tree data");
    } else
        root = detail::read_tree_root(in, expected, c);
    detail::finalize_tree_population(nodes, f, c);
    return root;
}
// Read exactly the externally framed byte count, with no seeking or reads
// past the section. An empty section is a valid empty forest. A caller can
// enforce its own exact root count/types before publishing the result.
inline memory::Vector<std::shared_ptr<CObject>>
read_tree_section(std::istream& s, std::size_t byte_count, const Format& f,
                  const Context& options = {},
                  const CClassInfo& expected = CObject::static_class_info()) {
    detail::check_tree_read(s, f, options);
    if (byte_count > options.max_graph_bytes)
        throw Error("tree section byte limit exceeded");
    std::size_t count = 0;
    Context c = options;
    detail::TreeUnknownBases unknown_bases;
    detail::TreePopulation nodes;
    const bool discover = detail::tree_discovery_supported(f, options);
    std::optional<detail::TreeDiscovery> discovery;
    if (discover)
        discovery.emplace(f, options);
    else
        detail::install_tree_reader(c, f, count, unknown_bases, nodes);
    detail::LimitedInput bounded(s.rdbuf(), byte_count);
    std::istream in(&bounded);
    memory::Vector<std::shared_ptr<CObject>> roots;
    memory::Vector<std::string> captured;
    while (bounded.remaining()) {
        if (f.tree_section_separator_read)
            f.tree_section_separator_read(in);
        if (in.bad() || in.fail() || (in.eof() && bounded.remaining()))
            throw Error("truncated tree section or invalid separator");
        if (!bounded.remaining())
            break;
        auto before = bounded.remaining();
        if (discovery)
            captured.push_back(discovery->capture_root(in, expected));
        else
            roots.push_back(detail::read_tree_root(in, expected, c));
        if (bounded.remaining() >= before)
            throw Error("tree section reader made no progress");
    }
    if (discovery) {
        discovery->finish(unknown_bases);
        discovery.reset();
        detail::install_tree_reader(c, f, count, unknown_bases, nodes, true);
        for (auto& bytes : captured) {
            std::istringstream replay(std::move(bytes));
            roots.push_back(detail::read_tree_root(replay, expected, c));
            if (replay.rdbuf()->sgetc() != EOF)
                throw Error("trailing captured tree data");
        }
    }
    detail::finalize_tree_population(nodes, f, c);
    return roots;
}
inline std::shared_ptr<CObject>
read_tree_strict(std::istream& s, const Format& f, const Context& options = {},
                 const CClassInfo& expected = CObject::static_class_info()) {
    return read_tree(s, f, detail::strict_read_options(options), expected);
}
template <class... Bases>
std::shared_ptr<CObject>
read_tree_permissive(std::istream& s, const Format& f, const Context& options = {},
                     const CClassInfo& expected = CObject::static_class_info()) {
    return read_tree(s, f, detail::permissive_read_options<Bases...>(options), expected);
}
inline memory::Vector<std::shared_ptr<CObject>>
read_tree_section_strict(std::istream& s, std::size_t size, const Format& f,
                         const Context& options = {},
                         const CClassInfo& expected = CObject::static_class_info()) {
    return read_tree_section(s, size, f, detail::strict_read_options(options), expected);
}
template <class... Bases>
memory::Vector<std::shared_ptr<CObject>>
read_tree_section_permissive(std::istream& s, std::size_t size, const Format& f,
                             const Context& options = {},
                             const CClassInfo& expected = CObject::static_class_info()) {
    return read_tree_section(s, size, f, detail::permissive_read_options<Bases...>(options),
                             expected);
}
} // namespace lo6rs::serialization
