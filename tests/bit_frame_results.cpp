#include <lo6rs/stream/bit_frames.hpp>
#include <cstdlib>
#include <cstdio>
#include <source_location>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
constexpr auto MSB = StreamBitOrder::MOST_SIGNIFICANT_FIRST;
constexpr auto LSB = StreamBitOrder::LEAST_SIGNIFICANT_FIRST;
constexpr auto HIGH = StreamValueBitOrder::MOST_SIGNIFICANT_FIRST;
constexpr auto ZERO = StreamPaddingBit::ZERO;
constexpr auto ONE = StreamPaddingBit::ONE;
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
    CContext c;
    c.limits().m_maxGraphBytes = 3;
    const auto f = CBitLengthFrame::tryCreate(decimal_index(), MSB, ZERO);
    check(f.hasValue());
    check(CBitLengthFrame::tryCreate({}, MSB, ZERO).encounteredError());
    check(CBitLengthFrame::tryCreate(decimal_index(), static_cast<StreamBitOrder>(99), ZERO)
              .encounteredError());
    check(CBitLengthFrame::tryCreate(decimal_index(), MSB, static_cast<StreamPaddingBit>(99))
              .encounteredError());
    const auto failure = [&]() -> FieldStatus { LO6RS_FAIL(ctx, CError("callback failed")); }();
    std::ostringstream out;
    auto write = [&](auto& writer) -> FieldStatus {
        check(writer.writeBits(5, 3, HIGH) == OK && writer.alignToByte(ZERO) == OK);
        const auto result = write_aligned_payload_impl(
            writer, 1,
            [&](std::ostream& bytes) {
                return lo6rs::serialization::detail::write_byte_impl(bytes, 'Z', ctx);
            },
            ctx);
        if (result.encounteredError())
            return result;
        check(writer.writeBits(19, 5, HIGH) == OK);
        return std::monostate{};
    };
    check(f.value().writeImpl(out, c, 21, write, ctx).hasValue());
    check(out.str() == "21;\xa0Z\x98");
    std::ostringstream streaming;
    check(f.value().writeStreamingImpl(streaming, c, 21, write, ctx).hasValue());
    check(streaming.str() == out.str());
    auto read = [&](auto& reader) -> FieldStatus {
        std::uint64_t value{};
        check(reader.readBits(value, 3, HIGH) == OK && value == 5);
        check(reader.alignToByte(ZERO) == OK);
        const auto result = read_aligned_payload_impl(
            reader, 1,
            [](std::istream& bytes) -> FieldStatus {
                check(bytes.get() == 'Z');
                return std::monostate{};
            },
            ctx);
        if (result.encounteredError())
            return result;
        check(reader.readBits(value, 5, HIGH) == OK && value == 19);
        return std::monostate{};
    };
    for (bool stream : {false, true}) {
        std::istringstream in(out.str() + "!");
        check((stream ? f.value().readStreamingImpl(in, c, read, ctx)
                      : f.value().readImpl(in, c, read, ctx))
                  .hasValue());
        check(in.get() == '!');
    }
    std::istringstream skip(out.str() + "!");
    check(f.value().skipImpl(skip, c, ctx).hasValue() && skip.get() == '!');
    std::ostringstream rejected;
    check(f.value()
              .writeImpl(
                  rejected, c, 3, [&](CBitWriter&) { return failure; }, ctx)
              .getError() == failure.getError());
    check(rejected.str().empty());
    check(f.value()
              .writeImpl(
                  rejected, c, 25, [](CBitWriter&) -> FieldStatus { std::abort(); }, ctx)
              .encounteredError());
    check(rejected.str().empty());
    check(f.value()
              .writeImpl(
                  rejected, c, 3, [](CBitWriter&) -> FieldStatus { return std::monostate{}; }, ctx)
              .encounteredError());
    check(rejected.str().empty());
    check(f.value()
              .writeStreamingImpl(
                  rejected, c, 3, [&](CStreamBitWriter&) { return failure; }, ctx)
              .getError() == failure.getError());
    check(rejected.str() == "3;");
    for (const auto* bad : {"3;", "3;\xa1", "25;"}) {
        std::istringstream in(bad), skip_bad(bad);
        check(f.value()
                  .readImpl(
                      in, c, [](CBitReader&) -> FieldStatus { std::abort(); }, ctx)
                  .encounteredError());
        check(f.value().skipImpl(skip_bad, c, ctx).encounteredError());
    }
    std::istringstream valid("3;\xa0!");
    check(f.value()
              .readImpl(
                  valid, c, [&](CBitReader&) { return failure; }, ctx)
              .getError() == failure.getError());
    check(valid.get() == '!');
    std::istringstream padding("3;\xa1!");
    check(f.value()
              .readStreamingImpl(
                  padding, c,
                  [](CStreamBitReader& r) -> FieldStatus {
                      check(r.skipBits(3) == OK);
                      return std::monostate{};
                  },
                  ctx)
              .encounteredError());
    check(padding.get() == '!');
    const auto reversed = CBitLengthFrame::tryCreate(varuint_index(), LSB, ONE);
    check(reversed.hasValue());
    std::ostringstream little;
    check(reversed.value()
              .writeImpl(
                  little, c, 3,
                  [](CBitWriter& w) -> FieldStatus {
                      check(w.writeBits(5, 3, HIGH) == OK);
                      return std::monostate{};
                  },
                  ctx)
              .hasValue());
    check(little.str() == "\x03\xfd");
    std::istringstream masked("3;");
    masked.exceptions(std::ios_base::failbit | std::ios_base::badbit);
    check(f.value()
              .readStreamingImpl(
                  masked, c,
                  [&](CStreamBitReader& r) -> FieldStatus {
                      if (r.skipBits(3) != OK)
                          LO6RS_FAIL(ctx, CError("cursor read failed"));
                      return std::monostate{};
                  },
                  ctx)
              .encounteredError());
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)f.value().writeImpl(rejected, c, 25, write, throwing);
    } catch (const CException& error) {
        caught = error.describe().find("write bounded bit frame") != std::string::npos;
    }
    check(caught);
#endif
}
