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
inline void finalize_tree_population(const TreePopulation& nodes, const CFormat& f,
                                     const CContext& c) {
    memory::Vector<std::shared_ptr<const CUnknownClass>> classes;
    memory::Vector<std::shared_ptr<const CUnknownPropertySet>> properties;
    CUnknownPopulationBuilder::finalize(nodes, f, c, classes, properties);
}
/// A document-local reader. Context callbacks borrow this session; it must
/// outlive all nested reads and the final population recovery pass.
class CTreeReadSession {
    const CFormat& m_format;
    std::size_t m_count = 0;
    TreeUnknownBases m_unknownBases;
    TreePopulation m_nodes;
    bool m_recover = false;
    bool m_discovered = false;

    const CClassInfo* resolve(std::string_view name, const CContext& child) {
        if (!child.max_depth || m_count >= child.max_collection)
            throw CError("tree object limit exceeded");
        ++m_count;
        auto pCls = detail::graph_class(name, m_format, child);
        if (!pCls && child.load_graph_class && !m_unknownBases.contains(std::string(name))) {
            child.load_graph_class(name, m_format);
            pCls = detail::graph_class(name, m_format, child);
        }
        if (pCls && (m_unknownBases.contains(std::string(name)) ||
                    (child.allow_graph_class && !child.allow_graph_class(*pCls))))
            throw CError("rejected tree class: " + std::string(name));
        return pCls;
    }
    std::shared_ptr<CObject> read_node(std::istream& in, const CClassInfo& base,
                                       const CContext& child, bool root) {
        auto name = tree_header_read(in, m_format, root ? nullptr : &base, child);
        if (name.empty())
            return {};
        auto pKnown = resolve(name, child);
        if (!pKnown) {
            if (child.unknown_classes != UnknownClassPolicy::PRESERVE ||
                !recoverable_tree_class(m_format))
                throw CError("unknown tree class: " + name);
            auto prior = m_unknownBases.find(name);
            auto pNative = m_discovered && prior != m_unknownBases.end() ? prior->second : nullptr;
            if (!pNative && child.unknown_base_for)
                pNative = child.unknown_base_for(name);
            if (!pNative && root)
                pNative = child.unknown_root_base;
            if (!pNative)
                pNative = prior == m_unknownBases.end() ? &base : prior->second;
            if (!pNative->isA(base) || !allow_unknown_class(name, *pNative, child))
                throw CError("incompatible or rejected unknown tree class: " + name);
            remember_tree_unknown_base(m_unknownBases, name, *pNative);
            auto object = construct_unknown_object(name, *pNative, m_format);
            read_tree_body(in, *object, m_format, child);
            m_nodes.push_back(object);
            return object;
        }
        const auto& cls = *pKnown;
        if (!cls.isA(base) || !cls.constructible())
            throw CError("incompatible or nonconstructible tree class: " + name);
        auto object =
            memory::share(construct_document_object(in, cls, m_format.tree_construct_read, child));
        read_tree_body(in, *object, m_format, child);
        if (m_recover)
            m_nodes.push_back(object);
        return object;
    }
    std::shared_ptr<CObject> read_edge(std::istream& in, CObjectReadEdge edge,
                                       const CContext& child) {
        if (edge.kind == ObjectEdgeKind::SHARED)
            return read_node(in, edge.declared_class(), child.nested(), false);
        // The existing root-owned tree API cannot retain a separately
        // allocated target reached exclusively through a non-owning edge.
        // Keep that representation/ownership restriction in the reader,
        // rather than in each pointer codec.
        const auto& codec = edge.codec_format();
        if (!tree_headers(codec) ||
            !tree_header_read(in, codec, &edge.declared_class(), child).empty())
            throw CError("tree cannot represent a non-owning object reference");
        return {};
    }
    void readValue(std::istream& in, CObject& object, const CContext& child) {
        auto name = tree_header_read(in, m_format, &object.classInfo(), child);
        if (name.empty() || resolve(name, child) != &object.classInfo())
            throw CError("incompatible embedded tree class");
        if (m_format.tree_embedded_parameters_read) {
            m_format.tree_embedded_parameters_read(in, object, child);
            if (!in)
                throw CError("invalid embedded tree construction parameters");
        }
        read_tree_body(in, object, m_format, child);
    }

public:
    explicit CTreeReadSession(const CFormat& f) : m_format(f) {}
    CTreeReadSession(const CTreeReadSession&) = delete;
    CTreeReadSession& operator=(const CTreeReadSession&) = delete;

    TreeUnknownBases& unknown_bases() noexcept {
        return m_unknownBases;
    }
    void install(CContext& c, bool discovered = false) {
        m_discovered = discovered;
        m_recover = c.requests_unknown_recovery();
        c.read_object_edge = [this](std::istream& in, CObjectReadEdge edge, const CContext& child) {
            return read_edge(in, edge, child);
        };
        c.read_object_value = [this](std::istream& in, CObject& object, const CContext& child) {
            readValue(in, object, child);
        };
    }
    std::shared_ptr<CObject> read_root(std::istream& in, const CClassInfo& expected,
                                       const CContext& c) {
        auto root = read_node(in, expected, c, true);
        if (!root || in.bad() || in.fail())
            throw CError("invalid tree root or input");
        return root;
    }
    void finalize(const CContext& c) {
        finalize_tree_population(m_nodes, m_format, c);
    }
};
inline void check_tree_read(const std::istream& s, const CFormat& f, const CContext& options) {
    check_format(f);
    graph_context(options);
    if (!tree_headers(f))
        throw CError("format does not support self-describing trees");
    if (!s)
        throw CError("tree input stream is invalid");
}
} // namespace lo6rs::serialization::detail
