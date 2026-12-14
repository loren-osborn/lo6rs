#include <lo6rs/formats/numbers.hpp>
#include <cstdlib>
#include <iostream>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition) {
    if (!condition)
        std::abort();
}
void exact_evidence() {
    std::ostringstream out;
    check(tryWriteExactFloat(out, 0.1f).hasValue());
    check(out.str() == "0.100000001490116119384765625");
    out.str("");
    check(tryWriteExactFloat(out, -0.0).hasValue() && out.str() == "-0");
    out.str("");
    check(tryWriteExactFloat(out, std::numeric_limits<double>::denorm_min()).hasValue());
    check(out.str().starts_with("0.") && out.str().size() == 1076 && out.str().back() == '5');
    out.str("");
    check(tryWriteExactFloat(out, std::numeric_limits<double>::max()).hasValue());
    check(out.str().size() == 309 && out.str().find('.') == std::string::npos);
    out.str("");
    auto invalid = tryWriteExactFloat(out, std::numeric_limits<double>::infinity());
    check(invalid.encounteredError() && out.str().empty());
    check(invalid.getError()->code() == ErrorCode::INVALID_EXACT_NUMERIC_EVIDENCE);
    check(invalid.context()->m_frame.m_operation == "exact numeric evidence");
    check(tryWriteExactFloat(out, std::numeric_limits<float>::quiet_NaN()).encounteredError());
    CCallStackDebugContext context;
    out.iword(serialization::detail::exact_numeric_evidence_slot()) = 1;
    check(serialization::detail::number_write_impl(out, 0.1f, context).hasValue());
    check(out.str() == "0.100000001490116119384765625");
    out.str("");
    out.iword(serialization::detail::exact_numeric_evidence_slot()) = 0;
    check(serialization::detail::number_write_impl(out, 0.1f, context).hasValue());
    check(out.str() == "0.1");
    out.setstate(std::ios::badbit);
    check(tryWriteExactFloat(out, 1.0).encounteredError());
#if LO6RS_ENABLE_EXCEPTIONS
    bool caught = false;
    try {
        writeExactFloat(out, std::numeric_limits<double>::infinity());
    } catch (const CSpecificException<CError>& e) {
        caught = e.describe() == invalid.describeError();
    }
    check(caught);
#endif
}
} // namespace
int main() {
    exact_evidence();
    std::cout << "physical evidence results PASS\n";
}
