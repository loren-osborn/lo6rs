/** @file
 * @brief Document-local encounter state shared by graph and tree writers.
 */
#pragma once
#include <lo6rs/formats/contracts.hpp>
#include <lo6rs/memory.hpp>
#include <string>
#include <utility>

namespace lo6rs::serialization::detail {
enum class TraversalTopology { TREE, GRAPH };
// Embedded values have no separately reconstructible identity. Table formats
// historically allow multiple value bodies; inline graphs reject repeated values.
enum class EmbeddedEncounter { REJECT_REPEAT, ALLOW_REPEAT };

/** Tracks native addresses independently of their physical representation.
 * Graph identities may be assigned before a definition is written (including
 * retained identities in an original document). Trees need no wire identity.
 * A definition is claimed before traversing its fields, so recursive encounters
 * are treated in exactly the same way as later aliases.
 */
class CObjectWriteTraversal {
    enum class State { DISCOVERED, DEFINED, EMBEDDED };
    struct CEntry {
        State m_state = State::DISCOVERED;
        std::size_t m_graphIndex = 0;
    };
    struct CGraphNode {
        const CObject* m_pObject;
        std::string m_identity;
    };
    const TraversalTopology m_topology;
    memory::UnorderedMap<const CObject*, CEntry> m_entries;
    // Only independently addressable graph nodes occupy this ordered vector.
    // Tree and embedded encounters need no serialized identity storage.
    memory::Vector<CGraphNode> m_nodes;
    std::size_t m_definitions = 0;

public:
    explicit CObjectWriteTraversal(TraversalTopology topology) : m_topology(topology) {}

    /// Install an independently addressable node, without yet emitting its body.
    /// This also establishes the discovery order for a staged graph envelope.
    void retainIdentity(const CObject& object, std::string identity) {
        if (m_topology != TraversalTopology::GRAPH)
            throw CLegacyException("tree does not allocate graph identities");
        auto [it, fresh] = m_entries.emplace(&object, CEntry{State::DISCOVERED, m_nodes.size()});
        if (!fresh)
            throw CLegacyException("duplicate retained graph identity");
        try {
            m_nodes.push_back({&object, std::move(identity)});
        } catch (...) {
            m_entries.erase(it);
            throw;
        }
    }
    void requireAddressable(const CObject& object) const {
        if (auto it = m_entries.find(&object);
            it != m_entries.end() && it->second.m_state == State::EMBEDDED)
            throw CLegacyException("graph cannot reference an embedded value object");
    }
    /// Allocate the physical identity on the first encounter only.
    template <class Allocate> std::string discover(const CObject& object, Allocate&& allocate) {
        if (m_topology != TraversalTopology::GRAPH)
            throw CLegacyException("tree does not allocate graph identities");
        if (auto it = m_entries.find(&object); it != m_entries.end()) {
            if (it->second.m_state == State::EMBEDDED)
                throw CLegacyException("graph cannot reference an embedded value object");
            return m_nodes[it->second.m_graphIndex].m_identity;
        }
        auto identity = allocate();
        retainIdentity(object, identity);
        return identity;
    }
    std::size_t nodeCount() const noexcept {
        return m_nodes.size();
    }
    const CObject& node(std::size_t index) const {
        return *m_nodes.at(index).m_pObject;
    }
    // Return a copy: discovering another node during a body write can grow
    // the graph vector and invalidate references to its strings.
    std::string identity(std::size_t index) const {
        return m_nodes.at(index).m_identity;
    }
    /// True for the first definition. Repeated graph nodes are references;
    /// repeated tree nodes are errors. The limit counts actual definitions.
    bool beginDefinition(const CObject& object, std::size_t limit) {
        auto it = m_entries.find(&object);
        if (it != m_entries.end()) {
            if (it->second.m_state == State::EMBEDDED)
                throw CLegacyException("graph cannot reference an embedded value object");
            if (it->second.m_state == State::DEFINED) {
                if (m_topology == TraversalTopology::TREE)
                    throw CLegacyException("tree cannot represent repeated object identity");
                return false;
            }
        } else if (m_topology == TraversalTopology::GRAPH)
            throw CLegacyException("graph definition requires a discovered identity");
        if (m_definitions >= limit)
            throw CLegacyException(m_topology == TraversalTopology::TREE
                                       ? "tree object limit exceeded"
                                       : "graph node limit exceeded");
        if (it == m_entries.end())
            it = m_entries.try_emplace(&object).first;
        it->second.m_state = State::DEFINED;
        ++m_definitions;
        return true;
    }
    /// Embedded graph values and independently addressable nodes must never alias.
    void rememberEmbedded(const CObject& object, EmbeddedEncounter repeated) {
        if (m_topology != TraversalTopology::GRAPH)
            throw CLegacyException("tree embedded values must claim ordinary definitions");
        auto [it, fresh] = m_entries.try_emplace(&object, CEntry{State::EMBEDDED});
        if (!fresh &&
            (it->second.m_state != State::EMBEDDED || repeated == EmbeddedEncounter::REJECT_REPEAT))
            throw CLegacyException("graph cannot alias an embedded value object");
    }
};
} // namespace lo6rs::serialization::detail
