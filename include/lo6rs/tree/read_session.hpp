/** @file
 * @brief Scoped tree construction, embedded values and final population ownership.
 */
#pragma once
#include <lo6rs/tree/framing.hpp>
#include <lo6rs/detail/class_names.hpp>
#include <lo6rs/detail/object_construction.hpp>
#include <lo6rs/detail/reconstruction_context.hpp>

namespace lo6rs::serialization::detail {
// Retain recovery-population instances until the entire tree/forest has been read. Embedded
// values can move during staged assignment; the finalizer discovers their final addresses.
using TreePopulation = memory::Vector<std::shared_ptr<CObject>>;
inline void finalize_tree_population(const TreePopulation& nodes, const Format& f,
                                     const Context& c) {
    memory::Vector<std::shared_ptr<const CUnknownClass>> classes;
    memory::Vector<std::shared_ptr<const CUnknownPropertySet>> properties;
    UnknownPopulationBuilder::finalize(nodes, f, c, classes, properties);
}
/// A document-local reader. Context callbacks borrow this session; it must
/// outlive all nested reads and the final population recovery pass.
class TreeReadSession {
    const Format& f_;
    std::size_t count_ = 0;
    TreeUnknownBases unknown_bases_;
    TreePopulation nodes_;
    bool recover_ = false;
    bool discovered_ = false;

    const CClassInfo* resolve(std::string_view name, const Context& child) {
        if (!child.max_depth || count_ >= child.max_collection)
            throw Error("tree object limit exceeded");
        ++count_;
        auto cls = detail::graph_class(name, f_, child);
        if (!cls && child.load_graph_class && !unknown_bases_.contains(std::string(name))) {
            child.load_graph_class(name, f_);
            cls = detail::graph_class(name, f_, child);
        }
        if (cls && (unknown_bases_.contains(std::string(name)) ||
                    (child.allow_graph_class && !child.allow_graph_class(*cls))))
            throw Error("rejected tree class: " + std::string(name));
        return cls;
    }
    std::shared_ptr<CObject> read_node(std::istream& in, const CClassInfo& base,
                                       const Context& child, bool root) {
        auto name = tree_header_read(in, f_, root ? nullptr : &base, child);
        if (name.empty())
            return {};
        auto known = resolve(name, child);
        if (!known) {
            if (child.unknown_classes != UnknownClassPolicy::preserve || !recoverable_tree_class(f_))
                throw Error("unknown tree class: " + name);
            auto prior = unknown_bases_.find(name);
            auto native = discovered_ && prior != unknown_bases_.end() ? prior->second : nullptr;
            if (!native && child.unknown_base_for)
                native = child.unknown_base_for(name);
            if (!native && root)
                native = child.unknown_root_base;
            if (!native)
                native = prior == unknown_bases_.end() ? &base : prior->second;
            if (!native->is_a(base) || !allow_unknown_class(name, *native, child))
                throw Error("incompatible or rejected unknown tree class: " + name);
            remember_tree_unknown_base(unknown_bases_, name, *native);
            auto object = construct_unknown_object(name, *native, f_);
            read_tree_body(in, *object, f_, child);
            nodes_.push_back(object);
            return object;
        }
        const auto& cls = *known;
        if (!cls.is_a(base) || !cls.constructible())
            throw Error("incompatible or nonconstructible tree class: " + name);
        auto object = memory::share(construct_document_object(in, cls, f_.tree_construct_read,
                                                              child));
        read_tree_body(in, *object, f_, child);
        if (recover_)
            nodes_.push_back(object);
        return object;
    }
    std::shared_ptr<CObject> read_edge(std::istream& in, ObjectReadEdge edge,
                                      const Context& child) {
        if (edge.kind == ObjectEdgeKind::shared)
            return read_node(in, edge.declared_class(), child.nested(), false);
        // The existing root-owned tree API cannot retain a separately
        // allocated target reached exclusively through a non-owning edge.
        // Keep that representation/ownership restriction in the reader,
        // rather than in each pointer codec.
        const auto& codec = edge.codec_format();
        if (!tree_headers(codec) ||
            !tree_header_read(in, codec, &edge.declared_class(), child).empty())
            throw Error("tree cannot represent a non-owning object reference");
        return {};
    }
    void read_value(std::istream& in, CObject& object, const Context& child) {
        auto name = tree_header_read(in, f_, &object.class_info(), child);
        if (name.empty() || resolve(name, child) != &object.class_info())
            throw Error("incompatible embedded tree class");
        if (f_.tree_embedded_parameters_read) {
            f_.tree_embedded_parameters_read(in, object, child);
            if (!in)
                throw Error("invalid embedded tree construction parameters");
        }
        read_tree_body(in, object, f_, child);
    }

public:
    explicit TreeReadSession(const Format& f) : f_(f) {}
    TreeReadSession(const TreeReadSession&) = delete;
    TreeReadSession& operator=(const TreeReadSession&) = delete;

    TreeUnknownBases& unknown_bases() noexcept {
        return unknown_bases_;
    }
    void install(Context& c, bool discovered = false) {
        discovered_ = discovered;
        recover_ = c.unknown_classes == UnknownClassPolicy::preserve ||
                   c.unknown_fields == UnknownFieldPolicy::preserve ||
                   c.unknown_fields == UnknownFieldPolicy::delegate;
        c.defer_unknown_population = true;
        c.read_object_edge = [this](std::istream& in, ObjectReadEdge edge, const Context& child) {
            return read_edge(in, edge, child);
        };
        c.read_object_value = [this](std::istream& in, CObject& object, const Context& child) {
            read_value(in, object, child);
        };
    }
    std::shared_ptr<CObject> read_root(std::istream& in, const CClassInfo& expected,
                                        const Context& c) {
        auto root = read_node(in, expected, c, true);
        if (!root || in.bad() || in.fail())
            throw Error("invalid tree root or input");
        return root;
    }
    void finalize(const Context& c) {
        finalize_tree_population(nodes_, f_, c);
    }
};
inline void check_tree_read(const std::istream& s, const Format& f, const Context& options) {
    check_format(f);
    graph_context(options);
    if (!tree_headers(f))
        throw Error("format does not support self-describing trees");
    if (!s)
        throw Error("tree input stream is invalid");
}
} // namespace lo6rs::serialization::detail
