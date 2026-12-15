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
    // Ordinary physical table headers remain independent of property framing.
    for (const auto* packed : {&format<CBinary>(), &format<CWire>()}) {
        for (auto identity : {ObjectIdentityEncoding::SEQUENTIAL, ObjectIdentityEncoding::ADDRESS32}) {
            c.identityEncoding() = identity;
            const auto table_plan = graph::graph_plan_impl(*packed, c, nullptr, ctx);
            check(table_plan.hasValue());
            auto table = [&](std::size_t n, std::string name, std::size_t ids, std::uint32_t address,
                             std::size_t bodies) {
                std::stringstream out;
                auto count = [&](std::size_t value) {
                    check(graph::table_count_write_impl(out, *packed, value, c, ctx).hasValue());
                };
                count(n);
                if (n == 1) {
                    check(write_dispatch_impl(*packed, out, name, c, ctx).hasValue());
                    if (identity == ObjectIdentityEncoding::ADDRESS32) {
                        count(ids);
                        check(write_dispatch_impl(*packed, out, address, c, ctx).hasValue());
                    }
                    count(bodies);
                }
                return out.str();
            };
            auto read_table = [&](std::istream& stream) {
                return graph::read_positional_graph_records_impl(stream, *packed, c, table_plan.value(), ctx);
            };
            const auto bytes = table(1, "Node", 1, 42, 1);
            std::istringstream body(bytes + "!");
            const auto acquired = read_table(body);
            check(acquired.hasValue() && acquired.value().size() == 1 && body.peek() == '!');
            check(acquired.value()[0].m_reference.m_name == "Node" && acquired.value()[0].m_body.empty());
            check(acquired.value()[0].m_reference.m_identity == (identity == ObjectIdentityEncoding::ADDRESS32 ? "42" : "1"));
            check(graph::finish_graph_table_body_impl(body, *packed, c, ctx).hasValue());
            check(graph::finish_graph_table_impl(body, *packed, c, ctx).hasValue() && body.peek() == '!');
            for (std::size_t length = 0; length < bytes.size(); ++length) {
                std::istringstream truncated(bytes.substr(0, length));
                check(read_table(truncated).encounteredError());
            }
            for (auto malformed : {table(0, "Node", 1, 42, 1), table(1, "", 1, 42, 1),
                                  table(1, "Node", 1, 42, 2)}) {
                std::istringstream invalid(malformed);
                check(read_table(invalid).encounteredError());
            }
            if (identity == ObjectIdentityEncoding::ADDRESS32) {
                for (auto malformed : {table(1, "Node", 0, 42, 1), table(1, "Node", 1, 0, 1)}) {
                    std::istringstream invalid(malformed);
                    check(read_table(invalid).encounteredError());
                }
            }
            c.limits().m_maxCollection = 0;
            std::istringstream limited(bytes);
            check(read_table(limited).encounteredError());
            c = CContext{};
        }
    }
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try { (void)graph::read_inline_graph_records_impl(missing, format<CBinary>(), c, plan.value(), throwing); }
    catch (const CException& error) { caught = error.error().code() == ErrorCode::INVALID_GRAPH_ENVELOPE; }
    check(caught);
#endif
}
