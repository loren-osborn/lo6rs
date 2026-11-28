#pragma once
#include <lo6rs/graph.hpp>
#include <span>
namespace lo6rs::serialization {
namespace detail {
// Do not allow a custom body to silently omit, repeat, or suppress a failure
// of the ordinary reflected reconstruction. Hooks are synchronous consumer code.
template <class Hook, class Reflected>
void tree_body(Hook&& hook, Reflected&& reflected) {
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
inline void read_tree_body(std::istream& in, CObject& object, const Format& f,
                           const Context& c) {
    if (!f.tree_body_read)
        return read_object(in, object, f, c);
    tree_body([&](const auto& next) { f.tree_body_read(in, object, c, next); },
              [&] { read_object(in, object, f, c); });
    if (in.bad() || in.fail())
        throw Error("custom tree body read failed");
}
// A missing class cannot interpret construction parameters or specialized
// bodies without its schema. Restrict fallback to ordinary named bodies.
inline bool tree_unknown_supported(const Format& f) {
    return f.next_field && f.read_generic && f.write_generic &&
           !f.tree_construct_read && !f.tree_body_read;
}
inline void authorize_unknown_tree(std::string_view name, const CClassInfo& base,
                                   const Context& c) {
    if ((c.allow_graph_class && !c.allow_unknown_graph_class) ||
        (c.allow_unknown_graph_class && !c.allow_unknown_graph_class(name, base)))
        throw Error("rejected unknown tree class: " + std::string(name));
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
    memory::UnorderedMap<std::string, const CClassInfo*> unresolved;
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
        if (child.allow_graph_class && !child.allow_graph_class(cls))
            throw Error("rejected tree class");
        std::string_view name;
        if (auto data = object->generic_data(); data && data->graph_identity_context)
            throw Error("graph opaque data requires original graph identity context");
        if (auto data = object->generic_data(); data && data->unknown_class_name) {
            if (child.unknown_classes != UnknownClassPolicy::preserve ||
                !detail::tree_unknown_supported(f) || data->format != f.id ||
                !data->unknown_base || !cls.is_a(*data->unknown_base) ||
                (declared && !data->unknown_base->is_a(*declared)))
                throw Error("unresolved tree class requires compatible original format and base");
            name = *data->unknown_class_name;
            if (name.empty() || name.size() > child.max_string)
                throw Error("invalid unresolved tree class name");
            detail::authorize_unknown_tree(name, *data->unknown_base, child);
            auto [i, fresh] = unresolved.emplace(name, data->unknown_base);
            if (!fresh && i->second != data->unknown_base)
                throw Error("inconsistent unknown tree class base");
        } else {
            const auto& names = detail::graph_class_name(cls, child);
            name = f.human_readable ? names.human : names.programmatic;
            if (name.empty() || detail::graph_class(name, f, child) != &cls)
                throw Error("unregistered tree class");
        }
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
struct TreeRecovery {
    memory::UnorderedSet<std::string> requested;
    memory::UnorderedMap<std::string, const CClassInfo*> unresolved;
    memory::Vector<std::shared_ptr<CObject>> nodes;
    void finalize(const Format& f, const Context& c) {
        UnknownDefinitionSnapshot snapshot;
        snapshot.finalize(nodes, f, c);
    }
};
inline void install_tree_reader(Context& c, const Format& f, std::size_t& count,
                                TreeRecovery& recovery) {
    auto resolve = [&f, &count, &recovery](const std::string& name, const Context& child) {
        if (!child.max_depth || count >= child.max_collection)
            throw Error("tree object limit exceeded");
        ++count;
        auto cls = detail::graph_class(name, f, child);
        if (!cls && child.load_graph_class && recovery.requested.insert(name).second) {
            child.load_graph_class(name, f);
            cls = detail::graph_class(name, f, child);
        }
        if (cls && (child.allow_graph_class && !child.allow_graph_class(*cls)))
            throw Error("rejected tree class: " + name);
        if (cls && recovery.unresolved.contains(name))
            throw Error("tree class became authoritative during recovery: " + name);
        return cls;
    };
    c.read_tree_object = [&f, &recovery, resolve](std::istream& in, const CClassInfo& base,
                                      const Context& child, bool root) -> std::shared_ptr<CObject> {
        auto name = tree_header_read(in, f, root ? nullptr : &base, child);
        if (name.empty())
            return {};
        auto cls = resolve(name, child);
        std::unique_ptr<CObject> constructed;
        if (cls) {
            if (!cls->is_a(base) || !cls->constructible())
                throw Error("incompatible or nonconstructible tree class: " + name);
            constructed = f.tree_construct_read ? f.tree_construct_read(in, *cls, child)
                                                 : cls->create();
            if (!constructed || &constructed->class_info() != cls || !in)
                throw Error("invalid tree construction result or parameters: " + name);
            if (f.tree_construct_read)
                cls->validate_factory_result(*constructed);
        } else {
            if (child.unknown_classes != UnknownClassPolicy::preserve || !tree_unknown_supported(f))
                throw Error("unknown tree class: " + name);
            auto expected = root && child.unknown_root_base ? child.unknown_root_base : &base;
            auto inferred = child.unknown_base_for ? child.unknown_base_for(name) : nullptr;
            if (!inferred)
                inferred = expected;
            if (!expected->is_a(base) || !inferred->is_a(*expected))
                throw Error("incompatible unknown tree base hint: " + name);
            // Until structural discovery supports class-wide narrowing, reject
            // inconsistent constraints rather than publish incompatible instances.
            auto [i, fresh] = recovery.unresolved.emplace(name, inferred);
            if (!fresh && i->second != inferred)
                throw Error("unknown tree class requires consistent native base hints: " + name);
            authorize_unknown_tree(name, *inferred, child);
            constructed = ::lo6rs::detail::make_unknown(*inferred);
            if (!constructed || !constructed->class_info().is_a(*inferred) ||
                (child.allow_graph_class && !child.allow_graph_class(constructed->class_info())))
                throw Error("rejected unknown tree placeholder: " + name);
            auto data = std::make_unique<GenericData>();
            data->format = f.id;
            data->unknown_class_name = name;
            data->unknown_base = inferred;
            constructed->replace_generic_data(std::move(data));
        }
        auto object = memory::share(std::move(constructed));
        if (child.unknown_classes == UnknownClassPolicy::preserve ||
            child.unknown_fields != UnknownFieldPolicy::reject)
            recovery.nodes.push_back(object);
        read_tree_body(in, *object, f, child);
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
inline std::shared_ptr<CObject> read_tree(std::istream& s, const Format& f,
                                         const Context& options = {},
                                         const CClassInfo& expected = CObject::static_class_info()) {
    detail::check_tree_read(s, f, options);
    std::size_t count = 0;
    Context c = options;
    detail::TreeRecovery recovery;
    detail::install_tree_reader(c, f, count, recovery);
    detail::LimitedInput bounded(s.rdbuf(), c.max_graph_bytes);
    std::istream in(&bounded);
    auto root = detail::read_tree_root(in, expected, c);
    recovery.finalize(f, c);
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
    detail::TreeRecovery recovery;
    detail::install_tree_reader(c, f, count, recovery);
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
    recovery.finalize(f, c);
    return roots;
}
inline std::shared_ptr<CObject> read_tree_strict(
    std::istream& s, const Format& f, const Context& options = {},
    const CClassInfo& expected = CObject::static_class_info()) {
    return read_tree(s, f, detail::strict_read_options(options), expected);
}
template <class... Bases>
std::shared_ptr<CObject> read_tree_permissive(
    std::istream& s, const Format& f, const Context& options = {},
    const CClassInfo& expected = CObject::static_class_info()) {
    return read_tree(s, f, detail::permissive_read_options<Bases...>(options), expected);
}
inline memory::Vector<std::shared_ptr<CObject>> read_tree_section_strict(
    std::istream& s, std::size_t size, const Format& f, const Context& options = {},
    const CClassInfo& expected = CObject::static_class_info()) {
    return read_tree_section(s, size, f, detail::strict_read_options(options), expected);
}
template <class... Bases>
memory::Vector<std::shared_ptr<CObject>> read_tree_section_permissive(
    std::istream& s, std::size_t size, const Format& f, const Context& options = {},
    const CClassInfo& expected = CObject::static_class_info()) {
    return read_tree_section(s, size, f, detail::permissive_read_options<Bases...>(options), expected);
}
} // namespace lo6rs::serialization
