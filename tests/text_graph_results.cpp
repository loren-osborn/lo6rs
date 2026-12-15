#include <lo6rs/formats/text_graph_reference.hpp>
#include <cstdlib>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool good) { if (!good) std::abort(); }
}
int main() {
    CCallStackDebugContext ctx;
    CContext c;
    std::ostringstream out;
    check(serialization::detail::merge_reference_write_impl(out, {"Node", "4294967295"}, c, ctx).hasValue());
    check(out.str() == "\"Node\" 0xFFFFFFFF");
    std::istringstream in(out.str() + "{");
    auto parsed = serialization::detail::merge_reference_read_impl(in, c, ctx);
    check(parsed.hasValue() && parsed.value().m_name == "Node" && parsed.value().m_identity == "4294967295" && in.peek() == '{');
    std::istringstream null_in("null;");
    auto null_ref = serialization::detail::merge_reference_read_impl(null_in, c, ctx);
    check(null_ref.hasValue() && null_ref.value().m_identity.empty() && null_in.peek() == ';');
    out.str("");
    check(serialization::detail::merge_reference_write_impl(out, {}, c, ctx).hasValue() && out.str() == "null");
    for (auto input : {"nullx", "\"Node\"0x00000001", "\"Node\" 0x00000000", "\"Node\" 0x00000001x", "\"Node\" 0x01", "\"Node\" 0x1234567Q"}) {
        std::istringstream bad(input);
        auto failed = serialization::detail::merge_reference_read_impl(bad, c, ctx);
        check(failed.encounteredError() && failed.context()->m_operation == "read Text graph reference");
    }
    out.str("");
    auto failed = serialization::detail::merge_reference_write_impl(out, {"Node", "01"}, c, ctx);
    check(failed.encounteredError() && failed.getError()->code() == ErrorCode::INVALID_OBJECT_IDENTITY && out.str().empty());
    c.limits().m_maxString = 3;
    check(serialization::detail::merge_reference_write_impl(out, {"Node", "1"}, c, ctx).encounteredError() && out.str().empty());
    out.setstate(std::ios::badbit);
    check(serialization::detail::merge_reference_write_impl(out, {}, c, ctx).encounteredError());
}
