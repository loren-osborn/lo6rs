#include <lo6rs/stream/base64.hpp>
#include <lo6rs/stream/framed_values.hpp>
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

int main() {
    check(tryBase64Field(nullptr).encounteredError());
    check(tryBase64Field(positional_field()).encounteredError());
    const auto frame = tryBase64Field(quoted_field());
    check(frame.hasValue());
    const auto strings = tryFramedString(frame.value());
    const auto ints = tryFramedInteger(little_endian_integer(), frame.value());
    check(strings.hasValue() && ints.hasValue());
    CContext c;
    const auto shape = CStreamIntegerShape{4, StreamSignedness::UNSIGNED_VALUE};
    std::stringstream encoded;
    check(strings.value()->tryWrite(encoded, "foo", c).hasValue());
    check(ints.value()->tryWrite(encoded, 123456, shape).hasValue());
    check(encoded.str() == "\"Zm9v\"\"QOIBAA==\"");
    const auto value = strings.value()->tryRead(encoded, c);
    const auto integer = ints.value()->tryRead(encoded, shape);
    check(value.hasValue() && value.value() == "foo");
    check(integer.hasValue() && integer.value() == 123456);
    for (auto malformed :
         {"\"A\"", "\"AB==\"", "\"AAB=\"", "\"AA==AAAA\"", "\"AA-_\"", "\"AA A\"", "\"AA=="}) {
        bool called = false;
        std::istringstream input(malformed), skip(malformed);
        const auto read = tryReadFramedValue(*frame.value(), input, c, [&](auto&) -> FieldStatus {
            called = true;
            return std::monostate{};
        });
        check(read.encounteredError() && !called);
        check(trySkipFramedValue(*frame.value(), skip, c).encounteredError());
    }
    std::istringstream consecutive("\"Zg==\"\"Zm9v\"!");
    check(trySkipFramedValue(*frame.value(), consecutive, c).hasValue());
    const auto next = strings.value()->tryRead(consecutive, c);
    check(next.hasValue() && next.value() == "foo" && consecutive.get() == '!');
    c.limits().m_maxGraphBytes = 4;
    c.limits().m_maxString = 1;
    std::stringstream limited;
    check(strings.value()->tryWrite(limited, "f", c).hasValue());
    check(limited.str() == "\"Zg==\"");
    check(strings.value()->tryWrite(limited, "fo", c).encounteredError());
    std::istringstream too_long("\"Zm8=\"");
    check(strings.value()->tryRead(too_long, c).encounteredError());
    check(limited.str() == "\"Zg==\"");
}
