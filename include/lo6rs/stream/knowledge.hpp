/** @file
 * @brief Declarative reader knowledge and dependency analysis, independent of transport.
 */
#pragma once
#include <lo6rs/formats/contracts.hpp>
#include <lo6rs/failure_reporting.hpp>
#include <algorithm>
#include <compare>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace lo6rs::serialization {
/// Distinguish knowledge subjects even when they share a name.
enum class KnowledgeKind {
    CLASS_SCHEMA,
    ORDERED_KEYS,
    RESOURCE_MAPPING,
    STRING_DICTIONARY,
    SEMANTIC_VALUE,
    SECTION_STATE,
    FORMAT_RULES,
    CLASS_VERSION,
    DYNAMIC_VOCABULARY
};
/// Approximation is sufficient only for requirements explicitly permitting it.
enum class KnowledgeFidelity { APPROXIMATE, EXACT };
/// Scope identifies the particular schema, catalog, value or service in an agreed format.
struct CKnowledgeKey {
    KnowledgeKind m_kind;
    std::string m_scope;
    auto operator<=>(const CKnowledgeKey&) const = default;
};
/// An available (or required) fact with a minimum fidelity.
struct CKnowledgeFact {
    CKnowledgeKey m_key;
    KnowledgeFidelity m_fidelity;
    bool operator==(const CKnowledgeFact&) const = default;
};
/** One declarative action. Its outputs may be read directly or derived by a
 * decoder from all its inputs. Identification and verification evidence is
 * reported separately; neither makes its subject available. Optional actions
 * may be blocked without preventing completion of mandatory actions.
 */
struct CKnowledgeStep {
    std::string m_id;
    std::vector<CKnowledgeFact> m_requires, m_provides;
    std::vector<CKnowledgeKey> m_identifies, m_verifies;
    bool m_optional = false;
};
/// Static possibility report, not a claim that any data was actually read or verified.
struct CKnowledgeReport {
    std::map<CKnowledgeKey, KnowledgeFidelity> m_available;
    std::vector<std::string> m_executable, m_blocked, m_blockedOptional;
    std::vector<CKnowledgeFact> m_unresolved;
    std::vector<CKnowledgeKey> m_identifiable, m_verifiable;
    bool complete() const noexcept {
        return m_blocked.empty();
    }
    bool has(const CKnowledgeFact& fact) const {
        const auto found = m_available.find(fact.m_key);
        return found != m_available.end() && found->second >= fact.m_fidelity;
    }
};
/** Immutable ordered set of knowledge actions. Analysis computes a monotonic
 * closure from caller-supplied facts; cycles without initial knowledge remain
 * blocked. It does not execute callbacks, fetch resources or authenticate data.
 */
class CKnowledgePlan {
    std::vector<CKnowledgeStep> m_steps;
    using Status = CResult<std::monostate>;
    static Status validate(const CKnowledgeKey& key, CCallStackDebugContext& ctx) {
        if (key.m_scope.empty() || key.m_kind < KnowledgeKind::CLASS_SCHEMA ||
            key.m_kind > KnowledgeKind::DYNAMIC_VOCABULARY)
            LO6RS_FAIL(ctx, CError("invalid knowledge subject"));
        return std::monostate{};
    }
    static Status validate(const CKnowledgeFact& fact, CCallStackDebugContext& ctx) {
        const auto status = validate(fact.m_key, ctx);
        if (status.encounteredError())
            return status;
        if (fact.m_fidelity != KnowledgeFidelity::APPROXIMATE &&
            fact.m_fidelity != KnowledgeFidelity::EXACT)
            LO6RS_FAIL(ctx, CError("invalid knowledge fidelity"));
        return std::monostate{};
    }
    static void supply(CKnowledgeReport& result, const CKnowledgeFact& fact) {
        auto [entry, inserted] = result.m_available.emplace(fact.m_key, fact.m_fidelity);
        if (!inserted && entry->second < fact.m_fidelity)
            entry->second = fact.m_fidelity;
    }
    template <class T> static void appendUnique(std::vector<T>& values, const T& value) {
        if (std::find(values.begin(), values.end(), value) == values.end())
            values.push_back(value);
    }

