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
        if (!child.m_maxDepth || m_count >= child.m_maxCollection)
            throw CError("tree object limit exceeded");
        ++m_count;
        auto pCls = detail::graph_class(name, m_format, child);
        if (!pCls && child.m_loadGraphClass && !m_unknownBases.contains(std::string(name))) {
            child.m_loadGraphClass(name, m_format);
            pCls = detail::graph_class(name, m_format, child);
        }
        if (pCls && (m_unknownBases.contains(std::string(name)) ||
                    (child.m_allowGraphClass && !child.m_allowGraphClass(*pCls))))
            throw CError("rejected tree class: " + std::string(name));
        return pCls;
    }
    std::shared_ptr<CObject> readNode(std::istream& in, const CClassInfo& base,
                                       const CContext& child, bool root) {
        auto name = tree_header_read(in, m_format, root ? nullptr : &base, child);
        if (name.empty())
            return {};
        auto pKnown = resolve(name, child);
        if (!pKnown) {
            if (child.m_unknownClasses != UnknownClassPolicy::PRESERVE ||
                !recoverable_tree_class(m_format))
                throw CError("unknown tree class: " + name);
            auto prior = m_unknownBases.find(name);
            auto pNative = m_discovered && prior != m_unknownBases.end() ? prior->second : nullptr;
            if (!pNative && child.m_unknownBaseFor)
                pNative = child.m_unknownBaseFor(name);
            if (!pNative && root)
                pNative = child.m_pUnknownRootBase;
            if (!pNative)
                pNative = prior == m_unknownBases.end() ? &base : prior->second;
            if (!pNative->isA(base) || !allow_unknown_class(name, *pNative, child))
                throw CError("incompatible or rejected unknown tree class: " + name);
            remember_tree_unknown_base(m_unknownBases, name, *pNative);
            auto pObject = construct_unknown_object(name, *pNative, m_format);
            read_tree_body(in, *pObject, m_format, child);
            m_nodes.push_back(pObject);
            return pObject;
        }
        const auto& cls = *pKnown;
        if (!cls.isA(base) || !cls.constructible())
            throw CError("incompatible or nonconstructible tree class: " + name);
        auto pObject =
            memory::share(construct_document_object(in, cls, m_format.m_pTreeConstructRead, child));
        read_tree_body(in, *pObject, m_format, child);
        if (m_recover)
            m_nodes.push_back(pObject);
        return pObject;
    }
    std::shared_ptr<CObject> readEdge(std::istream& in, CObjectReadEdge edge,
                                       const CContext& child) {
        if (edge.m_kind == ObjectEdgeKind::SHARED)
            return readNode(in, edge.m_pDeclaredClass(), child.nested(), false);
        // The existing root-owned tree API cannot retain a separately
        // allocated target reached exclusively through a non-owning edge.
        // Keep that representation/ownership restriction in the reader,
        // rather than in each pointer codec.
        const auto& codec = edge.m_pCodecFormat();
        if (!tree_headers(codec) ||
            !tree_header_read(in, codec, &edge.m_pDeclaredClass(), child).empty())
            throw CError("tree cannot represent a non-owning object reference");
        return {};
    }
    void readValue(std::istream& in, CObject& object, const CContext& child) {
        auto name = tree_header_read(in, m_format, &object.classInfo(), child);
        if (name.empty() || resolve(name, child) != &object.classInfo())
            throw CError("incompatible embedded tree class");
        if (m_format.m_pTreeEmbeddedParametersRead) {
            m_format.m_pTreeEmbeddedParametersRead(in, object, child);
            if (!in)
                throw CError("invalid embedded tree construction parameters");
        }
        read_tree_body(in, object, m_format, child);
    }

public:
    explicit CTreeReadSession(const CFormat& f) : m_format(f) {}
    CTreeReadSession(const CTreeReadSession&) = delete;
    CTreeReadSession& operator=(const CTreeReadSession&) = delete;

    TreeUnknownBases& unknownBases() noexcept {
        return m_unknownBases;
    }
    void install(CContext& c, bool discovered = false) {
        m_discovered = discovered;
        m_recover = c.requestsUnknownRecovery();
        c.m_readObjectEdge = [this](std::istream& in, CObjectReadEdge edge, const CContext& child) {
            return readEdge(in, edge, child);
        };
        c.m_readObjectValue = [this](std::istream& in, CObject& object, const CContext& child) {
            readValue(in, object, child);
        };
    }
    std::shared_ptr<CObject> readRoot(std::istream& in, const CClassInfo& expected,
                                       const CContext& c) {
        auto pRoot = readNode(in, expected, c, true);
        if (!pRoot || in.bad() || in.fail())
            throw CError("invalid tree root or input");
        return pRoot;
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
