/** @file
 * @brief Section dependency planning and borrowed per-document services.
 */
#pragma once
#include <lo6rs/formats/context.hpp>
#include <lo6rs/stream/boundaries.hpp>
#include <lo6rs/stream/knowledge.hpp>
#include <lo6rs/stream/string_pool.hpp>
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

    struct CUnchecked {};
    explicit CStreamSectionPlan(CUnchecked, memory::Vector<CStreamSectionSpec> sections)
        : m_sections(std::move(sections)) {}

public:
    static CResult<CStreamSectionPlan> createImpl(memory::Vector<CStreamSectionSpec> sections,
                                                  CCallStackDebugContext& ctx) {
        CStreamSectionPlan plan(CUnchecked{}, std::move(sections));
        memory::UnorderedMap<std::string, std::size_t> names;
        for (std::size_t i = 0; i < plan.m_sections.size(); ++i)
            if (plan.m_sections[i].m_name.empty() ||
                !names.emplace(plan.m_sections[i].m_name, i).second)
                LO6RS_FAIL(ctx, CError("empty or duplicate stream section name"));
        memory::Vector<memory::Vector<std::size_t>> dependencies(plan.m_sections.size());
        for (std::size_t i = 0; i < plan.m_sections.size(); ++i) {
            memory::UnorderedSet<std::size_t> seen;
            for (const auto& name : plan.m_sections[i].m_readDependencies) {
                auto found = names.find(name);
                if (found == names.end() || !seen.insert(found->second).second)
                    LO6RS_FAIL(ctx, CError("missing or duplicate stream section dependency"));
                dependencies[i].push_back(found->second);
            }
        }
        // Stable topological ordering, without recursive stack growth.
        memory::Vector<bool> complete(plan.m_sections.size());
        while (plan.m_read.size() < plan.m_sections.size()) {
            bool progress_bool = false;
            for (std::size_t i = 0; i < plan.m_sections.size(); ++i) {
                if (complete[i] || !std::all_of(dependencies[i].begin(), dependencies[i].end(),
                                                [&](std::size_t d) { return complete[d]; }))
                    continue;
                complete[i] = true;
                plan.m_read.push_back(i);
                progress_bool = true;
            }
            if (!progress_bool)
                LO6RS_FAIL(ctx, CError("cyclic stream section dependencies"));
        }
        plan.m_finalize.assign(plan.m_read.rbegin(), plan.m_read.rend());
        return plan;
    }
    static CResult<CStreamSectionPlan> tryCreate(memory::Vector<CStreamSectionSpec> sections) {
        CCallStackDebugContext ctx;
        return createImpl(std::move(sections), ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    explicit CStreamSectionPlan(memory::Vector<CStreamSectionSpec> sections)
        : CStreamSectionPlan(detail::legacy_result_value(tryCreate(std::move(sections)))) {}
#endif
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
enum class StreamDirection { READ, WRITE };
struct CStreamStringServices;
/// Mutable state owned by one document session, never shared across documents.
class CStreamSectionState {
public:
    virtual ~CStreamSectionState() = default;
    virtual void write(std::ostream&, const CContext&, const CStreamStringServices&) = 0;
    virtual void read(std::istream&, const CContext&, const CStreamStringServices&) = 0;
    /// Optional indexed resource service, enabled by the section's catalog declaration.
    virtual CResult<std::size_t> resourceCodeImpl(std::string_view name,
                                                  CCallStackDebugContext& ctx) const {
#if LO6RS_HAS_EXCEPTIONS
        try {
            return resourceCode(name);
        } catch (const CLegacyException& error) {
            LO6RS_FAIL(ctx, error.diagnostic());
        }
#else
        (void)name;
        LO6RS_FAIL(ctx, CError("section does not provide indexed resource codes"));
#endif
    }
    virtual CResult<std::string> resourceNameImpl(std::size_t index,
                                                  CCallStackDebugContext& ctx) const {
#if LO6RS_HAS_EXCEPTIONS
        try {
            return resourceName(index);
        } catch (const CLegacyException& error) {
            LO6RS_FAIL(ctx, error.diagnostic());
        }
#else
        (void)index;
        LO6RS_FAIL(ctx, CError("section does not provide indexed resource names"));
#endif
    }
#if LO6RS_HAS_EXCEPTIONS
    // Legacy resource services may still override these during migration.
    /// @exceptionsonly
    virtual std::size_t resourceCode(std::string_view) const {
        throw CLegacyException("section does not provide indexed resource codes");
    }
    /// @exceptionsonly
    virtual std::string resourceName(std::size_t) const {
        throw CLegacyException("section does not provide indexed resource names");
    }
#endif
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
    CResult<std::monostate> addImpl(std::string name,
                                    std::unique_ptr<CStreamSectionState> state_ptr,
                                    CCallStackDebugContext& ctx) {
        if (!state_ptr || !m_states.emplace(std::move(name), std::move(state_ptr)).second)
            LO6RS_FAIL(ctx, CError("invalid stream section state"));
        return std::monostate{};
    }
    CResult<CStreamSectionState*> atImpl(std::string_view name, CCallStackDebugContext& ctx) const {
        auto i = m_states.find(name);
        if (i == m_states.end())
            LO6RS_FAIL(ctx, CError("missing stream section state"));
        return i->second.get();
    }
    CResult<std::monostate> tryAdd(std::string name,
                                   std::unique_ptr<CStreamSectionState> state_ptr) {
        CCallStackDebugContext ctx;
        return addImpl(std::move(name), std::move(state_ptr), ctx);
    }
    CResult<CStreamSectionState*> tryAt(std::string_view name) const {
        CCallStackDebugContext ctx;
        return atImpl(name, ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void add(std::string name, std::unique_ptr<CStreamSectionState> state_ptr) {
        (void)detail::legacy_result_value(tryAdd(std::move(name), std::move(state_ptr)));
    }
    /// @exceptionsonly
    CStreamSectionState& at(std::string_view name) const {
        return *detail::legacy_result_value(tryAt(name));
    }
#endif
};
/// Borrowed services; their owners must outlive the string operations using them.
struct CStreamStringServices {
    CStreamStringPool* m_pPool = nullptr;
    const CStreamIndexCodec* m_pIndices = nullptr;
    const CStreamSectionStates* m_pSections = nullptr;
    CResult<CStreamSectionState*> sectionImpl(std::string_view name,
                                              CCallStackDebugContext& ctx) const {
        if (!m_pSections)
            LO6RS_FAIL(ctx, CError("missing stream section services"));
        return m_pSections->atImpl(name, ctx);
    }
    CResult<CStreamSectionState*> trySection(std::string_view name) const {
        CCallStackDebugContext ctx;
        return sectionImpl(name, ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CStreamSectionState& section(std::string_view name) const {
        return *detail::legacy_result_value(trySection(name));
    }
#endif
};
} // namespace lo6rs::serialization
