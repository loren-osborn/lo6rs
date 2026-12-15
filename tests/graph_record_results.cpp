#include <lo6rs/graph/record_preflight.hpp>
#include <cstdlib>
#include <cstdio>
#include <source_location>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace graph = lo6rs::serialization::detail;
namespace {
void check(bool good, std::source_location loc = std::source_location::current()) {
    if (!good) { std::fprintf(stderr, "check failed at %s:%u\n", loc.file_name(), loc.line()); std::abort(); }
}
}
int main() {
    CContext c;
    CCallStackDebugContext ctx;
    const auto& f = format<CText>();
    const auto plan = graph::graph_plan_impl(f, c, nullptr, ctx);
    check(plan.hasValue());
    const char* valid = R"("Node" 0x00000001 { "a" = "Node" 0x00000002 { "back" = "Node" 0x00000001; }; "b" = "Node" 0x00000002; }!)";
    auto read = [&](std::istream& in) { return graph::read_inline_graph_records_impl(in, f, c, plan.value(), ctx); };
    std::istringstream in(valid);
    auto records = read(in);
    check(records.hasValue() && records.value().size() == 2 && in.peek() == '!');
    check(records.value()[0].m_reference.m_identity == "1" && records.value()[1].m_reference.m_identity == "2");
    check(records.value()[0].m_body == R"({ "a" = "Node" 0x00000002 ; "b" = "Node" 0x00000002; })");
    for (auto malformed : {R"("Node" 0x00000001 { "other" = "Node" 0x00000002; })",
                           R"("Node" 0x00000001 { "other" = "Node" 0x00000001 {}; })",
                           R"("Node" 0x00000001 {)", ""}) {
        std::istringstream bad(malformed);
        auto rejected = read(bad);
        check(rejected.encounteredError() && !rejected.getValue() && rejected.context());
    }
    c.limits().m_maxCollection = 1;
    std::istringstream count(valid);
    check(read(count).encounteredError());
    c = CContext{};
    c.limits().m_maxGraphBytes = 4;
    std::istringstream budget(valid);
    check(read(budget).encounteredError());
    c = CContext{};
    std::istringstream missing(valid);
    check(graph::read_inline_graph_records_impl(missing, format<CBinary>(), c, plan.value(), ctx).encounteredError() && missing.tellg() == 0);
    auto unregistered = f;
    check(graph::read_inline_graph_records_impl(missing, unregistered, c, plan.value(), ctx).encounteredError() && missing.tellg() == 0);
    const graph::CGraphOperationPlan positional{graph::GraphEnvelope::POSITIONAL_TABLE, ObjectIdentityEncoding::SEQUENTIAL};
    check(graph::read_inline_graph_records_impl(missing, f, c, positional, ctx).encounteredError() && missing.tellg() == 0);
    check(graph::validate_graph_records_impl(records.value(), c, positional, ctx).encounteredError());
    auto damaged = records.value();
    damaged[0].m_reference.m_name.clear();
    check(graph::validate_graph_records_impl(damaged, c, plan.value(), ctx).encounteredError());
    std::istringstream unreadable(valid);
    unreadable.setstate(std::ios::badbit);
    check(read(unreadable).encounteredError());
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try { (void)graph::read_inline_graph_records_impl(missing, format<CBinary>(), c, plan.value(), throwing); }
    catch (const CException& error) { caught = error.error().code() == ErrorCode::INVALID_GRAPH_ENVELOPE; }
    check(caught);
#endif
}
