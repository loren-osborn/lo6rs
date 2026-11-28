#pragma once
#include <lo6rs/graph.hpp>
namespace lo6rs::serialization {
// Tree documents own their children through shared_ptr or embedded values.
// They do not represent aliases, cycles or non-null borrowed references.
inline void write_tree(std::ostream& s, const CObject& root, const Format& f,
                       const Context& options = {}) {
    detail::check_format(f);
    detail::graph_context(options);
    if (options.retained_graph_identities)
        throw Error("tree does not accept graph identity history");
    if (!f.tree_class_write || !f.tree_class_read)
        throw Error("format does not support self-describing trees");
    Context c = options;
    memory::UnorderedSet<const CObject*> seen;
    c.write_tree_object = [&](std::ostream& out, const CObject* object, const Context& child) {
        if (!object) {
            f.tree_class_write(out, {}, child);
            return;
        }
        if (!child.max_depth || seen.size() >= child.max_collection)
            throw Error("tree object limit exceeded");
        if (!seen.insert(object).second)
            throw Error("tree cannot represent repeated object identity");
        if (auto data = object->generic_data(); data && data->unknown_class_name)
            throw Error("unresolved class tree writing not implemented");
        const auto& cls = object->class_info();
        const auto& names = detail::graph_class_name(cls, child);
        auto name = f.human_readable ? names.human : names.programmatic;
        if (name.empty() || detail::graph_class(name, f, child) != &cls ||
            (child.allow_graph_class && !child.allow_graph_class(cls)))
            throw Error("unregistered or rejected tree class");
        f.tree_class_write(out, name, child);
        write_object(out, *object, f, child);
    };
    // Stage the complete document so an alias or invalid property does not
    // leave a partially serialized tree in the destination stream.
    std::stringbuf buffer;
    auto remaining = c.max_graph_bytes;
    detail::LimitedOutput bounded(&buffer, remaining);
    std::ostream out(&bounded);
    c.write_tree_object(out, &root, c);
    if (f.tree_finish_write)
        f.tree_finish_write(out);
    if (!out)
        throw Error("tree write failed or byte budget exceeded");
    detail::literal(s, buffer.str());
}
inline std::shared_ptr<CObject> read_tree(std::istream& s, const Format& f,
                                         const Context& options = {},
                                         const CClassInfo& expected = CObject::static_class_info()) {
    detail::check_format(f);
    detail::graph_context(options);
    if (options.retained_graph_identities)
        throw Error("tree does not accept graph identity history");
    if (!f.tree_class_read || !f.tree_class_write)
        throw Error("format does not support self-describing trees");
    Context c = options;
    std::size_t count = 0;
    auto resolve = [&](std::string_view name, const Context& child) -> const CClassInfo& {
        if (!child.max_depth || count >= child.max_collection)
            throw Error("tree object limit exceeded");
        ++count;
        auto cls = detail::graph_class(name, f, child);
        if (!cls && child.load_graph_class) {
            child.load_graph_class(name, f);
            cls = detail::graph_class(name, f, child);
        }
        if (!cls || (child.allow_graph_class && !child.allow_graph_class(*cls)))
            throw Error("unknown or rejected tree class: " + std::string(name));
        return *cls;
    };
    c.read_tree_object = [&](std::istream& in, const CClassInfo& base, const Context& child)
        -> std::shared_ptr<CObject> {
        auto name = f.tree_class_read(in, child);
        if (name.empty())
            return {};
        auto& cls = resolve(name, child);
        if (!cls.is_a(base) || !cls.constructible())
            throw Error("incompatible or nonconstructible tree class: " + name);
        auto object = memory::share(cls.create());
        read_object(in, *object, f, child);
        return object;
    };
    c.read_tree_value = [&](std::istream& in, CObject& object, const Context& child) {
        auto name = f.tree_class_read(in, child);
        if (name.empty() || &resolve(name, child) != &object.class_info())
            throw Error("incompatible embedded tree class");
        read_object(in, object, f, child);
    };
    if (!s)
        throw Error("tree input stream is invalid");
    detail::LimitedInput bounded(s.rdbuf(), c.max_graph_bytes);
    std::istream in(&bounded);
    auto root = c.read_tree_object(in, expected, c);
    if (!root || in.bad() || in.fail())
        throw Error("invalid tree root or input");
    return root;
}
} // namespace lo6rs::serialization
