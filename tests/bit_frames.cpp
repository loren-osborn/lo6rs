#include <lo6rs/stream/bit_frames.hpp>
#include <lo6rs/stream/base64.hpp>
#include <array>
#include <iostream>
#include <sstream>

using namespace lo6rs::serialization;
namespace {
constexpr auto MSB = StreamBitOrder::MOST_SIGNIFICANT_FIRST;
constexpr auto LSB = StreamBitOrder::LEAST_SIGNIFICANT_FIRST;
constexpr auto HIGH = StreamValueBitOrder::MOST_SIGNIFICANT_FIRST;
constexpr auto ZERO = StreamPaddingBit::ZERO;
constexpr auto ONE = StreamPaddingBit::ONE;
constexpr auto OK = StreamBitError::NONE;
void check(bool condition_bool, const char* message_ptr) {
    if (!condition_bool)
        throw std::runtime_error(message_ptr);
}
template <class Action> void rejects(Action action, const char* message_ptr) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error(message_ptr);
}

void mixed_frames() {
    CContext context;
    context.limits().m_maxGraphBytes = 3;
    const CBitLengthFrame frame(decimal_index(), MSB, ZERO);
    check(frame.representation() == StreamRepresentation::BINARY_ONLY &&
              frame.boundaryContract().m_kind == StreamBoundaryKind::BIT_LENGTH_PREFIX,
          "incorrect complete frame contract");
    const CBitUnsignedCodec tag(3, HIGH), suffix(5, HIGH);
    std::ostringstream out;
    frame.write(out, context, 21, [&](CBitWriter& writer) {
        check(tag.write(writer, 5) == OK && writer.alignToByte(ZERO) == OK, "first bits");
        write_aligned_payload(writer, 1, [](std::ostream& bytes) { bytes.put('Z'); });
        check(suffix.write(writer, 19) == OK, "last bits");
    });
    frame.write(out, context, 0,
                [](CBitWriter& writer) { check(writer.remaining() == 0, "empty frame"); });
    out.put('!');
    check(out.str() == std::string("21;\xa0Z\x98"
                                   "0;!"),
          "mixed frame golden bytes");
    std::istringstream in(out.str());
    frame.read(in, context, [&](CBitReader& reader) {
        std::uint64_t value = 0;
        check(reader.remaining() == 21 && tag.read(reader, value) == OK && value == 5 &&
                  reader.alignToByte(ZERO) == OK,
              "read first bits");
        read_aligned_payload(
            reader, 1, [](std::istream& bytes) { check(bytes.get() == 'Z', "read middle byte"); });
        check(suffix.read(reader, value) == OK && value == 19, "read suffix");
    });
    frame.read(in, context,
               [](CBitReader& reader) { check(reader.remaining() == 0, "empty read frame"); });
    check(in.get() == '!', "frame consumed trailing data");
    std::istringstream skipped(out.str());
    frame.skip(skipped, context);
    frame.skip(skipped, context);
    check(skipped.get() == '!', "independent skip extent");
}

void transformed_frame() {
    CContext context;
    const CBitLengthFrame frame(varuint_index(), LSB, ONE);
    const auto outer_ptr = base64_field(quoted_field());
    std::ostringstream out;
    outer_ptr->write(out, context, [&](std::ostream& bytes) {
        frame.write(bytes, context, 3, [](CBitWriter& writer) {
            check(writer.writeBits(5, 3, HIGH) == OK, "transformed bits");
        });
    });
    check(out.str() == "\"A/0=\"", "transformed frame golden bytes");
    std::istringstream in(out.str());
    outer_ptr->read(in, context, [&](std::istream& bytes) {
        frame.read(bytes, context, [](CBitReader& reader) {
            std::uint64_t value = 0;
            check(reader.remaining() == 3 && reader.readBits(value, 3, HIGH) == OK && value == 5,
                  "transformed frame lost meaningful extent");
        });
    });
}

// Deliberately refuse seeks; framing must also work on sequential transports.
class CSequentialBuffer final : public std::stringbuf {
public:
    explicit CSequentialBuffer(std::string bytes) : std::stringbuf(std::move(bytes)) {}
    pos_type seekoff(off_type, std::ios_base::seekdir, std::ios_base::openmode) override {
        return pos_type(off_type(-1));
    }
    pos_type seekpos(pos_type, std::ios_base::openmode) override {
        return pos_type(off_type(-1));
    }
};

