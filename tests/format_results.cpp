#include <lo6rs/formats/factory.hpp>
#include <lo6rs/formats/generic_dispatch.hpp>
#include <cstdlib>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool good) {
    if (!good)
        std::abort();
}
using serialization::detail::parse_generic_value_impl;
template <class F> void fields() {
    const auto& f = format<F>();
    check(f.m_pResultFields && f.m_pResultSequence);
#if !LO6RS_HAS_EXCEPTIONS
    check(!f.m_pBeginWrite && !f.m_pReadGeneric && !f.m_pSequenceBeginRead);
#endif
    CCallStackDebugContext ctx;
    CContext c;
    std::ostringstream out;
    check(f.m_pResultFields->m_pBeginWrite(out, c, ctx).hasValue());
    check(f.m_pResultFields->m_pFieldWrite(out, "field", c, ctx).hasValue());
    check(CCodec<int, F>::writeImpl(out, 7, c, ctx).hasValue());
    check(f.m_pResultFields->m_pFieldEndWrite(out, c, ctx).hasValue());
    check(f.m_pResultFields->m_pEndWrite(out, c, ctx).hasValue());
    std::istringstream in(out.str());
    check(f.m_pResultFields->m_pBeginRead(in, c, ctx).hasValue());
    check(f.m_pResultFields->m_pFieldRead(in, "field", c, ctx).hasValue());
    auto value = CCodec<int, F>::readImpl(in, c, ctx);
    check(value.hasValue() && value.value() == 7);
    check(f.m_pResultFields->m_pFieldEndRead(in, c, ctx).hasValue());
    check(f.m_pResultFields->m_pEndRead(in, c, ctx).hasValue());
}
template <class F> void generic() {
    const auto& f = format<F>();
    CContext c;
    CCallStackDebugContext ctx;
    check(f.m_pResultGeneric);
    auto value = parse_generic_value_impl(R"([1; {"x" = "test";}])", f, c, ctx);
    check(value.hasValue() && value.value().render() == R"([1; {"x" = "test";}])");
    std::ostringstream out;
    check(f.m_pResultGeneric->m_pWrite(out, value.value(), c, ctx).hasValue());
    check(out.str() == value.value().render());
    for (auto text : {"", "1; 2", "[1;", "[1;}", "\"unterminated"}) {
        auto failed = parse_generic_value_impl(text, f, c, ctx);
        check(failed.encounteredError() &&
              failed.context()->m_operation == "parse independent opaque value");
    }
    auto invalid = value.value();
    invalid.m_spelling = "1;";
    out.str("");
    check(f.m_pResultGeneric->m_pWrite(out, invalid, c, ctx).encounteredError() &&
          out.str().empty());
    c.limits().m_maxString = 2;
    check(parse_generic_value_impl("123", f, c, ctx).encounteredError());
    std::istringstream full(" \n");
    auto complete = f.m_pResultGeneric->m_pComplete(full, ctx);
    check(complete.hasValue() && complete.value());
    std::istringstream incomplete("x");
    auto partial = f.m_pResultGeneric->m_pComplete(incomplete, ctx);
    check(partial.hasValue() && !partial.value());
}
template <class F> void tree() {
    const auto& f = format<F>();
    CCallStackDebugContext ctx;
    CContext c;
    check(f.m_pResultTree);
    std::ostringstream out;
    check(f.m_pResultTree->m_pClassWrite(out, "Node", c, ctx).hasValue());
#if LO6RS_HAS_EXCEPTIONS
    std::ostringstream old;
    f.m_pTreeClassWrite(old, "Node", c);
    check(old.str() == out.str());
#endif
    std::istringstream in(out.str());
    auto name = f.m_pResultTree->m_pClassRead(in, c, ctx);
    check(name.hasValue() && name.value() == "Node");
    c.limits().m_maxString = 2;
    out.str("");
    check(f.m_pResultTree->m_pClassWrite(out, "Node", c, ctx).encounteredError() &&
          out.str().empty());
}
} // namespace
int main() {
    fields<CText>();
    fields<CLegacyText>();
    fields<CBinary>();
    fields<CWire>();
    generic<CText>();
    generic<CLegacyText>();
    tree<CText>();
    tree<CBinary>();
    tree<CWire>();
    CContext c;
    CCallStackDebugContext ctx;
    check(!format<CBinary>().m_pResultGeneric && !format<CLegacyText>().m_pResultTree);
    check(parse_generic_value_impl("1", format<CBinary>(), c, ctx).encounteredError());
    const auto& graph = *format<CText>().m_pResultInlineGraph;
    std::istringstream in(R"("Node" 0x00000001 {})");
    auto records = graph.m_pReadDocument(in, c, ctx);
    check(records.hasValue() && records.value().size() == 1 &&
          records.value().front().m_body == "{}");
}
