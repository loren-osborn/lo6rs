#include <lo6rs/stream/sections.hpp>
#include <cstdio>
#include <cstdlib>
#include <source_location>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;

namespace {
void check(bool condition, std::source_location loc = std::source_location::current()) {
    if (!condition) {
        std::fprintf(stderr, "failed at %u\n", static_cast<unsigned>(loc.line()));
        std::abort();
    }
}
} // namespace

struct State final : CStreamSectionState {
    void write(std::ostream&, const CContext&, const CStreamStringServices&) override {}
    void read(std::istream&, const CContext&, const CStreamStringServices&) override {}
};
int main() {
    auto plan = CStreamSectionPlan::tryCreate({{"a", {"c"}}, {"b", {}}, {"c", {"b"}}});
    check(plan.hasValue());
    check((plan.value().readOrder() == memory::Vector<std::size_t>{1, 2, 0}));
    check((plan.value().finalizationOrder() == memory::Vector<std::size_t>{0, 2, 1}));
    check(plan.value().sections()[0].m_name == "a");
    check(CStreamSectionPlan::tryCreate({{"a", {"b"}}}).encounteredError());
    check(CStreamSectionPlan::tryCreate({{"a", {"a"}}}).encounteredError());
    check(CStreamSectionPlan::tryCreate({{"a", {}}, {"a", {}}}).encounteredError());
    check(CStreamSectionPlan::tryCreate({{"a", {"b", "b"}}, {"b", {}}}).encounteredError());
    const CKnowledgeFact schema{{KnowledgeKind::CLASS_SCHEMA, "schema"}, KnowledgeFidelity::EXACT};
    const CKnowledgeFact value{{KnowledgeKind::SEMANTIC_VALUE, "value"}, KnowledgeFidelity::EXACT};
    const auto knowledge =
        CKnowledgePlan::tryCreate({{"decode", {schema}, {value}, {}, {}, false}});
    check(knowledge.hasValue());
    const auto blocked = knowledge.value().tryAnalyze({});
    check(blocked.hasValue() && !blocked.value().complete());
    const auto complete = knowledge.value().tryAnalyze({schema});
    check(complete.hasValue() && complete.value().complete() && complete.value().has(value));
    check(CKnowledgePlan::tryCreate({{"", {}, {}, {}, {}, false}}).encounteredError());
    check(knowledge.value()
              .tryAnalyze({{{KnowledgeKind::CLASS_SCHEMA, ""}, KnowledgeFidelity::EXACT}})
              .encounteredError());
    CStreamSectionStates states;
    auto state = std::make_unique<State>();
    auto* original = state.get();
    check(states.tryAdd("state", std::move(state)).hasValue());
    check(states.tryAdd("state", std::make_unique<State>()).encounteredError());
    check(states.tryAdd("null", {}).encounteredError());
    const auto found = states.tryAt("state");
    check(found.hasValue() && found.value() == original);
    check(states.tryAt("missing").encounteredError());
    check(CStreamStringServices{}.trySection("state").encounteredError());
    const CStreamStringServices services{nullptr, nullptr, &states};
    const auto service = services.trySection("state");
    check(service.hasValue() && service.value() == original);
    CCallStackDebugContext ctx;
    check(original->resourceCodeImpl("unknown", ctx).encounteredError());
    check(original->resourceNameImpl(0, ctx).encounteredError());
}
