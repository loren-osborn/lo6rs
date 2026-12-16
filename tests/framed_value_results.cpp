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
    const auto frame = tryLengthFramedField(varuint_index());
    check(frame.hasValue());
    const auto strings = tryFramedString(frame.value());
    const auto ints = tryFramedInteger(little_endian_integer(), frame.value());
    const auto indices = tryFramedIndex(varuint_index(), frame.value());
    check(strings.hasValue() && ints.hasValue() && indices.hasValue());
    check(tryFramedString(positional_field()).encounteredError());
    check(tryFramedInteger(nullptr, frame.value()).encounteredError());
    check(tryFramedIndex(varuint_index(), frame.value(), 0).encounteredError());
    const CStreamIntegerShape shape{2, StreamSignedness::UNSIGNED_VALUE};
    CContext c;
    const std::string text("a\0b", 3);
    std::stringstream wire;
    check(strings.value()->tryWrite(wire, text, c).hasValue());
    check(ints.value()->tryWrite(wire, 0x1234, shape).hasValue());
    check(indices.value()->tryWrite(wire, 128).hasValue());
    check(wire.str() == std::string("\x03"
                                    "a\0b\x02\x34\x12\x02\x80\x01",
                                    10));
    const auto str = strings.value()->tryRead(wire, c);
    const auto integer = ints.value()->tryRead(wire, shape);
    const auto index = indices.value()->tryRead(wire);
    check(str.hasValue() && str.value() == text);
    check(integer.hasValue() && integer.value() == 0x1234);
    check(index.hasValue() && index.value() == 128);
    std::ostringstream out;
    auto too_wide = ints.value()->tryWrite(out, 0x10000, shape);
    check(too_wide.encounteredError() && out.str().empty());
    std::istringstream truncated("\x02\x34");
    check(ints.value()->tryRead(truncated, shape).encounteredError());
    std::istringstream extra("\x03\x34\x12\x99");
    check(ints.value()->tryRead(extra, shape).encounteredError());
    std::istringstream bad_varint("\x01\x80");
    check(indices.value()->tryRead(bad_varint).encounteredError());
    c.limits().m_maxString = 2;
    auto too_long = strings.value()->tryWrite(out, text, c);
    check(too_long.encounteredError() && out.str().empty());
    std::istringstream long_input("\x03"
                                  "abc");
    check(strings.value()->tryRead(long_input, c).encounteredError());
    // Composed count codec remains independently bounded.
    const auto nested = tryLengthPrefixedString(indices.value());
    check(nested.hasValue());
    c.limits().m_maxString = 8;
    std::stringstream nested_wire;
    check(nested.value()->tryWrite(nested_wire, "xy", c).hasValue());
    check(nested_wire.str() == "\x01\x02xy");
    const auto decoded = nested.value()->tryRead(nested_wire, c);
    check(decoded.hasValue() && decoded.value() == "xy");
}
