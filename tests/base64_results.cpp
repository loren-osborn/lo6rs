#include <lo6rs/stream/base64.hpp>
#include <lo6rs/stream/framed_values.hpp>
#include <cassert>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;

int main() {
    assert(tryBase64Field(nullptr).encounteredError());
    assert(tryBase64Field(positional_field()).encounteredError());
    const auto frame = tryBase64Field(quoted_field());
    assert(frame.hasValue());
    const auto strings = tryFramedString(frame.value());
    const auto ints = tryFramedInteger(little_endian_integer(), frame.value());
    assert(strings.hasValue() && ints.hasValue());
    CContext c;
    const auto shape = CStreamIntegerShape{4, StreamSignedness::UNSIGNED_VALUE};
    std::stringstream encoded;
    assert(strings.value()->tryWrite(encoded, "foo", c).hasValue());
    assert(ints.value()->tryWrite(encoded, 123456, shape).hasValue());
    assert(encoded.str() == "\"Zm9v\"\"QOIBAA==\"");
    const auto value = strings.value()->tryRead(encoded, c);
    const auto integer = ints.value()->tryRead(encoded, shape);
    assert(value.hasValue() && value.value() == "foo");
    assert(integer.hasValue() && integer.value() == 123456);
    for (auto malformed : {"\"A\"", "\"AB==\"", "\"AAB=\"", "\"AA==AAAA\"", "\"AA-_\"", "\"AA A\"", "\"AA=="}) {
        bool called = false;
        std::istringstream input(malformed), skip(malformed);
        const auto read = tryReadFramedValue(*frame.value(), input, c, [&](auto&) -> FieldStatus {
            called = true; return std::monostate{};
        });
        assert(read.encounteredError() && !called);
        assert(trySkipFramedValue(*frame.value(), skip, c).encounteredError());
    }
    std::istringstream consecutive("\"Zg==\"\"Zm9v\"!");
    assert(trySkipFramedValue(*frame.value(), consecutive, c).hasValue());
    const auto next = strings.value()->tryRead(consecutive, c);
    assert(next.hasValue() && next.value() == "foo" && consecutive.get() == '!');
    c.limits().m_maxGraphBytes = 4;
    c.limits().m_maxString = 1;
    std::stringstream limited;
    assert(strings.value()->tryWrite(limited, "f", c).hasValue());
    assert(limited.str() == "\"Zg==\"");
    assert(strings.value()->tryWrite(limited, "fo", c).encounteredError());
    std::istringstream too_long("\"Zm8=\"");
    assert(strings.value()->tryRead(too_long, c).encounteredError());
    assert(limited.str() == "\"Zg==\"");
}
