/** @file
 * @brief Scoped tree construction, embedded values and final population ownership.
 */
#pragma once
#include <lo6rs/tree/framing.hpp>
#include <lo6rs/detail/class_names.hpp>
#include <lo6rs/detail/reconstruction_context.hpp>

namespace lo6rs::serialization::detail {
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
            if (!native->is_a(base) || !allow_unknown_class(name, *native, child))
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
} // namespace lo6rs::serialization::detail