void sequential_and_padding() {
    CContext context;
    const std::string payload(4100, 'z');
    const CBitLengthFrame frame(network_index32(), LSB, ONE);
    std::ostringstream out;
    frame.write(out, context, payload.size() * 8 + 1, [&](CBitWriter& writer) {
        check(writer.writeBytes(std::as_bytes(std::span(payload))) == OK &&
                  writer.writeBits(0, 1, HIGH) == OK,
              "large frame write");
    });
    out.put('!');
    const auto encoded = out.str();
    CSequentialBuffer buffer(encoded);
    std::istream in(&buffer);
    frame.read(in, context, [&](CBitReader& reader) {
        std::span<const std::byte> bytes;
        check(reader.peekBytes(payload.size(), bytes) == OK &&
                  std::equal(bytes.begin(), bytes.end(), std::as_bytes(std::span(payload)).begin()),
              "large frame bytes");
        std::uint64_t value = 99;
        check(reader.skipBits(payload.size() * 8) == OK && reader.readBits(value, 1, HIGH) == OK &&
                  value == 0,
              "large frame suffix");
    });
    check(in.get() == '!', "sequential reader consumed following byte");
    CSequentialBuffer skip_buffer(encoded);
    std::istream skip(&skip_buffer);
    frame.skip(skip, context);
    check(skip.get() == '!', "sequential skip consumed following byte");
    auto invalid = encoded;
    invalid[invalid.size() - 2] = 0;
    CSequentialBuffer invalid_buffer(invalid);
    std::istream invalid_in(&invalid_buffer);
    rejects([&] { frame.skip(invalid_in, context); }, "invalid one padding skipped");
    check(invalid_in.get() == '!', "padding validation crossed boundary");
}

