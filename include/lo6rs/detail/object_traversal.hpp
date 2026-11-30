/** @file
 * @brief Document-local encounter state shared by graph and tree writers.
 */
#pragma once
#include <lo6rs/formats/contracts.hpp>
#include <lo6rs/memory.hpp>
#include <string>
#include <utility>

namespace lo6rs::serialization::detail {
enum class TraversalTopology { tree, graph };
// Embedded values have no separately reconstructible identity. Table formats
// historically allow multiple value bodies; inline graphs reject repeated values.
enum class EmbeddedEncounter { reject_repeat, allow_repeat };

/** Tracks native addresses independently of their physical representation.
 * Graph identities may be assigned before a definition is written (including
 * retained identities in an original document). Trees need no wire identity.
 * A definition is claimed before traversing its fields, so recursive encounters
 * are treated in exactly the same way as later aliases.
 */
class ObjectWriteTraversal {
    enum class State { discovered, defined, embedded };
    struct Entry {
        State state = State::discovered;
        std::size_t graph_index = 0;
    };
    struct GraphNode {
        const CObject* object;
        std::string identity;
    };
    const TraversalTopology topology_;
    memory::UnorderedMap<const CObject*, Entry> entries_;
    // Only independently addressable graph nodes occupy this ordered vector.
    // Tree and embedded encounters need no serialized identity storage.
    memory::Vector<GraphNode> nodes_;
    std::size_t definitions_ = 0;

public:
    explicit ObjectWriteTraversal(TraversalTopology topology) : topology_(topology) {}

    /// Install an independently addressable node, without yet emitting its body.
    /// This also establishes the discovery order for a staged graph envelope.
    void retain_identity(const CObject& object, std::string identity) {
        if (topology_ != TraversalTopology::graph)
            throw Error("tree does not allocate graph identities");
        auto [it, fresh] = entries_.emplace(&object, Entry{State::discovered, nodes_.size()});
        if (!fresh)
            throw Error("duplicate retained graph identity");
        try {
            nodes_.push_back({&object, std::move(identity)});
        } catch (...) {
            entries_.erase(it);
            throw;
        }
    }
    void require_addressable(const CObject& object) const {
        if (auto it = entries_.find(&object);
            it != entries_.end() && it->second.state == State::embedded)
            throw Error("graph cannot reference an embedded value object");
    }
    /// Allocate the physical identity on the first encounter only.
    template <class Allocate>
    std::string discover(const CObject& object, Allocate&& allocate) {
        if (topology_ != TraversalTopology::graph)
            throw Error("tree does not allocate graph identities");
        if (auto it = entries_.find(&object); it != entries_.end()) {
            if (it->second.state == State::embedded)
                throw Error("graph cannot reference an embedded value object");
            return nodes_[it->second.graph_index].identity;
        }
        auto identity = allocate();
        retain_identity(object, identity);
        return identity;
    }
    std::size_t node_count() const noexcept {
        return nodes_.size();
    }
    const CObject& node(std::size_t index) const {
        return *nodes_.at(index).object;
    }
    // Return a copy: discovering another node during a body write can grow
    // the graph vector and invalidate references to its strings.
    std::string identity(std::size_t index) const {
        return nodes_.at(index).identity;
    }
    /// True for the first definition. Repeated graph nodes are references;
    /// repeated tree nodes are errors. The limit counts actual definitions.
    bool begin_definition(const CObject& object, std::size_t limit) {
        auto it = entries_.find(&object);
        if (it != entries_.end()) {
            if (it->second.state == State::embedded)
                throw Error("graph cannot reference an embedded value object");
            if (it->second.state == State::defined) {
                if (topology_ == TraversalTopology::tree)
                    throw Error("tree cannot represent repeated object identity");
                return false;
            }
        } else if (topology_ == TraversalTopology::graph)
            throw Error("graph definition requires a discovered identity");
        if (definitions_ >= limit)
            throw Error(topology_ == TraversalTopology::tree ? "tree object limit exceeded"
                                                            : "graph node limit exceeded");
        if (it == entries_.end())
            it = entries_.try_emplace(&object).first;
        it->second.state = State::defined;
        ++definitions_;
        return true;
    }
    /// Embedded graph values and independently addressable nodes must never alias.
    void remember_embedded(const CObject& object, EmbeddedEncounter repeated) {
        if (topology_ != TraversalTopology::graph)
            throw Error("tree embedded values must claim ordinary definitions");
        auto [it, fresh] = entries_.try_emplace(&object, Entry{State::embedded});
        if (!fresh && (it->second.state != State::embedded ||
                       repeated == EmbeddedEncounter::reject_repeat))
            throw Error("graph cannot alias an embedded value object");
    }
};
} // namespace lo6rs::serialization::detail
