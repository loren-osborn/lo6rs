#include <lo6rs/stream/bit_components.hpp>
#include <array>
#include <cstdlib>
#include <cstdio>
#include <source_location>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
constexpr auto MSB = StreamBitOrder::MOST_SIGNIFICANT_FIRST;
constexpr auto HIGH = StreamValueBitOrder::MOST_SIGNIFICANT_FIRST;
constexpr auto OK = StreamBitError::NONE;
void check(bool condition, std::source_location loc = std::source_location::current()) {
    if (!condition) {
        std::fprintf(stderr, "failed at %u\n", loc.line());
        std::abort();
    }
}
} // namespace
int main() {
    CCallStackDebugContext ctx;
    auto tag = CBitUnsignedCodec::tryCreate(8, HIGH);
    check(tag.hasValue());
    check(CBitUnsignedCodec::tryCreate(0, HIGH).encounteredError());
    check(CBitUnsignedCodec::tryCreate(65, HIGH).encounteredError());
    check(CBitUnsignedCodec::tryCreate(3, static_cast<StreamValueBitOrder>(99)).encounteredError());
    std::array<std::byte, 3> bytes{};
    CBitWriter writer(bytes, 24, MSB);
    check(tag.value().write(writer, 0x12) == OK);
    const auto failure = [&]() -> FieldStatus { LO6RS_FAIL(ctx, CError("callback failure")); }();
    check(write_aligned_payload_impl(
              writer, 1,
              [&](std::ostream& out) {
                  out.put('x');
                  return failure;
              },
              ctx)
              .getError() == failure.getError());
    check(writer.position() == 8 && bytes[1] == std::byte{});
    check(write_aligned_payload_impl(
              writer, 1, [](std::ostream&) -> FieldStatus { return std::monostate{}; }, ctx)
              .encounteredError());
    check(write_aligned_payload_impl(
              writer, 1,
              [](std::ostream& out) -> FieldStatus {
                  out << "xx";
                  return std::monostate{};
              },
              ctx)
              .encounteredError());
    check(writer.position() == 8 && bytes[1] == std::byte{});
    check(write_aligned_payload_impl(
              writer, 1,
              [&](std::ostream& out) {
                  return lo6rs::serialization::detail::write_byte_impl(out, 'z', ctx);
              },
              ctx)
              .hasValue());
    check(tag.value().write(writer, 0x34) == OK && bytes[1] == std::byte{'z'});
    CBitReader reader(bytes, 24, MSB);
    std::uint64_t value{};
    check(tag.value().read(reader, value) == OK && value == 0x12);
    check(read_aligned_payload_impl(
              reader, 1,
              [&](std::istream& in) {
                  check(in.get() == 'z');
                  return failure;
              },
              ctx)
              .getError() == failure.getError());
    check(reader.position() == 8);
    check(read_aligned_payload_impl(
              reader, 1, [](std::istream&) -> FieldStatus { return std::monostate{}; }, ctx)
              .encounteredError());
    check(reader.position() == 8);
    check(read_aligned_payload_impl(
              reader, 1,
              [](std::istream& in) -> FieldStatus {
                  check(in.get() == 'z');
                  return std::monostate{};
              },
              ctx)
              .hasValue());
    check(tag.value().read(reader, value) == OK && value == 0x34);
    std::ostringstream output;
    CStreamBitWriter stream_writer(output, 16, MSB);
    check(write_aligned_payload_impl(
              stream_writer, 1,
              [&](std::ostream& out) {
                  out.put('x');
                  return failure;
              },
              ctx)
              .getError() == failure.getError());
    check(output.str().empty() && stream_writer.position() == 0);
    check(write_aligned_payload_impl(
              stream_writer, 1,
              [&](std::ostream& out) {
                  return lo6rs::serialization::detail::write_byte_impl(out, 'a', ctx);
              },
              ctx)
              .hasValue());
    check(output.str() == "a");
    std::istringstream input("ab");
    CStreamBitReader stream_reader(input, 16, MSB);
    check(read_aligned_payload_impl(
              stream_reader, 1,
              [&](std::istream& in) {
                  check(in.get() == 'a');
                  return failure;
              },
              ctx)
              .getError() == failure.getError());
    check(stream_reader.position() == 8 && input.get() == 'b');
#if !LO6RS_HAS_EXCEPTIONS
    std::istringstream masked("");
    masked.exceptions(std::ios_base::failbit);
    CStreamBitReader masked_reader(masked, 8, MSB);
    check(read_aligned_payload_impl(
              masked_reader, 1, [](std::istream&) -> FieldStatus { std::abort(); }, ctx)
              .encounteredError());
#endif
}