    struct CValidated {};
    CKnowledgePlan(CValidated, std::vector<CKnowledgeStep> steps) : m_steps(std::move(steps)) {}

public:
    static CResult<CKnowledgePlan> createImpl(std::vector<CKnowledgeStep> steps,
                                              CCallStackDebugContext& ctx) {
        using Result = CResult<CKnowledgePlan>;
        std::set<std::string> ids;
        for (const auto& step : steps) {
            CCallStackDebugContext::CFrame frame(ctx, {"knowledge step " + step.m_id});
            if (step.m_id.empty() || !ids.insert(step.m_id).second)
                LO6RS_FAIL(ctx, CError("empty or duplicate knowledge step identity"));
            for (const auto& facts : {&step.m_requires, &step.m_provides})
                for (const auto& fact : *facts) {
                    const auto status = validate(fact, ctx);
                    if (status.encounteredError())
                        return Result::propagateFailure(status);
                }
            for (const auto& keys : {&step.m_identifies, &step.m_verifies})
                for (const auto& key : *keys) {
                    const auto status = validate(key, ctx);
                    if (status.encounteredError())
                        return Result::propagateFailure(status);
                }
        }
        return CKnowledgePlan(CValidated{}, std::move(steps));
    }
    static CResult<CKnowledgePlan> tryCreate(std::vector<CKnowledgeStep> steps) {
        CCallStackDebugContext ctx;
        return createImpl(std::move(steps), ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    explicit CKnowledgePlan(std::vector<CKnowledgeStep> steps)
        : CKnowledgePlan(detail::legacy_result_value(tryCreate(std::move(steps)))) {}
#endif
    const auto& steps() const noexcept {
        return m_steps;
    }
    CResult<CKnowledgeReport> analyzeImpl(const std::vector<CKnowledgeFact>& initial,
                                          CCallStackDebugContext& ctx) const {
        CKnowledgeReport result;
        for (const auto& fact : initial) {
            const auto status = validate(fact, ctx);
            if (status.encounteredError())
                return CResult<CKnowledgeReport>::propagateFailure(status);
            supply(result, fact);
        }
        std::vector<bool> done(m_steps.size());
        bool progress;
        do {
            progress = false;
            for (std::size_t i = 0; i < m_steps.size(); ++i) {
                const auto& step = m_steps[i];
                if (done[i] || !std::all_of(step.m_requires.begin(), step.m_requires.end(),
                                            [&](const auto& fact) { return result.has(fact); }))
                    continue;
                done[i] = true;
                progress = true;
                result.m_executable.push_back(step.m_id);
                for (const auto& fact : step.m_provides)
                    supply(result, fact);
                for (const auto& key : step.m_identifies)
                    appendUnique(result.m_identifiable, key);
                for (const auto& key : step.m_verifies)
                    appendUnique(result.m_verifiable, key);
            }
        } while (progress);
        for (std::size_t i = 0; i < m_steps.size(); ++i) {
            if (done[i])
                continue;
            const auto& step = m_steps[i];
            if (step.m_optional) {
                result.m_blockedOptional.push_back(step.m_id);
                continue;
            }
            result.m_blocked.push_back(step.m_id);
            for (const auto& fact : step.m_requires)
                if (!result.has(fact))
                    appendUnique(result.m_unresolved, fact);
        }
        return result;
    }
    CResult<CKnowledgeReport> tryAnalyze(const std::vector<CKnowledgeFact>& initial) const {
        CCallStackDebugContext ctx;
        return analyzeImpl(initial, ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CKnowledgeReport analyze(const std::vector<CKnowledgeFact>& initial) const {
        return detail::legacy_result_value(tryAnalyze(initial));
    }
#endif
};
} // namespace lo6rs::serialization
