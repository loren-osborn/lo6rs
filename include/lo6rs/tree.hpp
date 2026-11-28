#pragma once
#include <lo6rs/graph.hpp>
#include <span>
namespace lo6rs::serialization {
namespace detail {
// Do not allow a custom body to silently omit, repeat, or suppress a failure
// of the ordinary reflected reconstruction. Hooks are synchronous consumer code.
template <class Hook, class Reflected> void tree_body(Hook&& hook, Reflected&& reflected) {
    bool invoked = false, repeated = false, completed = false;
    const std::function<void()> once = [&] {
        if (invoked) {
            repeated = true;
            throw Error("repeated reflected tree body");
        }
        invoked = true;
        reflected();
        completed = true;
    };
    hook(once);
    if (!completed || repeated)
        throw Error("custom tree body must complete the reflected body exactly once");
}
inline void write_tree_body(std::ostream& out, const CObject& object, const Format& f,
                            const Context& c) {
    if (!f.tree_body_write)
        return write_object(out, object, f, c);
    tree_body([&](const auto& next) { f.tree_body_write(out, object, c, next); },
              [&] { write_object(out, object, f, c); });
    if (!out)
        throw Error("custom tree body write failed");
}
inline void read_tree_body(std::istream& in, CObject& object, const Format& f, const Context& c) {
    if (!f.tree_body_read)
        return read_object(in, object, f, c);
    tree_body([&](const auto& next) { f.tree_body_read(in, object, c, next); },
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
        if (auto data = object->generic_data(); data && data->unknown_class_name) {
            auto& name = *data->unknown_class_name;
            auto base = data->unknown_base;
            if (child.unknown_classes != UnknownClassPolicy::preserve ||
                !detail::recoverable_tree_class(f) || data->format != f.id || !base ||
                !cls.is_a(*base) || (declared && !base->is_a(*declared)) ||
                !detail::allow_unknown_tree_class(name, *base, child) ||
                (child.allow_graph_class && !child.allow_graph_class(cls)))
                throw Error("unresolved tree class cannot be written: " + std::string(name));
            detail::remember_tree_unknown_base(unknown_bases, name, *base);
            detail::tree_header_write(out, f, name, declared, child);
            detail::write_tree_body(out, *object, f, child);
            return;
        }
        const auto& names = detail::graph_class_name(cls, child);
        auto name = f.human_readable ? names.human : names.programmatic;
        if (name.empty() || detail::graph_class(name, f, child) != &cls ||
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
// values can be moved during staged assignment and are not tracked here.
using TreePopulation = memory::Vector<std::shared_ptr<CObject>>;
inline void finalize_tree_population(const TreePopulation& nodes, const Format& f,
                                     const Context& c) {
    memory::Vector<std::shared_ptr<const CUnknownClass>> classes;
    memory::Vector<std::shared_ptr<const CUnknownPropertySet>> properties;
    UnknownPopulationBuilder::finalize(nodes, f, c, classes, properties);
}
inline void install_tree_reader(Context& c, const Format& f, std::size_t& count,
                                TreeUnknownBases& unknown_bases, TreePopulation& nodes) {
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
    c.read_tree_object = [&f, resolve, &unknown_bases, &nodes, recover](
                             std::istream& in, const CClassInfo& base, const Context& child,
                             bool root) -> std::shared_ptr<CObject> {
        auto name = tree_header_read(in, f, root ? nullptr : &base, child);
        if (name.empty())
            return {};
        auto known = resolve(name, child);
        if (!known) {
            if (child.unknown_classes != UnknownClassPolicy::preserve || !recoverable_tree_class(f))
                throw Error("unknown tree class: " + name);
            auto native = child.unknown_base_for ? child.unknown_base_for(name) : nullptr;
            if (!native && root)
                native = child.unknown_root_base;
            if (!native) {
                auto prior = unknown_bases.find(name);
                native = prior == unknown_bases.end() ? &base : prior->second;
            }
            if (!native->is_a(base) || !allow_unknown_tree_class(name, *native, child))
                throw Error("incompatible or rejected unknown tree class: " + name);
            remember_tree_unknown_base(unknown_bases, name, *native);
            auto object = memory::share(::lo6rs::detail::make_unknown(*native));
            if (!object->class_info().is_a(*native) ||
                (child.allow_graph_class && !child.allow_graph_class(object->class_info())))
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
    detail::install_tree_reader(c, f, count, unknown_bases, nodes);
    detail::LimitedInput bounded(s.rdbuf(), c.max_graph_bytes);
    std::istream in(&bounded);
    auto root = detail::read_tree_root(in, expected, c);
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
    detail::install_tree_reader(c, f, count, unknown_bases, nodes);
    detail::LimitedInput bounded(s.rdbuf(), byte_count);
    std::istream in(&bounded);
    memory::Vector<std::shared_ptr<CObject>> roots;
    while (bounded.remaining()) {
        if (f.tree_section_separator_read)
            f.tree_section_separator_read(in);
        if (in.bad() || in.fail() || (in.eof() && bounded.remaining()))
            throw Error("truncated tree section or invalid separator");
        if (!bounded.remaining())
            break;
        auto before = bounded.remaining();
        roots.push_back(detail::read_tree_root(in, expected, c));
        if (bounded.remaining() >= before)
            throw Error("tree section reader made no progress");
    }
    detail::finalize_tree_population(nodes, f, c);
    return roots;
}
} // namespace lo6rs::serialization
