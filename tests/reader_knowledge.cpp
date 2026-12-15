#include <lo6rs/stream/knowledge.hpp>
#include <iostream>

using namespace lo6rs::serialization;
namespace {
void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("expected invalid knowledge contract");
}
const CKnowledgeKey keys{KnowledgeKind::ORDERED_KEYS, "Player"};
const CKnowledgeKey catalog{KnowledgeKind::RESOURCE_MAPPING, "Textures"};
const CKnowledgeKey schema{KnowledgeKind::CLASS_SCHEMA, "Player"};
const CKnowledgeKey object{KnowledgeKind::SEMANTIC_VALUE, "Player"};
const CKnowledgeKey pixels{KnowledgeKind::SEMANTIC_VALUE, "Pixels"};
const CKnowledgeKey jpeg{KnowledgeKind::SEMANTIC_VALUE, "JPEG observation"};
const CKnowledgeKey dither{KnowledgeKind::SEMANTIC_VALUE, "Dither observation"};
CKnowledgeFact exact(CKnowledgeKey key) {
    return {std::move(key), KnowledgeFidelity::EXACT};
}
CKnowledgeFact approximate(CKnowledgeKey key) {
    return {std::move(key), KnowledgeFidelity::APPROXIMATE};
}
void dependency_analysis() {
    const CKnowledgePlan plan({
        {"objects", {exact(keys), exact(catalog)}, {exact(object)}, {}, {}, false},
        {"checksum", {}, {}, {schema}, {schema, catalog}, false},
        {"keys from schema", {exact(schema)}, {exact(keys)}, {}, {}, false},
        {"embedded schema", {}, {exact(schema)}, {}, {}, false},
    });
    const auto missing = plan.analyze({});
    check(!missing.complete() && missing.m_unresolved.size() == 1 &&
              missing.m_unresolved[0] == exact(catalog),
          "checksum supplied catalog or schema missing");
    check(missing.m_executable ==
              std::vector<std::string>{"checksum", "embedded schema", "keys from schema"},
          "dependency ordering");
    check(missing.m_identifiable == std::vector<CKnowledgeKey>{schema} &&
              missing.m_verifiable == std::vector<CKnowledgeKey>{schema, catalog},
          "evidence omitted");
    const auto ready = plan.analyze({exact(catalog)});
    check(ready.complete() && ready.m_executable.back() == "objects" && ready.has(exact(object)),
          "external mapping did not satisfy requirement");
    check(!plan.analyze({approximate(catalog)}).complete(), "approximate mapping accepted");
    check(!plan.analyze({exact({KnowledgeKind::ORDERED_KEYS, "Textures"})}).complete(),
          "wrong knowledge kind accepted");
}
void fidelity_and_cycles() {
    const CKnowledgePlan plan({
        {"decode JPEG", {}, {exact(jpeg), approximate(pixels)}, {}, {}, false},
        {"decode dither", {}, {exact(dither)}, {}, {}, true},
        {"combine", {exact(jpeg), exact(dither)}, {approximate(pixels)}, {}, {}, true},
        {"exact export", {exact(pixels)}, {}, {}, {}, true},
    });
    auto result = plan.analyze({});
    check(result.complete() && result.has(approximate(pixels)) && !result.has(exact(pixels)),
          "approximation upgraded to exact");
    check(result.m_blockedOptional == std::vector<std::string>{"exact export"}, "optional export");
    result = plan.analyze({exact(pixels)});
    check(result.has(exact(pixels)) && result.m_blockedOptional.empty(), "exact source lost");
    const CKnowledgePlan cycle({
        {"a", {exact(keys)}, {exact(schema)}, {}, {}, false},
        {"b", {exact(schema)}, {exact(keys)}, {}, {}, false},
    });
    check(!cycle.analyze({}).complete() && cycle.analyze({exact(keys)}).complete(),
          "bootstrap cycle");
}
// Repeated evidence is not additional knowledge, and an approximation must
// never overwrite a stronger fact. A later exact observation can upgrade it.
void repeated_evidence() {
    const CKnowledgePlan plan({
        {"consumer one", {exact(schema), exact(catalog)}, {exact(object)}, {}, {}, false},
        {"consumer two", {exact(catalog)}, {}, {}, {}, false},
        {"approximation", {}, {approximate(schema)}, {catalog, catalog}, {schema}, false},
        {"confirmation", {approximate(schema)}, {exact(schema)}, {catalog}, {schema}, false},
        {"later approximation", {}, {approximate(schema)}, {}, {}, false},
    });
    const auto missing = plan.analyze({approximate(schema), approximate(schema)});
    check(missing.has(exact(schema)) && !missing.has(exact(catalog)), "fidelity upgrade failed");
    check(!missing.complete() && missing.m_unresolved == std::vector{exact(catalog)},
          "duplicate missing requirement");
    check(missing.m_blocked == std::vector<std::string>{"consumer one", "consumer two"},
          "blocked mandatory actions lost");
    check(missing.m_identifiable == std::vector{catalog} &&
              missing.m_verifiable == std::vector{schema},
          "duplicate evidence or evidence treated as knowledge");
    const auto ready = plan.analyze({exact(catalog), exact(schema), approximate(schema)});
    check(ready.complete() && ready.has(exact(object)) && ready.has(exact(schema)),
          "weaker repeated knowledge replaced an exact fact");
    check(plan.steps().size() == 5, "analysis changed the plan");
    check(plan.analyze({}).m_unresolved == missing.m_unresolved,
          "knowledge leaked between analyses");
}
void invalid_contracts() {
    rejects([] { (void)CKnowledgePlan({{"", {}, {}, {}, {}, false}}); });
    rejects(
        [] { (void)CKnowledgePlan({{"x", {}, {}, {}, {}, false}, {"x", {}, {}, {}, {}, false}}); });
    rejects([] {
        (void)CKnowledgePlan(
            {{"x", {exact({KnowledgeKind::CLASS_SCHEMA, ""})}, {}, {}, {}, false}});
    });
    rejects([] {
        (void)CKnowledgePlan(
            {{"x", {}, {exact({static_cast<KnowledgeKind>(99), "x"})}, {}, {}, false}});
    });
    rejects(
        [] { (void)CKnowledgePlan({}).analyze({{schema, static_cast<KnowledgeFidelity>(99)}}); });
    rejects([] {
        (void)CKnowledgePlan({{"x", {}, {}, {{static_cast<KnowledgeKind>(-1), "x"}}, {}, false}});
    });
    rejects([] {
        (void)CKnowledgePlan({{"x", {}, {}, {}, {{KnowledgeKind::FORMAT_RULES, ""}}, false}});
    });
}
} // namespace
int main() {
    try {
        dependency_analysis();
        fidelity_and_cycles();
        repeated_evidence();
        invalid_contracts();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
