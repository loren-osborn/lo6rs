/** @file
 * @brief Scoped tree construction, embedded values and final population ownership.
 */
#pragma once
#include <lo6rs/tree/framing.hpp>
#include <lo6rs/formats/text_names.hpp>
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
    bool m_bRecover = false;
    bool m_bDiscovered = false;

    void countDefinition(const CContext& child) {
        if (!child.limits().m_maxDepth || m_count >= child.limits().m_maxCollection)
            throw CLegacyException("tree object limit exceeded");
        ++m_count;
    }
    void authorizeEmbedded(const CObject& value, const CContext& child) {
        countDefinition(child);
        const auto& cls = value.GetClassInfo();
        if (!child.classVisible(cls) || cls.recoveryOnly() ||
            graph_class(m_format.m_bHumanReadable ? cls.name().m_human : cls.name().m_programmatic,
                        m_format, child) != &cls ||
            (child.policy().m_allowGraphClass && !child.policy().m_allowGraphClass(cls)))
            throw CLegacyException("unregistered or rejected embedded tree class");
    }
    const CClassInfo* resolve(std::string_view name, const CContext& child) {
        countDefinition(child);
        auto cls_ptr = detail::graph_class(name, m_format, child);
        if (!cls_ptr && child.policy().m_loadGraphClass &&
            !m_unknownBases.contains(std::string(name))) {
            child.policy().m_loadGraphClass(name, m_format);
            cls_ptr = detail::graph_class(name, m_format, child);
        }
        if (cls_ptr &&
            (m_unknownBases.contains(std::string(name)) ||
             (child.policy().m_allowGraphClass && !child.policy().m_allowGraphClass(*cls_ptr))))
            throw CLegacyException("rejected tree class: " + std::string(name));
        return cls_ptr;
    }
    std::shared_ptr<CObject> readNode(std::istream& in, const CClassInfo& base,
                                      const CContext& child, bool root_bool) {
        auto name = tree_header_read(in, m_format, root_bool ? nullptr : &base, child);
        if (name.empty())
            return {};
        auto known_ptr = resolve(name, child);
        if (!known_ptr) {
            if (child.unknownClasses() != UnknownClassPolicy::PRESERVE ||
                !recoverable_tree_class(m_format))
                throw CLegacyException("unknown tree class: " + name);
            auto prior = m_unknownBases.find(name);
            auto native_ptr =
                m_bDiscovered && prior != m_unknownBases.end() ? prior->second : nullptr;
            if (!native_ptr && child.policy().m_unknownBaseFor)
                native_ptr = child.policy().m_unknownBaseFor(name);
            if (!native_ptr && root_bool)
                native_ptr = child.policy().m_unknownRootBase.get();
            if (!native_ptr)
                native_ptr = prior == m_unknownBases.end() ? &base : prior->second;
            if (!native_ptr->isA(base) || !allow_unknown_class(name, *native_ptr, child))
                throw CLegacyException("incompatible or rejected unknown tree class: " + name);
            remember_tree_unknown_base(m_unknownBases, name, *native_ptr);
            auto object_ptr = construct_unknown_object(name, *native_ptr, m_format, child);
            read_tree_body(in, *object_ptr, m_format, child);
            m_nodes.push_back(object_ptr);
            return object_ptr;
        }
        const auto& cls = *known_ptr;
        if (!cls.isA(base) || !cls.constructible())
            throw CLegacyException("incompatible or nonconstructible tree class: " + name);
        auto object_ptr =
            memory::share(construct_document_object(in, cls, m_format.m_pTreeConstructRead, child));
        read_tree_body(in, *object_ptr, m_format, child);
        if (m_bRecover)
            m_nodes.push_back(object_ptr);
        return object_ptr;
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
            throw CLegacyException("tree cannot represent a non-owning object reference");
        return {};
    }
    void readValue(std::istream& in, CObject& object, const CContext& child) {
        if (detail::context_execution(child).m_pTextClassBodies) {
            read_known_text_class_name(in, object.GetClassInfo().name().m_programmatic,
                                       object.GetClassInfo().name().m_human, child);
            authorizeEmbedded(object, child);
        } else {
            auto name = tree_header_read(in, m_format, &object.GetClassInfo(), child);
            if (name.empty() || resolve(name, child) != &object.GetClassInfo())
                throw CLegacyException("incompatible embedded tree class");
        }
        if (m_format.m_pTreeEmbeddedParametersRead) {
            m_format.m_pTreeEmbeddedParametersRead(in, object, child);
            if (!in)
                throw CLegacyException("invalid embedded tree construction parameters");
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
    void install(CContext& c, bool discovered_bool = false) {
        m_bDiscovered = discovered_bool;
        m_bRecover = c.knowledge().m_pAssetContext || c.requestsUnknownRecovery();
        if (detail::context_execution(c).m_pTextClassBodies ||
            detail::context_execution(c).m_pBinaryInlineBodies)
            detail::context_execution(c).m_observeStructuralEmbedded =
                [this](const CObject& value, const CContext& child) {
                    authorizeEmbedded(value, child);
                };
        detail::context_execution(c).m_readObjectEdge =
            [this](std::istream& in, CObjectReadEdge edge, const CContext& child) {
                return readEdge(in, edge, child);
            };
        detail::context_execution(c).m_readObjectValue = [this](std::istream& in, CObject& object,
                                                                const CContext& child) {
            readValue(in, object, child);
        };
    }
    std::shared_ptr<CObject> readRoot(std::istream& in, const CClassInfo& expected,
                                      const CContext& c) {
        auto root_ptr = readNode(in, expected, c, true);
        if (!root_ptr || in.bad() || in.fail())
            throw CLegacyException("invalid tree root or input");
        return root_ptr;
    }
    void finalize(const CContext& c) {
        finalize_tree_population(m_nodes, m_format, c);
    }
};
inline void check_tree_read(const std::istream& s, const CFormat& f, const CContext& options) {
    check_format(f);
    graph_context(options);
    require_text_body_format(f, options);
    require_binary_inline_format(f, options);
    if (!tree_headers(f))
        throw CLegacyException("format does not support self-describing trees");
    if (!s)
        throw CLegacyException("tree input stream is invalid");
}
} // namespace lo6rs::serialization::detail
