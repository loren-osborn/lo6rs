#include <lo6rs/stream/record_layout.hpp>
#include <cstdlib>
#include <cstdio>
#include <source_location>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool good, std::source_location where = std::source_location::current()) {
    if (!good) {
        std::fprintf(stderr, "record layout failure on line %u\n", where.line());
        std::abort();
    }
}
struct Packet {
    std::uint8_t size{};
    std::string data;
};
} // namespace

int main() {
    CStreamRecordLayout<Packet> layout;
    CStreamRecordLocal<std::uint8_t> key;
    const auto byte = tryRecordInteger<std::uint8_t>(little_endian_integer());
    check(byte.hasValue());
    auto choose = [](std::uint8_t size) { return record_bytes(size); };
    check(layout.tryValueFrom("data", &Packet::data, key, choose).encounteredError());
    check(layout.tryTextDelimitedFields('[', ')', ',').encounteredError());
    check(layout.tryInteger("size", &Packet::size, nullptr).encounteredError());
    check(layout.tryString("data", &Packet::data, nullptr).encounteredError());
    check(layout.tryConstant("tag", std::uint8_t{42}, little_endian_integer()).hasValue());
    check(layout.tryValueAsLocal("size", &Packet::size, key, byte.value()).hasValue());
    check(layout.tryValueAsLocal("size", &Packet::size, key, byte.value()).encounteredError());
    check(layout.tryValueFrom("data", &Packet::data, key, choose).hasValue());
    const auto bytes = layout.tryEncode({2, "hi"});
    check(bytes.hasValue() && bytes.value() == "*\002hi");
    const auto decoded = layout.tryDecode(bytes.value());
    check(decoded.hasValue() && decoded.value().size == 2 && decoded.value().data == "hi");
    check(layout.tryDecode("*\002h").encounteredError());
    check(layout.tryDecode("!\002hi").encounteredError());
    check(layout.tryEncode({1, "hi"}).encounteredError());
    CStreamRecordLayout<Packet> sequence;
    sequence.sequenceFields<CBinary>();
    check(sequence.tryInteger("size", &Packet::size, little_endian_integer()).hasValue());
    const auto encoded = sequence.tryEncode({5, {}});
    check(encoded.hasValue());
    const auto copy = sequence.tryDecode(encoded.value());
    check(copy.hasValue() && copy.value().size == 5);
    check(sequence.tryTextDelimitedFields('(', ')', ',').hasValue());
    check(sequence.tryEncode({3, {}}).hasValue());
}
