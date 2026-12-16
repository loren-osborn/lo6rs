#include <lo6rs/formats/text_graph_scan.hpp>
#include <cstdlib>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool good) {
    if (!good)
        std::abort();
}
} // namespace
int main() {
    CCallStackDebugContext ctx;
    CContext c;
    std::ostringstream out;
    check(serialization::detail::merge_reference_write_impl(out, {"Node", "4294967295"}, c, ctx)
              .hasValue());
    check(out.str() == "\"Node\" 0xFFFFFFFF");
    std::istringstream in(out.str() + "{");
    auto parsed = serialization::detail::merge_reference_read_impl(in, c, ctx);
    check(parsed.hasValue() && parsed.value().m_name == "Node" &&
          parsed.value().m_identity == "4294967295" && in.peek() == '{');
    std::istringstream null_in("null;");
    auto null_ref = serialization::detail::merge_reference_read_impl(null_in, c, ctx);
    check(null_ref.hasValue() && null_ref.value().m_identity.empty() && null_in.peek() == ';');
    out.str("");
    check(serialization::detail::merge_reference_write_impl(out, {}, c, ctx).hasValue() &&
          out.str() == "null");
    for (auto input : {"nullx", "\"Node\"0x00000001", "\"Node\" 0x00000000", "\"Node\" 0x00000001x",
                       "\"Node\" 0x01", "\"Node\" 0x1234567Q"}) {
        std::istringstream bad(input);
        auto failed = serialization::detail::merge_reference_read_impl(bad, c, ctx);
        check(failed.encounteredError() &&
              failed.context()->m_operation == "read Text graph reference");
    }
    out.str("");
    auto failed = serialization::detail::merge_reference_write_impl(out, {"Node", "01"}, c, ctx);
    check(failed.encounteredError() &&
          failed.getError()->code() == ErrorCode::INVALID_OBJECT_IDENTITY && out.str().empty());
    c.limits().m_maxString = 3;
    check(serialization::detail::merge_reference_write_impl(out, {"Node", "1"}, c, ctx)
              .encounteredError() &&
          out.str().empty());
    out.setstate(std::ios::badbit);
    check(serialization::detail::merge_reference_write_impl(out, {}, c, ctx).encounteredError());
    CContext graph;
    std::istringstream document(
        R"("Node" 0x00000001 { "a" = "Node" 0x00000002 { "back" = "Node" 0x00000001; }; "b" = "Node" 0x00000002; }!)");
    auto records =
        serialization::detail::CMergeGraphScanner(document, graph, true).documentImpl(ctx);
    check(records.hasValue() && records.value().size() == 2 && document.peek() == '!');
    check(records.value()[0].m_reference.m_identity == "1" &&
          records.value()[1].m_reference.m_identity == "2");
    check(records.value()[0].m_body == R"({ "a" = "Node" 0x00000002 ; "b" = "Node" 0x00000002; })");
    check(records.value()[1].m_body == R"({ "back" = "Node" 0x00000001; })");
    for (auto text : {R"("Node" 0x00000001 { "other" = "Node" 0x00000002; })",
                      R"("Node" 0x00000001 { "other" = "Other" 0x00000001; })",
                      R"("Node" 0x00000001 { "other" = "Node" 0x00000001 {}; })",
                      R"("Node" 0x00000001 { [})", R"("Node" 0x00000001 { "unterminated)"}) {
        std::istringstream bad(text);
        auto rejected =
            serialization::detail::CMergeGraphScanner(bad, graph, true).documentImpl(ctx);
        check(rejected.encounteredError() &&
              rejected.context()->m_operation == "discover Text graph document");
    }
    graph.limits().m_maxDepth = 1;
    std::istringstream deep(R"("Node" 0x00000001 { [1] })");
    check(serialization::detail::CMergeGraphScanner(deep, graph, true)
              .documentImpl(ctx)
              .encounteredError());
    graph = CContext{};
    std::size_t calls = 0;
    serialization::detail::context_execution(graph).m_writeOpaqueGraphReference =
        [&](std::ostream& target, const CInlineGraphReference& ref, std::string_view raw,
            bool separator, const CContext&,
            CCallStackDebugContext& active) -> CResult<std::monostate> {
        ++calls;
        check(ref.m_identity == "1" && raw == "\"Node\" 0x00000001 " && separator);
        return serialization::detail::write_bytes_impl(target, "replacement ", active);
    };
    std::istringstream opaque(R"(["Node" 0x00000001 , "ordinary" 0])");
    std::ostringstream replay;
    check(serialization::detail::CMergeGraphScanner(opaque, graph, false)
              .opaqueImpl(replay, ctx)
              .hasValue());
    check(calls == 1 && replay.str() == R"([replacement , "ordinary" 0])");
    std::istringstream unstaged(R"("Node" 0x00000001 {})");
    check(serialization::detail::CMergeGraphScanner(unstaged, graph, false)
              .opaqueImpl(replay, ctx)
              .encounteredError());
    check(calls == 1);
}
