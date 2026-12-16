#include <lo6rs/stream/numeric.hpp>
#include <lo6rs/stream/framed_values.hpp>
#include <lo6rs/stream/base64.hpp>
#include <lo6rs/stream/values.hpp>
#include <lo6rs/formats/value_codecs.hpp>
#include <array>
#include <iostream>
#include <limits>

using namespace lo6rs::serialization;
namespace {
void check(bool condition, const char* message_cstr) {
    if (!condition)
        throw std::runtime_error(message_cstr);
}
template <class Action> void rejects(Action action, const char* message_cstr) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error(message_cstr);
}
constexpr auto OK = StreamBitError::NONE;
constexpr auto MSB = StreamBitOrder::MOST_SIGNIFICANT_FIRST;
constexpr auto LSB = StreamBitOrder::LEAST_SIGNIFICANT_FIRST;
constexpr auto HIGH = StreamValueBitOrder::MOST_SIGNIFICANT_FIRST;
constexpr auto LOW = StreamValueBitOrder::LEAST_SIGNIFICANT_FIRST;
constexpr auto LE = StreamByteOrder::LITTLE_ENDIAN_ORDER;
constexpr auto BE = StreamByteOrder::BIG_ENDIAN_ORDER;
constexpr auto SIGNED = StreamSignedness::SIGNED_VALUE;
constexpr auto UNSIGNED = StreamSignedness::UNSIGNED_VALUE;
void signed_bits() {
    for (unsigned width = 1; width <= 64; ++width) {
        const auto max = std::numeric_limits<std::int64_t>::max() >> (64 - width);
        const auto min = -max - 1;
        for (const auto packing : {MSB, LSB}) {
            for (const auto order : {HIGH, LOW}) {
                const CBitSignedCodec codec(width, order);
                for (unsigned offset = 0; offset < 8; ++offset) {
                    std::array<std::byte, 9> bytes{};
                    for (const auto value : {min, std::int64_t{-1}, std::int64_t{0}, max}) {
                        CBitWriter writer(bytes, offset + width, packing);
                        check(writer.writeBits(0, offset, HIGH) == OK &&
                                  codec.write(writer, value) == OK,
                              "signed bit write");
                        CBitReader reader(bytes, offset + width, packing);
                        std::int64_t result = 9;
                        check(reader.skipBits(offset) == OK && codec.read(reader, result) == OK &&
                                  result == value && reader.remaining() == 0,
                              "signed bit roundtrip");
                        CBitReader skipping(bytes, offset + width, packing);
                        check(skipping.skipBits(offset) == OK && codec.skip(skipping) == OK &&
                                  skipping.remaining() == 0,
                              "signed bit skip");
                    }
                    if (width != 64) {
                        CBitWriter writer(bytes, offset + width, packing);
                        const auto original = bytes;
                        check(codec.write(writer, max + 1) == StreamBitError::VALUE_OUT_OF_RANGE &&
                                  codec.write(writer, min - 1) ==
                                      StreamBitError::VALUE_OUT_OF_RANGE &&
                                  writer.position() == 0 && bytes == original,
                              "signed overflow atomicity");
                    }
                }
            }
        }
    }
    const CBitSignedCodec codec(3, HIGH);
    std::array<std::byte, 1> bytes{};
    CBitWriter writer(bytes, 3, MSB);
    check(codec.write(writer, -3) == OK && bytes[0] == std::byte{0xa0}, "signed golden bits");
    CBitReader short_reader(bytes, 2, MSB);
    std::int64_t result = 99;
    check(codec.read(short_reader, result) == StreamBitError::OUT_OF_BOUNDS && result == 99 &&
              short_reader.position() == 0,
          "failed signed read changed result");
    rejects([] { (void)CBitSignedCodec(0, HIGH); }, "zero width accepted");
    rejects([] { (void)CBitSignedCodec(65, HIGH); }, "large width accepted");
    rejects([] { (void)CBitSignedCodec(3, static_cast<StreamValueBitOrder>(-1)); },
            "bad order accepted");
}
void streaming_signed_and_boolean() {
    for (const auto packing : {MSB, LSB}) {
        for (const auto order : {HIGH, LOW}) {
            const CBitSignedCodec signed_codec(5, order);
            const CBitBooleanCodec bool_codec(3, order, 2, 5);
            std::ostringstream out;
            CStreamBitWriter writer(out, 11, packing);
            check(signed_codec.write(writer, 16) == StreamBitError::VALUE_OUT_OF_RANGE &&
                      writer.position() == 0,
                  "stream signed overflow");
            check(bool_codec.write(writer, true) == OK && signed_codec.write(writer, -13) == OK &&
                      bool_codec.write(writer, false) == OK &&
                      writer.finish(StreamPaddingBit::ZERO) == OK,
                  "mixed signed/Boolean write");
            std::array<std::byte, 2> expected{};
            CBitWriter memory(expected, 11, packing);
            check(bool_codec.write(memory, true) == OK && signed_codec.write(memory, -13) == OK &&
                      bool_codec.write(memory, false) == OK &&
                      memory.finish(StreamPaddingBit::ZERO) == OK &&
                      out.str() == std::string(reinterpret_cast<const char*>(expected.data()),
                                               expected.size()),
                  "stream numeric differs from memory");
            std::istringstream in(out.str());
            CStreamBitReader reader(in, 11, packing);
            bool flag = false;
            std::int64_t value = 0;
            check(bool_codec.read(reader, flag) == OK && flag &&
                      signed_codec.read(reader, value) == OK && value == -13 &&
                      bool_codec.read(reader, flag) == OK && !flag &&
                      reader.verifyFinalPadding(StreamPaddingBit::ZERO) == OK,
                  "stream numeric read");
            std::istringstream skipping(out.str());
            CStreamBitReader skip(skipping, 11, packing);
            check(bool_codec.skip(skip) == OK && signed_codec.skip(skip) == OK &&
                      bool_codec.skip(skip) == OK && skip.remaining() == 0,
                  "stream numeric skip");
        }
    }
    const CBitBooleanCodec codec(3, HIGH, 2, 5);
    check(codec.boundaryContract().m_kind == StreamBoundaryKind::FIXED_BITS &&
              codec.representation() == StreamRepresentation::BINARY_ONLY,
          "Boolean contract");
    std::array bytes{std::byte{0x60}}; // encoded 3 is neither false (2) nor true (5).
    CBitReader memory(bytes, 3, MSB);
    bool flag = true;
    check(codec.read(memory, flag) == StreamBitError::VALUE_OUT_OF_RANGE && flag,
          "invalid Boolean changed output");
    std::istringstream in(std::string("\x60!", 2));
    CStreamBitReader stream(in, 3, MSB);
    check(codec.read(stream, flag) == StreamBitError::VALUE_OUT_OF_RANGE && flag &&
              stream.position() == 3 && in.get() == '!',
          "invalid stream Boolean extent");
    rejects([] { (void)CBitBooleanCodec(3, HIGH, 2, 2); }, "identical Boolean patterns");
    rejects([] { (void)CBitBooleanCodec(3, HIGH, 0, 8); }, "oversized Boolean pattern");
    rejects([] { (void)CBitBooleanCodec(0, HIGH, 0, 1); }, "zero-width Boolean");
    const CBitBooleanCodec wide(64, HIGH, 0, UINT64_MAX);
    std::ostringstream wide_out;
    CStreamBitWriter wide_writer(wide_out, 64, MSB);
    check(wide.write(wide_writer, true) == OK && wide_writer.finish(StreamPaddingBit::ZERO) == OK &&
              wide_out.str() == std::string(8, static_cast<char>(0xff)),
          "64-bit Boolean pattern");
}
template <class T, class U> void bit_floating_roundtrip(U bits) {
    const auto value = std::bit_cast<T>(bits);
    constexpr unsigned WIDTH = sizeof(T) * 8;
    for (const auto packing : {MSB, LSB}) {
        for (const auto order : {HIGH, LOW}) {
            const CBitFloatingCodec<T> codec(order);
            check(codec.boundaryContract().m_fixedBits == WIDTH &&
                      codec.representation() == StreamRepresentation::BINARY_ONLY,
                  "bit floating contract");
            for (unsigned offset = 0; offset < 8; ++offset) {
                const auto extent = offset + WIDTH + 1;
                std::array<std::byte, 9> bytes{};
                CBitWriter memory(bytes, extent, packing);
                check(memory.writeBits(0, offset, HIGH) == OK && codec.write(memory, value) == OK &&
                          memory.writeBits(1, 1, HIGH) == OK &&
                          memory.finish(StreamPaddingBit::ZERO) == OK,
                      "memory bit floating write");
                CBitReader memory_reader(bytes, extent, packing);
                T decoded{};
                std::uint64_t suffix = 0;
                check(memory_reader.skipBits(offset) == OK &&
                          codec.read(memory_reader, decoded) == OK &&
                          std::bit_cast<U>(decoded) == bits &&
                          memory_reader.readBits(suffix, 1, HIGH) == OK && suffix == 1 &&
                          memory_reader.verifyFinalPadding(StreamPaddingBit::ZERO) == OK,
                      "memory bit floating read");
                CBitReader skipping(bytes, extent, packing);
                check(skipping.skipBits(offset) == OK && codec.skip(skipping) == OK &&
                          skipping.remaining() == 1,
                      "memory bit floating skip");
                std::ostringstream out;
                CStreamBitWriter writer(out, extent, packing);
                check(writer.writeBits(0, offset, HIGH) == OK && codec.write(writer, value) == OK &&
                          writer.writeBits(1, 1, HIGH) == OK &&
                          writer.finish(StreamPaddingBit::ZERO) == OK &&
                          out.str() == std::string(reinterpret_cast<const char*>(bytes.data()),
                                                   (extent + 7) / 8),
                      "stream bit floating differs from memory");
                std::istringstream in(out.str() + "!");
                CStreamBitReader reader(in, extent, packing);
                decoded = T{};
                check(reader.skipBits(offset) == OK && codec.read(reader, decoded) == OK &&
                          std::bit_cast<U>(decoded) == bits &&
                          reader.readBits(suffix, 1, HIGH) == OK && suffix == 1 &&
                          reader.verifyFinalPadding(StreamPaddingBit::ZERO) == OK &&
                          in.get() == '!',
                      "stream bit floating read");
                std::istringstream skip_input(out.str() + "!");
                CStreamBitReader skip_reader(skip_input, extent, packing);
                check(skip_reader.skipBits(offset) == OK && codec.skip(skip_reader) == OK &&
                          skip_reader.remaining() == 1,
                      "stream bit floating skip");
            }
        }
    }
}
void bit_floating() {
    for (const auto bits : {UINT32_C(0), UINT32_C(1), UINT32_C(0x80000000), UINT32_C(0x7f800000),
                            UINT32_C(0x7fc01234)})
        bit_floating_roundtrip<float>(bits);
    for (const auto bits : {UINT64_C(0), UINT64_C(1), UINT64_C(0x8000000000000000),
                            UINT64_C(0x7ff0000000000000), UINT64_C(0x7ff8123456789abc)})
        bit_floating_roundtrip<double>(bits);
    const CBitFloatingCodec<float> codec(HIGH);
    std::array<std::byte, 4> bytes{};
    CBitWriter writer(bytes, 32, MSB);
    check(codec.write(writer, 1.0f) == OK &&
              bytes == std::array{std::byte{0x3f}, std::byte{0x80}, std::byte{0}, std::byte{0}},
          "bit floating golden bytes");
    CBitWriter short_writer(bytes, 31, MSB);
    const auto original = bytes;
    check(codec.write(short_writer, -0.0f) == StreamBitError::OUT_OF_BOUNDS &&
              short_writer.position() == 0 && bytes == original,
          "short bit floating write");
    CBitReader short_reader(bytes, 31, MSB);
    float result = 2.0f;
    check(codec.read(short_reader, result) == StreamBitError::OUT_OF_BOUNDS &&
              short_reader.position() == 0 && result == 2.0f,
          "short bit floating read");
    std::istringstream truncated(std::string("\x3f\x80", 2));
    CStreamBitReader stream_reader(truncated, 32, MSB);
    check(codec.read(stream_reader, result) == StreamBitError::IO_FAILURE && result == 2.0f &&
              codec.read(stream_reader, result) == StreamBitError::IO_FAILURE,
          "truncated bit floating read is terminal");
    rejects([] { (void)CBitFloatingCodec<float>(static_cast<StreamValueBitOrder>(-1)); },
            "invalid bit floating order");
    // The same shared cursor contains bit fields, floating bits, explicit
    // padding, an ordinary byte codec and another bit field.
    std::ostringstream out;
    CStreamBitWriter mixed(out, 51, MSB);
    check(mixed.writeBits(5, 3, HIGH) == OK && codec.write(mixed, 1.0f) == OK &&
              mixed.alignToByte(StreamPaddingBit::ZERO) == OK,
          "mixed floating prefix");
    write_aligned_payload(mixed, 1, [](std::ostream& payload) { payload.put('Z'); });
    check(mixed.writeBits(3, 3, HIGH) == OK && mixed.finish(StreamPaddingBit::ZERO) == OK,
          "mixed floating suffix");
    std::istringstream in(out.str() + "!");
    CStreamBitReader mixed_reader(in, 51, MSB);
    std::uint64_t tag = 0;
    check(mixed_reader.readBits(tag, 3, HIGH) == OK && tag == 5 &&
              codec.read(mixed_reader, result) == OK && result == 1.0f &&
              mixed_reader.alignToByte(StreamPaddingBit::ZERO) == OK,
          "mixed floating read prefix");
    read_aligned_payload(mixed_reader, 1, [](std::istream& payload) {
        check(payload.get() == 'Z', "mixed byte payload");
    });
    check(mixed_reader.readBits(tag, 3, HIGH) == OK && tag == 3 &&
              mixed_reader.verifyFinalPadding(StreamPaddingBit::ZERO) == OK && in.get() == '!',
          "mixed floating read suffix");
}
void fixed_bytes() {
    for (unsigned width = 1; width <= 8; ++width) {
        const auto mask = UINT64_MAX >> (64 - width * 8);
        const auto signed_max = mask >> 1;
        for (const auto order : {LE, BE}) {
            const auto codec_ptr = fixed_width_integer(width, order);
            check(codec_ptr->boundaryContract().m_fixedBytes == width, "fixed byte contract");
            for (const auto sign : {SIGNED, UNSIGNED}) {
                for (const auto value : {UINT64_C(0), sign == SIGNED ? UINT64_MAX : mask,
                                         signed_max, sign == SIGNED ? ~signed_max : mask}) {
                    std::ostringstream out;
                    codec_ptr->write(out, value, {8, sign});
                    check(out.str().size() == width, "physical extent");
                    std::istringstream in(out.str() + "!");
                    check(codec_ptr->read(in, {8, sign}) == value && in.get() == '!',
                          "byte roundtrip");
                }
            }
            std::ostringstream out;
            codec_ptr->write(out, 0xff, {1, SIGNED});
            check(out.str() == std::string(width, '\xff'), "sign extension on write");
            std::istringstream in(out.str());
            check(codec_ptr->read(in, {1, SIGNED}) == 0xff, "narrow signed read");
        }
    }
    const auto be_ptr = fixed_width_integer(3, BE);
    const auto le_ptr = fixed_width_integer(3, LE);
    std::ostringstream out;
    be_ptr->write(out, 0x123456, {4, UNSIGNED});
    le_ptr->write(out, 0x123456, {4, UNSIGNED});
    check(out.str() == "\x12\x34\x56\x56\x34\x12", "24-bit golden bytes");
    std::ostringstream bad;
    rejects([&] { be_ptr->write(bad, 0x1000000, {4, UNSIGNED}); }, "unsigned overflow");
    rejects([&] { be_ptr->write(bad, 0x800000, {4, SIGNED}); }, "signed positive overflow");
    rejects([&] { be_ptr->write(bad, 0xff7fffff, {4, SIGNED}); }, "signed negative overflow");
    rejects([&] { be_ptr->write(bad, 0x100, {1, SIGNED}); }, "native bits overflow");
    rejects([&] { be_ptr->write(bad, 0, {3, SIGNED}); }, "invalid native width");
    check(bad.str().empty(), "invalid writes published bytes");
    std::istringstream unsigned_overflow(std::string("\x01\x00\x00!", 4));
    rejects([&] { (void)be_ptr->read(unsigned_overflow, {2, UNSIGNED}); }, "read overflow");
    check(unsigned_overflow.get() == '!', "read crossed boundary");
    std::istringstream signed_overflow(std::string("\x00\x80\x00", 3));
    rejects([&] { (void)be_ptr->read(signed_overflow, {2, SIGNED}); }, "signed read overflow");
    std::istringstream truncated("\x12\x34");
    rejects([&] { (void)be_ptr->read(truncated, {4, UNSIGNED}); }, "truncated read");
    rejects([] { (void)fixed_width_integer(0, BE); }, "zero bytes accepted");
    rejects([] { (void)fixed_width_integer(9, BE); }, "large bytes accepted");
    rejects([] { (void)fixed_width_integer(3, static_cast<StreamByteOrder>(-1)); },
            "bad byte order");
    const auto framed_ptr = framed_integer(be_ptr, base64_field(quoted_field()));
    std::ostringstream framed;
    framed_ptr->write(framed, 0x123456, {4, UNSIGNED});
    check(framed.str() == "\"EjRW\"", "framed 24-bit integer");
    std::istringstream framed_input(framed.str());
    check(framed_ptr->read(framed_input, {4, UNSIGNED}) == 0x123456, "framed read");
}
void boolean_patterns() {
    auto configuration = CStreamValueConfiguration::wire();
    configuration.m_pBooleans = integer_boolean(fixed_width_integer(2, BE), 2, 0x1234, 0xabcd);
    const CCompiledStreamValues values(configuration, StreamDocumentKind::BINARY,
                                       StreamPoolAvailability::ABSENT);
    const CStreamValueSession session(values);
    CContext context;
    lo6rs::serialization::detail::context_execution(context).m_pStreamValues = &session;
    std::ostringstream out;
    CCodec<bool, CWire>::write(out, false, context);
    CCodec<bool, CWire>::write(out, true, context);
    CCodec<int, CWire>::write(out, -1, context);
    check(out.str() == std::string("\x12\x34\xab\xcd\x01", 5), "Boolean golden bytes");
    std::istringstream in(out.str() + "!");
    check(!CCodec<bool, CWire>::read(in, context) && CCodec<bool, CWire>::read(in, context) &&
              CCodec<int, CWire>::read(in, context) == -1 && in.get() == '!',
          "Boolean patterns or ordinary integer changed");
    std::istringstream invalid(std::string("\x00\x00!", 3));
    rejects([&] { (void)CCodec<bool, CWire>::read(invalid, context); }, "unknown Boolean pattern");
    check(invalid.get() == '!', "Boolean rejection crossed boundary");
    std::istringstream truncated("\x12");
    rejects([&] { (void)CCodec<bool, CWire>::read(truncated, context); }, "truncated Boolean");
    rejects([] { (void)integer_boolean(nullptr, 1, 0, 1); }, "missing Boolean integer");
    rejects([] { (void)integer_boolean(decimal_integer(), 1, 5, 5); },
            "duplicate Boolean patterns");
    rejects([] { (void)integer_boolean(decimal_integer(), 1, 256, 0); }, "Boolean overflow");
    rejects([] { (void)integer_boolean(decimal_integer(), 3, 0, 1); }, "invalid Boolean width");
    configuration.m_pBooleans = integer_boolean(decimal_integer(), 1, 7, 9);
    rejects(
        [&] {
            (void)CCompiledStreamValues(configuration, StreamDocumentKind::BINARY,
                                        StreamPoolAvailability::ABSENT);
        },
        "unseparated Boolean token in Binary");
    configuration = CStreamValueConfiguration::text();
    configuration.m_pBooleans = integer_boolean(decimal_integer(), 1, 7, 9);
    const CCompiledStreamValues text(configuration, StreamDocumentKind::TEXT,
                                     StreamPoolAvailability::ABSENT);
    const CStreamValueSession text_session(text);
    lo6rs::serialization::detail::context_execution(context).m_pStreamValues = &text_session;
    std::ostringstream text_out;
    CCodec<bool, CText>::write(text_out, false, context);
    text_out << ' ';
    CCodec<bool, CText>::write(text_out, true, context);
    check(text_out.str() == "7 9", "decimal Boolean spelling");
    std::istringstream text_input(text_out.str());
    check(!CCodec<bool, CText>::read(text_input, context) &&
              CCodec<bool, CText>::read(text_input, context),
          "decimal Boolean read");
    configuration.m_pBooleans.reset();
    const CCompiledStreamValues native(configuration, StreamDocumentKind::TEXT,
                                       StreamPoolAvailability::ABSENT);
    const CStreamValueSession native_session(native);
    lo6rs::serialization::detail::context_execution(context).m_pStreamValues = &native_session;
    std::ostringstream native_out, legacy_out;
    CCodec<bool, CText>::write(native_out, true, context);
    CCodec<bool, CText>::write(legacy_out, true, {});
    check(native_out.str() == legacy_out.str(), "native Boolean default changed");
}
void session_result_contracts() {
    auto config = CStreamValueConfiguration::wire();
    config.m_pFloatingBits = little_endian_integer();
    config.m_pBooleans = integer_boolean(little_endian_integer(), 1, 7, 9);
    const CCompiledStreamValues values(config, StreamDocumentKind::BINARY,
                                       StreamPoolAvailability::ABSENT);
    const CStreamValueSession session(values);
    const CStreamValueAccess& access = session;
    lo6rs::CCallStackDebugContext context;
    lo6rs::CCallStackDebugContext::CFrame frame(context, {"outer operation"});
    std::ostringstream out;
    auto written = access.writeIntegerImpl(out, 0xffff, {2, SIGNED}, context);
    check(written.hasValue() && out.str() == std::string("\1", 1), "result integer representation");
    const auto bool_written = access.writeBooleanImpl(out, false, context);
    check(bool_written.hasValue() && bool_written.value(), "configured Boolean not handled");
    const auto float_written = access.writeFloatingBitsImpl(out, UINT32_C(0x80000000), 4, context);
    check(float_written.hasValue() && float_written.value(), "configured float not handled");
    std::istringstream in(out.str() + "!");
    auto integer = access.readIntegerImpl(in, {2, SIGNED}, context);
    check(integer.hasValue() && integer.value() == 0xffff, "result integer read");
    auto boolean = access.readBooleanImpl(in, context);
    check(boolean.hasValue() && boolean.value() == std::optional<bool>{false},
          "result Boolean read");
    auto floating = access.readFloatingBitsImpl(in, 4, context);
    check(floating.hasValue() && floating.value() == UINT32_C(0x80000000) && in.peek() == '!',
          "result float read");
    std::istringstream truncated("\x80");
    const auto failed = access.readIntegerImpl(truncated, {4, UNSIGNED}, context);
    check(failed.encounteredError() &&
              failed.describeError().find("outer operation") != std::string::npos &&
              failed.describeError().find("configured integer") != std::string::npos,
          "session lost diagnostic context");
    const auto before = out.str();
    check(access.writeFloatingBitsImpl(out, UINT64_MAX, 4, context).encounteredError() &&
              out.str() == before,
          "invalid configured float emitted output");
    CContext scalar_context;
    lo6rs::serialization::detail::context_execution(scalar_context).m_pStreamValues = &session;
    auto field = scalar_context.atField({nullptr, nullptr, nullptr, "configured scalar", 0});
    std::ostringstream scalar_out;
    check(CCodec<std::int16_t, CBinary>::tryWrite(scalar_out, -1, field).hasValue(),
          "scalar override write");
    check(CCodec<bool, CBinary>::tryWrite(scalar_out, false, field).hasValue(),
          "Boolean override write");
    check(CCodec<float, CBinary>::tryWrite(scalar_out, -0.0f, field).hasValue(),
          "float override write");
    check(scalar_out.str() == out.str(), "scalar dispatch changed representation");
    std::istringstream scalar_in(scalar_out.str());
    const auto scalar_integer = CCodec<std::int16_t, CBinary>::tryRead(scalar_in, field);
    const auto scalar_boolean = CCodec<bool, CBinary>::tryRead(scalar_in, field);
    const auto scalar_float = CCodec<float, CBinary>::tryRead(scalar_in, field);
    check(scalar_integer.hasValue() && scalar_integer.value() == -1 && scalar_boolean.hasValue() &&
              !scalar_boolean.value() && scalar_float.hasValue() &&
              std::bit_cast<std::uint32_t>(scalar_float.value()) == UINT32_C(0x80000000),
          "scalar override read");
    std::istringstream scalar_bad("\x80");
    const auto scalar_failed = CCodec<int, CBinary>::tryRead(scalar_bad, field);
    check(scalar_failed.encounteredError() &&
              scalar_failed.describeError().find("configured scalar") != std::string::npos &&
              scalar_failed.describeError().find("configured integer") != std::string::npos,
          "scalar lost child diagnostics");
    config.m_pBooleans.reset();
    config.m_pFloatingBits.reset();
    const CCompiledStreamValues native(config, StreamDocumentKind::BINARY,
                                       StreamPoolAvailability::ABSENT);
    const CStreamValueSession native_session(native);
    const auto unhandled = native_session.readBooleanImpl(in, context);
    const auto unhandled_float = native_session.readFloatingBitsImpl(in, 4, context);
    check(unhandled.hasValue() && !unhandled.value() && unhandled_float.hasValue() &&
              !unhandled_float.value() && in.peek() == '!',
          "absent override must not consume input");
}
void floating_bits() {
    auto configuration = CStreamValueConfiguration::wire();
    configuration.m_pFloatingBits = fixed_width_integer(8, BE);
    const CCompiledStreamValues values(configuration, StreamDocumentKind::BINARY,
                                       StreamPoolAvailability::ABSENT);
    const CStreamValueSession session(values);
    CContext context;
    lo6rs::serialization::detail::context_execution(context).m_pStreamValues = &session;
    std::ostringstream out;
    CCodec<float, CWire>::write(out, -0.0f, context);
    CCodec<double, CWire>::write(out, 1.0, context);
    CCodec<int, CWire>::write(out, -1, context);
    check(out.str() == std::string("\x00\x00\x00\x00\x80\x00\x00\x00"
                                   "\x3f\xf0\x00\x00\x00\x00\x00\x00\x01",
                                   17),
          "floating golden bytes and independent signed integer encoding");
    std::istringstream in(out.str() + "!");
    check(std::bit_cast<std::uint32_t>(CCodec<float, CWire>::read(in, context)) ==
                  UINT32_C(0x80000000) &&
              CCodec<double, CWire>::read(in, context) == 1.0 &&
              CCodec<int, CWire>::read(in, context) == -1 && in.get() == '!',
          "floating golden read and sentinel");
    // Low-level exact representation is separate from descriptor validation.
    for (const auto bits : {UINT32_C(0), UINT32_C(1), UINT32_C(0x80000000), UINT32_C(0x7f800000),
                            UINT32_C(0x7fc01234), UINT32_MAX}) {
        std::stringstream raw;
        CCodec<float, CWire>::write(raw, std::bit_cast<float>(bits), context);
        check(std::bit_cast<std::uint32_t>(CCodec<float, CWire>::read(raw, context)) == bits,
              "binary32 bit pattern changed");
    }
    for (const auto bits : {UINT64_C(0), UINT64_C(1), UINT64_C(0x8000000000000000),
                            UINT64_C(0x7ff0000000000000), UINT64_C(0x7ff8123456789abc)}) {
        std::stringstream raw;
        CCodec<double, CWire>::write(raw, std::bit_cast<double>(bits), context);
        check(std::bit_cast<std::uint64_t>(CCodec<double, CWire>::read(raw, context)) == bits,
              "binary64 bit pattern changed");
    }
    std::istringstream truncated(std::string(7, '\0'));
    rejects([&] { (void)CCodec<double, CWire>::read(truncated, context); }, "truncated float");
    std::istringstream overflow(std::string("\x00\x00\x00\x01\x00\x00\x00\x00!", 9));
    rejects([&] { (void)CCodec<float, CWire>::read(overflow, context); }, "float bit overflow");
    check(overflow.get() == '!', "float overflow crossed extent");
    std::ostringstream bad;
    rejects([&] { (void)session.writeFloatingBits(bad, 0, 2); }, "invalid float width");
    rejects([&] { (void)session.writeFloatingBits(bad, UINT64_MAX, 4); }, "float width overflow");
    check(bad.str().empty(), "invalid float emitted bytes");
    configuration.m_pFloatingBits = fixed_width_integer(3, BE);
    const CCompiledStreamValues narrow(configuration, StreamDocumentKind::BINARY,
                                       StreamPoolAvailability::ABSENT);
    const CStreamValueSession narrow_session(narrow);
    lo6rs::serialization::detail::context_execution(context).m_pStreamValues = &narrow_session;
    rejects([&] { CCodec<float, CWire>::write(bad, 1.0f, context); }, "float narrowing");
    check(bad.str().empty(), "narrowing emitted bytes");
    configuration.m_pFloatingBits.reset();
    configuration.m_pIntegers = fixed_width_integer(1, BE);
    const CCompiledStreamValues native(configuration, StreamDocumentKind::BINARY,
                                       StreamPoolAvailability::ABSENT);
    const CStreamValueSession native_session(native);
    lo6rs::serialization::detail::context_execution(context).m_pStreamValues = &native_session;
    CCodec<float, CWire>::write(bad, 1.0f, context);
    check(bad.str() == std::string("\x00\x00\x80\x3f", 4), "native floating default changed");
    std::istringstream native_input(bad.str());
    check(CCodec<float, CWire>::read(native_input, context) == 1.0f, "native float fallback");
    configuration.m_pFloatingBits = decimal_integer();
    rejects(
        [&] {
            (void)CCompiledStreamValues(configuration, StreamDocumentKind::BINARY,
                                        StreamPoolAvailability::ABSENT);
        },
        "unseparated floating tokens in Binary");
}
} // namespace
int main() {
    try {
        signed_bits();
        streaming_signed_and_boolean();
        bit_floating();
        fixed_bytes();
        floating_bits();
        session_result_contracts();
        boolean_patterns();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