void errors() {
    CContext context;
    context.limits().m_maxGraphBytes = 1;
    const CBitLengthFrame frame(varuint_index(), MSB, ZERO);
    rejects([] { (void)CBitLengthFrame({}, MSB, ZERO); }, "null prefix codec");
    rejects([] { (void)CBitLengthFrame(varuint_index(), static_cast<StreamBitOrder>(99), ZERO); },
            "invalid packing order");
    rejects([] { (void)CBitLengthFrame(varuint_index(), MSB, static_cast<StreamPaddingBit>(99)); },
            "invalid padding");
    std::ostringstream out;
    out << 'x';
    bool called_bool = false;
    auto callback = [&](CBitWriter&) { called_bool = true; };
    rejects([&] { frame.write(out, context, 9, callback); }, "over budget write");
    check(!called_bool, "over budget invoked writer");
    rejects(
        [&] {
            frame.write(out, context, 3, [](CBitWriter& writer) {
                check(writer.writeBits(5, 3, HIGH) == OK && writer.finish(ZERO) == OK,
                      "premature finalization");
            });
        },
        "premature cursor finalization accepted");
    rejects([&] { frame.write(out, context, 3, callback); }, "short payload");
    rejects(
        [&] {
            frame.write(out, context, 3, [](CBitWriter& writer) {
                check(writer.writeBits(5, 3, HIGH) == OK, "throwing payload");
                throw CLegacyException("callback failure");
            });
        },
        "callback exception swallowed");
    check(out.str() == "x", "failed payload published bytes");
    called_bool = false;
    auto read = [&](CBitReader&) { called_bool = true; };
    for (const auto& malformed :
         {std::string("\x09"), std::string("\x03"), std::string("\x03\xa1"), std::string("\x80")}) {
        std::istringstream in(malformed);
        rejects([&] { frame.read(in, context, read); }, "invalid frame accepted");
        std::istringstream skip(malformed);
        rejects([&] { frame.skip(skip, context); }, "invalid frame skipped");
    }
    check(!called_bool, "invalid frame invoked semantic reader");
    std::istringstream incomplete("\x03\xa0!");
    rejects([&] { frame.read(incomplete, context, read); }, "unconsumed bits accepted");
    check(called_bool && incomplete.get() == '!', "reader crossed frame boundary");
    std::istringstream failed("\x03\xa0!");
    rejects(
        [&] { frame.read(failed, context, [](CBitReader&) { throw CLegacyException("fail"); }); },
        "reader exception swallowed");
    check(failed.get() == '!', "failed reader crossed frame boundary");
    std::istringstream exact("\x08\xff!");
    frame.skip(exact, context);
    check(exact.get() == '!', "aligned skip extent");
    context.limits().m_maxGraphBytes = 0;
    std::ostringstream empty;
    frame.write(empty, context, 0, [](CBitWriter&) {});
    check(empty.str() == std::string(1, '\0'), "zero budget empty frame");
    std::istringstream empty_in(empty.str());
    frame.skip(empty_in, context);
}
void streaming_frames() {
    CContext context;
    context.limits().m_maxGraphBytes = 3;
    const CBitLengthFrame frame(decimal_index(), MSB, ZERO);
    const CBitUnsignedCodec tag(3, HIGH), suffix(5, HIGH);
    std::ostringstream out;
    frame.writeStreaming(out, context, 21, [&](CStreamBitWriter& writer) {
        check(tag.write(writer, 5) == OK && writer.alignToByte(ZERO) == OK, "streaming tag");
        write_aligned_payload(writer, 1, [](std::ostream& bytes) { bytes.put('Z'); });
        check(suffix.write(writer, 19) == OK, "streaming suffix");
    });
    frame.writeStreaming(out, context, 0, [](CStreamBitWriter&) {});
    out.put('!');
    check(out.str() == std::string("21;\xa0Z\x98"
                                   "0;!"),
          "streaming frame golden bytes");
    CSequentialBuffer buffer(out.str());
    std::istream in(&buffer);
    frame.readStreaming(in, context, [&](CStreamBitReader& reader) {
        std::uint64_t value = 0;
        check(tag.read(reader, value) == OK && value == 5 && reader.alignToByte(ZERO) == OK,
              "streaming tag read");
        read_aligned_payload(reader, 1, [](std::istream& bytes) {
            check(bytes.get() == 'Z', "streaming byte read");
        });
        check(suffix.read(reader, value) == OK && value == 19, "streaming suffix read");
    });
    frame.readStreaming(in, context, [](CStreamBitReader&) {});
    check(in.get() == '!', "streaming frame crossed boundary");
    for (const auto& malformed : {std::string("21;\xa0Z"), std::string("21;\xa0Z\x99!")}) {
        std::istringstream bad(malformed);
        rejects(
            [&] {
                frame.readStreaming(bad, context, [](CStreamBitReader& reader) {
                    // Even if the continuation ignores an I/O failure, the frame rejects it.
                    (void)reader.skipBits(21);
                });
            },
            "invalid streaming payload accepted");
    }
    std::istringstream incomplete("3;\xa0!");
    rejects([&] { frame.readStreaming(incomplete, context, [](CStreamBitReader&) {}); },
            "unconsumed streaming frame accepted");
    std::ostringstream short_out;
    rejects([&] { frame.writeStreaming(short_out, context, 3, [](CStreamBitWriter&) {}); },
            "short streaming write accepted");
    check(short_out.str() == "3;", "streaming write unexpectedly rolled back prefix");
    bool called = false;
    std::ostringstream too_large;
    rejects(
        [&] {
            frame.writeStreaming(too_large, context, 25, [&](CStreamBitWriter&) { called = true; });
        },
        "oversized streaming write accepted");
    check(!called && too_large.str().empty(), "oversized frame called writer or emitted prefix");
    std::istringstream too_large_input("25;!");
    rejects(
        [&] {
            frame.readStreaming(too_large_input, context,
                                [&](CStreamBitReader&) { called = true; });
        },
        "oversized streaming read accepted");
    check(!called && too_large_input.get() == '!', "oversized frame consumed payload");
    std::ostringstream failed_bytes;
    CStreamBitWriter writer(failed_bytes, 8, MSB);
    rejects([&] { write_aligned_payload(writer, 1, [](std::ostream&) {}); },
            "short bridge accepted");
    check(writer.position() == 0 && failed_bytes.str().empty(), "short bridge changed stream");
    std::istringstream failed_read("xy");
    CStreamBitReader reader(failed_read, 8, MSB);
    rejects([&] { read_aligned_payload(reader, 1, [](std::istream&) {}); },
            "unconsumed bridge accepted");
    check(reader.position() == 8 && failed_read.get() == 'y', "streaming bridge extent");
}
} // namespace

int main() {
    try {
        mixed_frames();
        streaming_frames();
        transformed_frame();
        sequential_and_padding();
        errors();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
