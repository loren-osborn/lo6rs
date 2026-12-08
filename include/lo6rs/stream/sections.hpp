/** @file
 * @brief Section dependency planning and borrowed per-document services.
 */
#pragma once
#include <lo6rs/formats/context.hpp>
#include <lo6rs/stream/boundaries.hpp>
#include <lo6rs/stream/knowledge.hpp>
#include <algorithm>

namespace lo6rs::serialization {
class CStreamIndexCodec;
/// Section identity and dependencies required before reading or finalization.
struct CStreamSectionSpec {
    std::string m_name;
    memory::Vector<std::string> m_readDependencies;
};
// Physical order is the declaration order. Read dependencies are a DAG;
// reverse order finalizes discovery producers before their dependencies.
/// Validated section order. Declaration order determines physical placement;
/// dependency order determines reading, and reverse order determines finalization.
class CStreamSectionPlan {
    memory::Vector<CStreamSectionSpec> m_sections;
    memory::Vector<std::size_t> m_read, m_finalize;

public:
    explicit CStreamSectionPlan(memory::Vector<CStreamSectionSpec> sections)
        : m_sections(std::move(sections)) {
        memory::UnorderedMap<std::string, std::size_t> names;
        for (std::size_t i = 0; i < m_sections.size(); ++i)
            if (m_sections[i].m_name.empty() || !names.emplace(m_sections[i].m_name, i).second)
                throw CError("empty or duplicate stream section name");
        memory::Vector<memory::Vector<std::size_t>> dependencies(m_sections.size());
        for (std::size_t i = 0; i < m_sections.size(); ++i) {
            memory::UnorderedSet<std::size_t> seen;
            for (const auto& name : m_sections[i].m_readDependencies) {
                auto found = names.find(name);
                if (found == names.end() || !seen.insert(found->second).second)
                    throw CError("missing or duplicate stream section dependency");
                dependencies[i].push_back(found->second);
            }
        }
        // Stable topological ordering, without recursive stack growth.
        memory::Vector<bool> complete(m_sections.size());
        while (m_read.size() < m_sections.size()) {
            bool progress_bool = false;
            for (std::size_t i = 0; i < m_sections.size(); ++i) {
                if (complete[i] || !std::all_of(dependencies[i].begin(), dependencies[i].end(),
                                                [&](std::size_t d) { return complete[d]; }))
                    continue;
                complete[i] = true;
                m_read.push_back(i);
                progress_bool = true;
            }
            if (!progress_bool)
                throw CError("cyclic stream section dependencies");
        }
        m_finalize.assign(m_read.rbegin(), m_read.rend());
    }
    const auto& sections() const noexcept {
        return m_sections;
    }
    const auto& readOrder() const noexcept {
        return m_read;
    }
    const auto& finalizationOrder() const noexcept {
        return m_finalize;
    }
};
class CStreamStringPool {
public:
    virtual ~CStreamStringPool() = default;
    virtual std::size_t internString(std::string_view, const CContext&) = 0;
    virtual std::string_view lookupString(std::size_t) const = 0;
};
enum class StreamDirection { READ, WRITE };
struct CStreamStringServices;
/// Mutable state owned by one document session, never shared across documents.
class CStreamSectionState {
public:
    virtual ~CStreamSectionState() = default;
    virtual void write(std::ostream&, const CContext&, const CStreamStringServices&) = 0;
    virtual void read(std::istream&, const CContext&, const CStreamStringServices&) = 0;
    /// Optional indexed resource service, enabled by the section's catalog declaration.
    virtual std::size_t resourceCode(std::string_view) const {
        throw CError("section does not provide indexed resource codes");
    }
    virtual std::string resourceName(std::size_t) const {
        throw CError("section does not provide indexed resource names");
    }
};
/// Information contract of a mandatory section operation. Requirements are
/// additional to section-order dependencies; evidence does not provide facts.
struct CStreamSectionKnowledge {
    std::vector<CKnowledgeFact> m_requires, m_provides;
    std::vector<CKnowledgeKey> m_identifies, m_verifies;
};
/// Immutable section configuration and factory for document-local state.
class CStreamSectionComponent {
public:
    virtual ~CStreamSectionComponent() = default;
    virtual CStreamSectionSpec specification() const = 0;
    /// Optional semantic contract; legacy sections remain opaque services.
    virtual CStreamSectionKnowledge readerKnowledge() const {
        return {};
    }
    /// Nonempty only when this section supplies physical resource index interpretation.
    /// The returned catalog identity must remain stable throughout preparation/use.
    virtual std::string_view indexedResourceCatalog() const noexcept {
        return {};
    }
    virtual StreamRepresentation representation() const noexcept = 0;
    virtual std::unique_ptr<CStreamSectionState> create(StreamDirection, const CContext&) const = 0;
};
class CStreamSectionStates {
    memory::Map<std::string, std::unique_ptr<CStreamSectionState>, std::less<>> m_states;

public:
    void add(std::string name, std::unique_ptr<CStreamSectionState> state_ptr) {
        if (!state_ptr || !m_states.emplace(std::move(name), std::move(state_ptr)).second)
            throw CError("invalid stream section state");
    }
    CStreamSectionState& at(std::string_view name) const {
        auto i = m_states.find(name);
        if (i == m_states.end())
            throw CError("missing stream section state");
        return *i->second;
    }
};
/// Borrowed services; their owners must outlive the string operations using them.
struct CStreamStringServices {
    CStreamStringPool* m_pPool = nullptr;
    const CStreamIndexCodec* m_pIndices = nullptr;
    const CStreamSectionStates* m_pSections = nullptr;
    CStreamSectionState& section(std::string_view name) const {
        if (!m_pSections)
            throw CError("missing stream section services");
        return m_pSections->at(name);
    }
};
} // namespace lo6rs::serialization
