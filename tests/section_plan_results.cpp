#include <lo6rs/stream/sections.hpp>
#include <cassert>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
struct State final : CStreamSectionState {
    void write(std::ostream&, const CContext&, const CStreamStringServices&) override {}
    void read(std::istream&, const CContext&, const CStreamStringServices&) override {}
};
int main() {
    auto plan = CStreamSectionPlan::tryCreate({{"a", {"c"}}, {"b", {}}, {"c", {"b"}}});
    assert(plan.hasValue());
    assert((plan.value().readOrder() == memory::Vector<std::size_t>{1, 2, 0}));
    assert((plan.value().finalizationOrder() == memory::Vector<std::size_t>{0, 2, 1}));
    assert(plan.value().sections()[0].m_name == "a");
    assert(CStreamSectionPlan::tryCreate({{"a", {"b"}}}).encounteredError());
    assert(CStreamSectionPlan::tryCreate({{"a", {"a"}}}).encounteredError());
    assert(CStreamSectionPlan::tryCreate({{"a", {}}, {"a", {}}}).encounteredError());
    assert(CStreamSectionPlan::tryCreate({{"a", {"b", "b"}}, {"b", {}}}).encounteredError());
    const CKnowledgeFact schema{{KnowledgeKind::CLASS_SCHEMA, "schema"}, KnowledgeFidelity::EXACT};
    const CKnowledgeFact value{{KnowledgeKind::SEMANTIC_VALUE, "value"}, KnowledgeFidelity::EXACT};
    const auto knowledge = CKnowledgePlan::tryCreate({{"decode", {schema}, {value}, {}, {}, false}});
    assert(knowledge.hasValue());
    const auto blocked = knowledge.value().tryAnalyze({});
    assert(blocked.hasValue() && !blocked.value().complete());
    const auto complete = knowledge.value().tryAnalyze({schema});
    assert(complete.hasValue() && complete.value().complete() && complete.value().has(value));
    assert(CKnowledgePlan::tryCreate({{"", {}, {}, {}, {}, false}}).encounteredError());
    assert(knowledge.value().tryAnalyze({{{KnowledgeKind::CLASS_SCHEMA, ""}, KnowledgeFidelity::EXACT}}).encounteredError());
    CStreamSectionStates states;
    auto state = std::make_unique<State>();
    auto* original = state.get();
    assert(states.tryAdd("state", std::move(state)).hasValue());
    assert(states.tryAdd("state", std::make_unique<State>()).encounteredError());
    assert(states.tryAdd("null", {}).encounteredError());
    const auto found = states.tryAt("state");
    assert(found.hasValue() && found.value() == original);
    assert(states.tryAt("missing").encounteredError());
    assert(CStreamStringServices{}.trySection("state").encounteredError());
    const CStreamStringServices services{nullptr, nullptr, &states};
    const auto service = services.trySection("state");
    assert(service.hasValue() && service.value() == original);
    CCallStackDebugContext ctx;
    assert(original->resourceCodeImpl("unknown", ctx).encounteredError());
    assert(original->resourceNameImpl(0, ctx).encounteredError());
}
