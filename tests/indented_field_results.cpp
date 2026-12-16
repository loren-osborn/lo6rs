#include <lo6rs/stream/indented_fields.hpp>
#include <cstdlib>
#include <cstdio>
#include <source_location>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition, std::source_location location = std::source_location::current()) {
    if (!condition) {
        std::fprintf(stderr, "failed at %u\n", location.line());
        std::abort();
    }
}
void test() {
    CCallStackDebugContext ctx;
    CContext c;
    check(tryIndentedField("").encounteredError());
    check(tryIndentedField("x").encounteredError());
    check(tryIndentedField(std::string(17, ' ')).encounteredError());
    const auto frame = tryIndentedField(" \t");
    check(frame.hasValue());
    const auto exercise = [&](std::string payload, std::string expected) {
        std::ostringstream out;
        const auto writer = [&](std::ostream& stream) {
            return serialization::detail::write_bytes_impl(stream, payload, ctx);
        };
        check(tryWriteFramedValue(*frame.value(), out, c, writer).hasValue() &&
              out.str() == expected);
        std::istringstream input(out.str() + "!");
        std::string recovered;
        check(tryReadFramedValue(*frame.value(), input, c,
                                 [&](std::istream& stream) -> FieldStatus {
                                     recovered.assign(std::istreambuf_iterator<char>(stream), {});
                                     return std::monostate{};
                                 })
                  .hasValue() &&
              recovered == payload && input.get() == '!');
        std::istringstream skipped(out.str() + "!");
        check(trySkipFramedValue(*frame.value(), skipped, c).hasValue() && skipped.get() == '!');
        for (std::size_t n = 0; n < expected.size(); ++n) {
            std::istringstream truncated(expected.substr(0, n));
            bool called = false;
            check(tryReadFramedValue(*frame.value(), truncated, c,
                                     [&](auto&) -> FieldStatus {
                                         called = true;
                                         return std::monostate{};
                                     })
                      .encounteredError() &&
                  !called);
        }
    };
    exercise("", "|\n \t\n.\n");
    exercise("a\n.\n\r\n", "|\n \ta\n \t.\n \t\r\n \t\n.\n");
    for (const auto malformed : {"|\n.\n", "|\n  a\n.\n", "|\n \ta\n.x", "x\n \ta\n.\n"}) {
        std::istringstream input(malformed);
        check(trySkipFramedValue(*frame.value(), input, c).encounteredError());
    }
    c.limits().m_maxGraphBytes = 1;
    std::istringstream too_long("|\n \ta\n \tb\n.\n");
    check(trySkipFramedValue(*frame.value(), too_long, c).encounteredError());
    std::ostringstream out;
    check(tryWriteFramedValue(*frame.value(), out, c,
                              [&](auto& stream) {
                                  return serialization::detail::write_bytes_impl(stream, "ab", ctx);
                              })
              .encounteredError() &&
          out.str().empty());
    std::istringstream not_consumed("|\n \ta\n.\n");
    check(tryReadFramedValue(*frame.value(), not_consumed, c, [](auto&) -> FieldStatus {
              return std::monostate{};
          }).encounteredError());
}
} // namespace
int main() {
    test();
}
