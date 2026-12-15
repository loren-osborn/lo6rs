/** @file
 * @brief Declarative reader knowledge and dependency analysis, independent of transport.
 */
#pragma once
#include <lo6rs/formats/contracts.hpp>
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
    static void validate(const CKnowledgeKey& key) {
        if (key.m_scope.empty() || key.m_kind < KnowledgeKind::CLASS_SCHEMA ||
            key.m_kind > KnowledgeKind::DYNAMIC_VOCABULARY)
            throw CLegacyException("invalid knowledge subject");
    }
    static void validate(const CKnowledgeFact& fact) {
        validate(fact.m_key);
        if (fact.m_fidelity != KnowledgeFidelity::APPROXIMATE &&
            fact.m_fidelity != KnowledgeFidelity::EXACT)
            throw CLegacyException("invalid knowledge fidelity");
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

public:
    explicit CKnowledgePlan(std::vector<CKnowledgeStep> steps) : m_steps(std::move(steps)) {
        std::set<std::string> ids;
        for (const auto& step : m_steps) {
            if (step.m_id.empty() || !ids.insert(step.m_id).second)
                throw CLegacyException("empty or duplicate knowledge step identity");
            for (const auto& fact : step.m_requires)
                validate(fact);
            for (const auto& fact : step.m_provides)
                validate(fact);
            for (const auto& key : step.m_identifies)
                validate(key);
            for (const auto& key : step.m_verifies)
                validate(key);
        }
    }
    const auto& steps() const noexcept {
        return m_steps;
    }
    CKnowledgeReport analyze(const std::vector<CKnowledgeFact>& initial) const {
        CKnowledgeReport result;
        for (const auto& fact : initial) {
            validate(fact);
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
};
} // namespace lo6rs::serialization
