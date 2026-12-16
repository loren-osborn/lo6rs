#include <lo6rs/stream/booleans.hpp>
#include <lo6rs/stream/integers.hpp>
#include <lo6rs/stream/unicode_index.hpp>
#include <lo6rs/formats/binary_scalar.hpp>
#include <lo6rs/stream/integer_values.hpp>
#include <lo6rs/stream/indices.hpp>
#include <lo6rs/formats/identity.hpp>
#include <lo6rs/formats/text_names.hpp>
#include <lo6rs/formats/string_read.hpp>
#include <lo6rs/formats/primitive_write.hpp>
#include <lo6rs/formats/text_scalar_read.hpp>
#include <lo6rs/formats/text_write.hpp>
#include <lo6rs/formats/primitive_read.hpp>
#include <lo6rs/binary/version_resolution.hpp>
#include <bit>
#include <cstdlib>
#include <limits>
#include <iostream>
#include <memory>
#include <memory_resource>
#include <optional>
#include <string>
#include <string_view>
#include <sstream>
#include <type_traits>

using namespace lo6rs;
using namespace lo6rs::serialization;

namespace lo6rs::serialization {
template <class S>
concept HasThrowingBinaryScalarRead = requires(S& stream) { readBinaryScalar<int>(stream); };
template <class S>
concept HasThrowingWireScalarRead = requires(S& stream) { readWireScalar<int>(stream); };
template <class S>
concept HasThrowingBinaryScalarWrite = requires(S& stream) { writeBinaryScalar(stream, 1); };
template <class S>
concept HasThrowingWireScalarWrite = requires(S& stream) { writeWireScalar(stream, 1); };
template <class S>
concept HasThrowingAddressIdentity = requires(S id) { parseAddressIdentity32(id); };
template <class S>
concept HasThrowingVersionAuthorization =
    requires(S evidence) { authorizeBinaryVersion(evidence); };
static_assert(std::derived_from<lo6rs::CError, lo6rs::CObject>);
static_assert(std::derived_from<lo6rs::CErrorContext, lo6rs::CObject>);
static_assert(HasThrowingBinaryScalarRead<std::istream> == bool(LO6RS_ENABLE_EXCEPTIONS));
static_assert(HasThrowingWireScalarRead<std::istream> == bool(LO6RS_ENABLE_EXCEPTIONS));
static_assert(HasThrowingBinaryScalarWrite<std::ostream> == bool(LO6RS_ENABLE_EXCEPTIONS));
static_assert(HasThrowingWireScalarWrite<std::ostream> == bool(LO6RS_ENABLE_EXCEPTIONS));
static_assert(HasThrowingAddressIdentity<std::string_view> == bool(LO6RS_ENABLE_EXCEPTIONS));
static_assert(HasThrowingVersionAuthorization<CBinaryVersionMismatch> ==
              bool(LO6RS_ENABLE_EXCEPTIONS));
template <class S>
concept HasThrowingByteRead = requires(S& stream) { readByte(stream); };
template <class S>
concept HasThrowingStringRead = requires(S& stream) { readWireString(stream, 5); };
template <class S>
concept HasThrowingByteWrite = requires(S& stream) { writeByte(stream, 'x'); };
template <class S>
concept HasThrowingTextNumberRead = requires(S& stream) { readTextNumber<int>(stream); };
template <class S>
concept HasThrowingTextBooleanRead = requires(S& stream) { readTextBoolean(stream); };
template <class S>
concept HasThrowingTextNumberWrite = requires(S& stream) { writeTextNumber(stream, 1); };
template <class S>
concept HasThrowingTextBooleanWrite = requires(S& stream) { writeTextBoolean(stream, true); };
static_assert(HasThrowingTextNumberRead<std::istream> == bool(LO6RS_ENABLE_EXCEPTIONS));
static_assert(HasThrowingTextBooleanRead<std::istream> == bool(LO6RS_ENABLE_EXCEPTIONS));
static_assert(HasThrowingTextNumberWrite<std::ostream> == bool(LO6RS_ENABLE_EXCEPTIONS));
static_assert(HasThrowingTextBooleanWrite<std::ostream> == bool(LO6RS_ENABLE_EXCEPTIONS));
template <class S>
concept HasThrowingQuotedRead = requires(S& stream) { readQuotedString(stream, 5); };
template <class S>
concept HasThrowingQuotedWrite = requires(S& stream) { writeQuotedString(stream, "a"); };
template <class S>
concept HasThrowingNameRead = requires(S& stream) { readRequiredTextName(stream, 5); };
template <class S>
concept HasThrowingOptionalNameRead = requires(S& stream) { readOptionalTextName(stream, 5); };
template <class S>
concept HasThrowingNameWrite = requires(S& stream) { writeTextName(stream, "a", 5); };
static_assert(HasThrowingQuotedRead<std::istream> == bool(LO6RS_ENABLE_EXCEPTIONS));
static_assert(HasThrowingQuotedWrite<std::ostream> == bool(LO6RS_ENABLE_EXCEPTIONS));
static_assert(HasThrowingNameRead<std::istream> == bool(LO6RS_ENABLE_EXCEPTIONS));
static_assert(HasThrowingOptionalNameRead<std::istream> == bool(LO6RS_ENABLE_EXCEPTIONS));
static_assert(HasThrowingNameWrite<std::ostream> == bool(LO6RS_ENABLE_EXCEPTIONS));
template <class S>
concept HasThrowingFixedWidthRead = requires(S& stream) {
    readFixedWidthInteger(stream, CStreamIntegerShape{1, StreamSignedness::UNSIGNED_VALUE}, 1,
                          StreamByteOrder::LITTLE_ENDIAN_ORDER);
};
template <class S>
concept HasThrowingBase128Read = requires(S& stream) {
    readBase128Integer(stream, CStreamIntegerShape{1, StreamSignedness::UNSIGNED_VALUE},
                       StreamByteOrder::LITTLE_ENDIAN_ORDER);
};
template <class S>
concept HasThrowingFixedWidthWrite = requires(S& stream) {
    writeFixedWidthInteger(stream, 0, CStreamIntegerShape{1, StreamSignedness::UNSIGNED_VALUE}, 1,
                           StreamByteOrder::LITTLE_ENDIAN_ORDER);
};
template <class S>
concept HasThrowingBase128Write = requires(S& stream) {
    writeBase128Integer(stream, 0, CStreamIntegerShape{1, StreamSignedness::UNSIGNED_VALUE},
                        StreamByteOrder::LITTLE_ENDIAN_ORDER);
};
static_assert(HasThrowingFixedWidthRead<std::istream> == bool(LO6RS_ENABLE_EXCEPTIONS));
static_assert(HasThrowingBase128Read<std::istream> == bool(LO6RS_ENABLE_EXCEPTIONS));
static_assert(HasThrowingFixedWidthWrite<std::ostream> == bool(LO6RS_ENABLE_EXCEPTIONS));
static_assert(HasThrowingBase128Write<std::ostream> == bool(LO6RS_ENABLE_EXCEPTIONS));
static_assert(HasThrowingByteRead<std::istream> == bool(LO6RS_ENABLE_EXCEPTIONS));
static_assert(HasThrowingStringRead<std::istream> == bool(LO6RS_ENABLE_EXCEPTIONS));
static_assert(HasThrowingByteWrite<std::ostream> == bool(LO6RS_ENABLE_EXCEPTIONS));
} // namespace lo6rs::serialization

#ifdef LO6RS_TEST_DISABLED_RESULT_FEATURES
static_assert(!LO6RS_HAS_RTTI);
static_assert(!LO6RS_HAS_EXCEPTIONS);
static_assert(!LO6RS_ENABLE_EXCEPTIONS);
#endif
static_assert(std::is_same_v<lo6rs::CError, serialization::CError>);
static_assert(!std::derived_from<CError, std::exception>);
#if LO6RS_HAS_EXCEPTIONS
static_assert(std::derived_from<CLegacyException, std::runtime_error>);
static_assert(!std::derived_from<CLegacyException, CError>);
#endif
static_assert(std::is_same_v<CResult<int>, CValueOrError<int>>);
static_assert(std::is_copy_constructible_v<CValueOrError<int>>);
static_assert(!std::is_copy_assignable_v<CValueOrError<int>>);
static_assert(std::is_nothrow_move_constructible_v<CValueOrError<int>>);
static_assert(!std::is_move_assignable_v<CValueOrError<int>>);

namespace {
void check(bool condition_bool, const char* message_ptr) {
    if (!condition_bool) {
        std::cerr << message_ptr << '\n';
        std::abort();
    }
}
template <class T> void value(const CResult<T>& result, T expected) {
    check(!result.encounteredError() && result.value() == expected, "incorrect successful result");
}
template <class T> void error(const CResult<T>& result, ErrorCode code) {
    const auto* error_ptr = result.getError();
    check(error_ptr && error_ptr->code() == code && error_ptr->what()[0],
          "incorrect structured failure");
}
void virtual_boolean_results() {
    auto created = tryCreateIntegerBoolean(little_endian_integer(), 2, 0x1234, 0xabcd);
    check(created.hasValue(), "valid Boolean codec rejected");
    const auto& codec = *created.value();
    std::ostringstream out;
    check(codec.tryWrite(out, false).hasValue() && codec.tryWrite(out, true).hasValue() &&
              out.str() == std::string("\x34\x12\xcd\xab", 4),
          "Boolean representation changed");
    std::istringstream in(out.str() + "!");
    value(codec.tryRead(in), false);
    value(codec.tryRead(in), true);
    check(in.peek() == '!', "Boolean crossed boundary");
    std::istringstream bad(std::string("\0\0!", 3));
    error(codec.tryRead(bad), ErrorCode::INVALID_BOOLEAN);
    check(bad.peek() == '!', "invalid Boolean crossed boundary");
    std::istringstream truncated("\x34");
    error(codec.tryRead(truncated), ErrorCode::UNEXPECTED_END_OF_INPUT);
    check(tryCreateIntegerBoolean(nullptr, 1, 0, 1).encounteredError(), "null Boolean codec");
    check(tryCreateIntegerBoolean(little_endian_integer(), 1, 1, 1).encounteredError(),
          "duplicate Boolean patterns");
    check(tryCreateIntegerBoolean(little_endian_integer(), 1, 0, 256).encounteredError(),
          "oversized Boolean pattern");
    check(tryCreateIntegerBoolean(little_endian_integer(), 3, 0, 1).encounteredError(),
          "invalid Boolean width");
}
void virtual_integer_results() {
    const auto codecs = {little_endian_integer(), zigzag_integer(), decimal_integer(),
                         delimited_decimal_integer()};
    for (const auto& codec_ptr : codecs) {
        for (unsigned bytes : {1u, 2u, 4u, 8u}) {
            const auto max = UINT64_MAX >> (64 - 8 * bytes);
            for (auto sign : {StreamSignedness::SIGNED_VALUE, StreamSignedness::UNSIGNED_VALUE}) {
                const CStreamIntegerShape shape{bytes, sign};
                for (std::uint64_t bits : {UINT64_C(0), UINT64_C(1), max / 2, max / 2 + 1, max}) {
                    std::ostringstream out;
                    check(codec_ptr->tryWrite(out, bits, shape).hasValue(),
                          "virtual integer write");
                    std::istringstream in(out.str() + " ");
                    value(codec_ptr->tryRead(in, shape), bits);
                    check(in.peek() == ' ', "virtual integer consumed next value");
                    if (codec_ptr != decimal_integer()) {
                        const auto encoded = out.str();
                        for (std::size_t i = 0; i < encoded.size(); ++i) {
                            std::istringstream truncated(encoded.substr(0, i));
                            check(codec_ptr->tryRead(truncated, shape).encounteredError(),
                                  "truncated virtual integer accepted");
                        }
                    }
                }
                if (bytes != 8) {
                    std::ostringstream out;
                    error(codec_ptr->tryWrite(out, max + 1, shape),
                          ErrorCode::INTEGER_WIDTH_EXCEEDED);
                    check(out.str().empty(), "oversized virtual integer emitted bytes");
                }
            }
        }
        for (const auto shape : {CStreamIntegerShape{0, StreamSignedness::UNSIGNED_VALUE},
                                 CStreamIntegerShape{3, StreamSignedness::SIGNED_VALUE},
                                 CStreamIntegerShape{1, static_cast<StreamSignedness>(-1)}}) {
            std::ostringstream out;
            error(codec_ptr->tryWrite(out, 0, shape), ErrorCode::INVALID_INTEGER_SHAPE);
            check(out.str().empty(), "invalid virtual shape emitted bytes");
            std::istringstream in("!");
            error(codec_ptr->tryRead(in, shape), ErrorCode::INVALID_INTEGER_SHAPE);
            check(in.peek() == '!', "invalid virtual shape consumed bytes");
        }
    }
    std::istringstream bad("17!");
    CCallStackDebugContext context;
    CCallStackDebugContext::CFrame frame(context, {"caller"});
    auto result =
        delimited_decimal_integer()->readImpl(bad, {4, StreamSignedness::UNSIGNED_VALUE}, context);
    check(result.encounteredError() && result.describeError().find("caller") != std::string::npos &&
              result.describeError().find("delimited decimal integer") != std::string::npos,
          "virtual integer discarded diagnostics");
#if LO6RS_ENABLE_EXCEPTIONS
    std::istringstream throwing("17!");
    CCallStackDebugContext throwing_context(ErrorPropagation::THROW_EXCEPTION);
    CCallStackDebugContext::CFrame throwing_frame(throwing_context, {"caller"});
    bool caught = false;
    try {
        (void)delimited_decimal_integer()->readImpl(throwing, {4, StreamSignedness::UNSIGNED_VALUE},
                                                    throwing_context);
    } catch (const CException& exception) {
        caught = true;
        check(exception.describe() == result.describeError(), "virtual integer diagnostics differ");
    }
    check(caught, "virtual integer did not throw");
#endif
}
void unicode_scalar_results() {
    using Encoding = StreamCharacterEncoding;
    for (auto encoding : {Encoding::UTF8, Encoding::UTF16_LE, Encoding::UTF16_BE}) {
        auto created = tryCreateUnicodeScalarIndex(encoding);
        check(created.hasValue(), "valid Unicode index configuration rejected");
        const auto& codec = *created.value();
        for (char32_t scalar : {char32_t{0}, char32_t{0x7f}, char32_t{0x80}, char32_t{0x7ff},
                                char32_t{0x800}, char32_t{0xd7ff}, char32_t{0xe000},
                                char32_t{0xffff}, char32_t{0x10000}, char32_t{0x10ffff}}) {
            std::ostringstream out;
            check(tryWriteUnicodeScalar(out, encoding, scalar).hasValue(), "Unicode write failed");
            std::ostringstream index_out;
            check(codec.tryWrite(index_out, static_cast<std::size_t>(scalar)).hasValue() &&
                      index_out.str() == out.str(),
                  "Unicode index encoding differs");
            const auto encoded = out.str();
            std::istringstream in(encoded + "!");
            auto remaining = encoded.size();
            value(tryReadUnicodeScalar(in, encoding, remaining), scalar);
            check(remaining == 0 && in.peek() == '!', "Unicode extent not preserved");
            std::istringstream index_in(encoded + "!");
            value(codec.tryRead(index_in), static_cast<std::size_t>(scalar));
            check(index_in.peek() == '!', "Unicode index overread");
            for (std::size_t i = 0; i < encoded.size(); ++i) {
                std::istringstream bounded(encoded);
                remaining = i;
                check(tryReadUnicodeScalar(bounded, encoding, remaining).encounteredError(),
                      "short Unicode extent accepted");
                check(static_cast<std::size_t>(bounded.tellg()) <= i,
                      "Unicode read exceeded its extent");
                std::istringstream truncated(encoded.substr(0, i));
                check(codec.tryRead(truncated).encounteredError(),
                      "truncated Unicode index accepted");
            }
        }
        for (auto invalid : {std::size_t{0xd800}, std::size_t{0xdfff}, std::size_t{0x110000},
                             std::numeric_limits<std::size_t>::max()}) {
            std::ostringstream out;
            check(codec.tryWrite(out, invalid).encounteredError() && out.str().empty(),
                  "invalid Unicode index emitted output");
        }
    }
    check(tryCreateUnicodeScalarIndex(static_cast<Encoding>(-1)).encounteredError(),
          "invalid Unicode encoding accepted");
    for (const auto malformed :
         {std::string_view("\xc0\x80", 2), std::string_view("\xe0\x80\x80", 3),
          std::string_view("\xed\xa0\x80", 3), std::string_view("\xf4\x90\x80\x80", 4),
          std::string_view("\xc2!", 2)}) {
        std::istringstream in{std::string(malformed)};
        auto remaining = malformed.size();
        check(tryReadUnicodeScalar(in, Encoding::UTF8, remaining).encounteredError(),
              "malformed UTF-8 accepted");
    }
    for (auto encoding : {Encoding::UTF16_LE, Encoding::UTF16_BE}) {
        const std::string malformed = encoding == Encoding::UTF16_LE
                                          ? std::string("\x00\xd8\x41\x00", 4)
                                          : std::string("\xd8\x00\x00\x41", 4);
        std::istringstream in(malformed);
        auto remaining = malformed.size();
        check(tryReadUnicodeScalar(in, encoding, remaining).encounteredError(),
              "bad surrogate pair accepted");
    }
    std::istringstream invalid("!");
    auto remaining = std::size_t{1};
    check(tryReadUnicodeScalar(invalid, static_cast<Encoding>(-1), remaining).encounteredError() &&
              remaining == 1 && invalid.peek() == '!',
          "invalid encoding consumed input");
#if LO6RS_ENABLE_EXCEPTIONS
    std::istringstream returned("\xc2!");
    remaining = 2;
    const auto failure = tryReadUnicodeScalar(returned, Encoding::UTF8, remaining);
    std::istringstream thrown("\xc2!");
    remaining = 2;
    bool caught = false;
    try {
        (void)readUnicodeScalar(thrown, Encoding::UTF8, remaining);
    } catch (const CException& exception) {
        caught = true;
        check(exception.describe() == failure.describeError(), "Unicode diagnostics differ");
    }
    check(caught, "Unicode throwing entry returned");
#endif
}
void byte_and_fixed() {
    std::istringstream in(std::string("\x78\x56\x34\x12\xff", 5));
    value(tryReadFixed<std::uint32_t>(in), std::uint32_t{0x12345678});
    value(tryReadByte(in), static_cast<char>(0xff));
    error(tryReadByte(in), ErrorCode::UNEXPECTED_END_OF_INPUT);
    std::istringstream truncated(std::string("\x01\x02", 2));
    error(tryReadFixed<std::uint32_t>(truncated), ErrorCode::UNEXPECTED_END_OF_INPUT);
    std::istringstream bad("A");
    bad.setstate(std::ios::badbit);
    error(tryReadByte(bad), ErrorCode::INPUT_FAILURE);
    std::istringstream failed("A");
    failed.setstate(std::ios::failbit);
    error(tryReadByte(failed), ErrorCode::INPUT_FAILURE);
    std::istringstream masked("A");
    masked.exceptions(std::ios::failbit);
#if LO6RS_HAS_EXCEPTIONS
    value(tryReadByte(masked), 'A');
    error(tryReadByte(masked), ErrorCode::UNEXPECTED_END_OF_INPUT);
#else
    error(tryReadByte(masked), ErrorCode::INVALID_STREAM_CONFIGURATION);
    check(masked.rdbuf()->sgetc() == 'A', "masked input consumed a byte");
#endif
}
void varints() {
    std::istringstream valid(std::string("\x00\x7f\x80\x01\xff\x01!", 7));
    value(tryReadVarint<std::uint8_t>(valid), std::uint8_t{0});
    value(tryReadVarint<std::uint8_t>(valid), std::uint8_t{127});
    value(tryReadVarint<std::uint8_t>(valid), std::uint8_t{128});
    value(tryReadVarint<std::uint8_t>(valid), std::uint8_t{255});
    value(tryReadByte(valid), '!');
    std::istringstream maximum(std::string(9, static_cast<char>(0xff)) + '\x01');
    value(tryReadVarint<std::uint64_t>(maximum), UINT64_MAX);
    std::istringstream overflow(std::string("\xff\x02!", 3));
    error(tryReadVarint<std::uint8_t>(overflow), ErrorCode::VARINT_OVERFLOW);
    value(tryReadByte(overflow), '!');
    std::istringstream unterminated(std::string("\x80\x80!", 3));
    error(tryReadVarint<std::uint8_t>(unterminated), ErrorCode::VARINT_OVERFLOW);
    value(tryReadByte(unterminated), '!');
    std::istringstream noncanonical(std::string("\x80\x00!", 3));
    error(tryReadVarint<std::uint8_t>(noncanonical), ErrorCode::NONCANONICAL_VARINT);
    value(tryReadByte(noncanonical), '!');
    std::istringstream truncated(std::string("\x80", 1));
    error(tryReadVarint<std::uint8_t>(truncated), ErrorCode::UNEXPECTED_END_OF_INPUT);
}
void boolean_resolution() {
    unsigned calls = 0;
    const BooleanResolver resolver = [&](const CInvalidBoolean& condition) -> std::optional<bool> {
        ++calls;
        check(condition.m_stored == 0xff || condition.m_stored == 2, "wrong Boolean evidence");
        return condition.m_stored == 0xff;
    };
    std::istringstream in(std::string("\x00\x01\x02\xff!", 5));
    value(tryReadBinaryBoolean(in, resolver), false);
    value(tryReadBinaryBoolean(in, resolver), true);
    check(calls == 0, "valid Boolean invoked resolver");
    value(tryReadBinaryBoolean(in, resolver), false);
    value(tryReadBinaryBoolean(in, resolver), true);
    check(calls == 2, "invalid Boolean did not invoke resolver exactly once");
    value(tryReadByte(in), '!');
    error(tryReadBinaryBoolean(in, resolver), ErrorCode::UNEXPECTED_END_OF_INPUT);
    check(calls == 2, "truncation invoked resolver");
    std::istringstream strict(std::string("\x02!", 2));
    error(tryReadBinaryBoolean(strict), ErrorCode::INVALID_BOOLEAN);
    value(tryReadByte(strict), '!');
    std::istringstream denied(std::string("\x02!", 2));
    error(tryReadBinaryBoolean(denied,
                               [&](const CInvalidBoolean&) -> std::optional<bool> {
                                   ++calls;
                                   return std::nullopt;
                               }),
          ErrorCode::INVALID_BOOLEAN);
    check(calls == 3, "denied Boolean did not invoke resolver exactly once");
    value(tryReadByte(denied), '!');
}
void version_resolution() {
    const CBinaryVersionMismatch mismatch{"CTest", 10, 11};
    unsigned calls = 0;
    const BinaryVersionResolver resolver = [&](const CBinaryVersionMismatch& evidence) {
        ++calls;
        check(evidence.m_className == "CTest" && evidence.m_stored == 10 &&
                  evidence.m_expected == 11,
              "wrong version evidence");
        return true;
    };
    value(tryAuthorizeBinaryVersion({"CTest", 11, 11}, resolver), std::monostate{});
    check(calls == 0, "matching version invoked resolver");
    error(tryAuthorizeBinaryVersion(mismatch), ErrorCode::BINARY_VERSION_MISMATCH);
    value(tryAuthorizeBinaryVersion(mismatch, resolver), std::monostate{});
    check(calls == 1, "version resolver not invoked exactly once");
    error(tryAuthorizeBinaryVersion(mismatch,
                                    [&](const CBinaryVersionMismatch&) {
                                        ++calls;
                                        return false;
                                    }),
          ErrorCode::BINARY_VERSION_MISMATCH);
    check(calls == 2, "version rejection not invoked exactly once");
    const auto result = tryAuthorizeBinaryVersion(mismatch);
    check(std::string_view(result.getError()->what()).find("CTest") != std::string_view::npos,
          "version error lost class identity");
}
// Access a frame only after validating that the expected error exists.
CErrorFrame frame(const CErrorContext* ptr, std::string_view operation,
                  std::optional<std::size_t> bytes = {}) {
    check(ptr && ptr->m_operation == operation && ptr->m_bytesConsumed == bytes,
          "incorrect error context");
    return ptr->frame();
}
// A non-seekable sink that deliberately fails after an exact byte budget.
class CLimitedOutput final : public std::streambuf {
    std::size_t m_limit;
    std::string m_data;

protected:
    int_type overflow(int_type c) override {
        if (traits_type::eq_int_type(c, traits_type::eof()))
            return traits_type::not_eof(c);
        if (m_data.size() == m_limit)
            return traits_type::eof();
        m_data += traits_type::to_char_type(c);
        return c;
    }
    std::streamsize xsputn(const char* ptr, std::streamsize count) override {
        std::streamsize written = 0;
        while (written < count &&
               !traits_type::eq_int_type(overflow(traits_type::to_int_type(ptr[written])),
                                         traits_type::eof()))
            ++written;
        return written;
    }

public:
    explicit CLimitedOutput(std::size_t limit) : m_limit(limit) {}
    const std::string& data() const noexcept {
        return m_data;
    }
};
void output_results() {
    std::ostringstream out;
    value(tryWriteByte(out, '!'), std::monostate{});
    value(tryWriteFixed(out, std::uint32_t{0x12345678}), std::monostate{});
    value(tryWriteVarint(out, std::uint32_t{300}), std::monostate{});
    value(tryWriteBinaryString(out, std::string_view("a\0b", 3)), std::monostate{});
    value(tryWriteWireString(out, "xy"), std::monostate{});
    value(tryWriteWireString(out, ""), std::monostate{});
    std::istringstream in(out.str());
    value(tryReadByte(in), '!');
    value(tryReadFixed<std::uint32_t>(in), std::uint32_t{0x12345678});
    value(tryReadVarint<std::uint32_t>(in), std::uint32_t{300});
    value(tryReadBinaryString(in, 3), std::string("a\0b", 3));
    value(tryReadWireString(in, 2), std::string("xy"));
    value(tryReadWireString(in, 0), std::string{});
    // Check the entire encoding rather than relying only on a round trip.
    check(out.str() == std::string("!\x78\x56\x34\x12\xac\x02\x03\0\0\0a\0b\x02xy\0", 18),
          "native output encoding changed");
    for (std::size_t limit = 0; limit < 7; ++limit) {
        CLimitedOutput sink(limit);
        std::ostream limited(&sink);
        auto result = tryWriteBinaryString(limited, "abc");
        error(result, ErrorCode::OUTPUT_FAILURE);
        frame(result.context(), "Binary string output");
        frame(result.context()->m_pInner.get(),
              limit < 4 ? "string length output" : "string payload output");
        check(sink.data() == std::string("\x03\0\0\0abc", 7).substr(0, limit),
              "failed output continued beyond the sink boundary");
    }
    CLimitedOutput wire_sink(1);
    std::ostream wire(&wire_sink);
    auto varint = tryWriteVarint(wire, std::uint32_t{300});
    error(varint, ErrorCode::OUTPUT_FAILURE);
    frame(varint.context(), "varint output");
    check(wire_sink.data() == std::string("\xac", 1), "varint partial output changed");
    std::ostringstream bad;
    bad.setstate(std::ios::badbit);
    error(tryWriteByte(bad, 'x'), ErrorCode::OUTPUT_FAILURE);
    error(tryWriteBytes(bad, ""), ErrorCode::OUTPUT_FAILURE);
    check(bad.str().empty(), "failed output mutated sink");
    std::ostringstream oversized;
    if constexpr (sizeof(std::size_t) > sizeof(std::uint32_t)) {
        const auto n = static_cast<std::size_t>(std::uint64_t{1} << 32);
        error(tryWriteBinaryLength(oversized, n), ErrorCode::OUTPUT_SIZE_EXCEEDED);
        error(tryWriteWireLength(oversized, n), ErrorCode::OUTPUT_SIZE_EXCEEDED);
        check(oversized.str().empty(), "oversized length wrote a prefix");
    }
    std::ostringstream masked;
    masked.exceptions(std::ios::badbit);
#if !LO6RS_HAS_EXCEPTIONS
    error(tryWriteByte(masked, 'a'), ErrorCode::INVALID_STREAM_CONFIGURATION);
    error(tryWriteFixed(masked, std::uint16_t{42}), ErrorCode::INVALID_STREAM_CONFIGURATION);
    error(tryWriteVarint(masked, std::uint32_t{42}), ErrorCode::INVALID_STREAM_CONFIGURATION);
    error(tryWriteWireString(masked, "a"), ErrorCode::INVALID_STREAM_CONFIGURATION);
    check(masked.str().empty(), "masked output wrote data");
#else
    value(tryWriteByte(masked, 'a'), std::monostate{});
#endif
}
// The default streambuf seeking operations fail; the codec must not need them.
class CScalarInput final : public std::streambuf {
    std::string m_data;

public:
    explicit CScalarInput(std::string data) : m_data(std::move(data)) {
        setg(m_data.data(), m_data.data(), m_data.data() + m_data.size());
    }
};
template <class T> void scalar_case(T expected, std::string_view binary, std::string_view wire) {
    auto same_value = [](T left, T right) {
        if constexpr (std::floating_point<T>) {
            using U = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;
            return std::bit_cast<U>(left) == std::bit_cast<U>(right);
        } else
            return left == right;
    };
    std::ostringstream packed, compact;
    value(tryWriteBinaryScalar(packed, expected), std::monostate{});
    value(tryWriteWireScalar(compact, expected), std::monostate{});
    check(packed.str() == binary && compact.str() == wire, "scalar wire identity changed");
    CScalarInput binary_source(std::string(binary) + "!"), wire_source(std::string(wire) + "!");
    std::istream binary_input(&binary_source), wire_input(&wire_source);
    const auto packed_read = tryReadBinaryScalar<T>(binary_input);
    const auto compact_read = tryReadWireScalar<T>(wire_input);
    check(packed_read.hasValue() && same_value(packed_read.value(), expected),
          "Binary scalar bits changed");
    check(compact_read.hasValue() && same_value(compact_read.value(), expected),
          "Wire scalar bits changed");
    value(tryReadByte(binary_input), '!');
    value(tryReadByte(wire_input), '!');
}
void binary_scalar_results() {
    using namespace std::literals;
    scalar_case(false, "\0"sv, "\0"sv);
    scalar_case(true, "\x01"sv, "\x01"sv);
    scalar_case(std::int8_t{-128}, "\x80"sv, "\xff\x01"sv);
    scalar_case(std::int8_t{127}, "\x7f"sv, "\xfe\x01"sv);
    scalar_case(std::int16_t{-129}, "\x7f\xff"sv, "\x81\x02"sv);
    scalar_case(std::uint16_t{300}, "\x2c\x01"sv, "\xac\x02"sv);
    scalar_case(std::numeric_limits<std::int32_t>::min(), "\0\0\0\x80"sv, "\xff\xff\xff\xff\x0f"sv);
    scalar_case(std::numeric_limits<std::int64_t>::max(), "\xff\xff\xff\xff\xff\xff\xff\x7f"sv,
                "\xfe\xff\xff\xff\xff\xff\xff\xff\xff\x01"sv);
    scalar_case(std::numeric_limits<std::int64_t>::min(), "\0\0\0\0\0\0\0\x80"sv,
                "\xff\xff\xff\xff\xff\xff\xff\xff\xff\x01"sv);
    scalar_case(std::bit_cast<float>(std::uint32_t{0x80000000}), "\0\0\0\x80"sv, "\0\0\0\x80"sv);
    scalar_case(std::bit_cast<float>(std::uint32_t{0x7fc12345}), "\x45\x23\xc1\x7f"sv,
                "\x45\x23\xc1\x7f"sv);
    scalar_case(std::bit_cast<double>(std::uint64_t{0x3ff0000000000000}), "\0\0\0\0\0\0\xf0\x3f"sv,
                "\0\0\0\0\0\0\xf0\x3f"sv);
    for (std::size_t n = 0; n < 4; ++n) {
        std::istringstream truncated(std::string(n, '\0'));
        const auto failure = tryReadBinaryScalar<float>(truncated);
        error(failure, ErrorCode::UNEXPECTED_END_OF_INPUT);
        frame(failure.context(), "fixed integer", n);
        CLimitedOutput sink(n);
        std::ostream limited(&sink);
        error(tryWriteBinaryScalar(limited, std::int32_t{-1}), ErrorCode::OUTPUT_FAILURE);
        check(sink.data() == std::string(n, '\xff'), "scalar output exceeded sink boundary");
    }
    std::istringstream malformed("\x80\0!"s);
    const auto failure = tryReadWireScalar<std::int32_t>(malformed);
    error(failure, ErrorCode::NONCANONICAL_VARINT);
    frame(failure.context(), "varint", 2);
    value(tryReadByte(malformed), '!');
    std::istringstream overflow("\x80\x02!"s);
    error(tryReadWireScalar<std::int8_t>(overflow), ErrorCode::VARINT_OVERFLOW);
    value(tryReadByte(overflow), '!');
    std::istringstream invalid_bool("\x02!"s);
    error(tryReadWireScalar<bool>(invalid_bool), ErrorCode::INVALID_BOOLEAN);
    value(tryReadByte(invalid_bool), '!');
    CLimitedOutput sink(1);
    std::ostream limited(&sink);
    error(tryWriteWireScalar(limited, std::int16_t{-129}), ErrorCode::OUTPUT_FAILURE);
    check(sink.data() == "\x81"sv, "signed Wire output exceeded sink boundary");
#if !LO6RS_HAS_EXCEPTIONS
    std::istringstream masked("\x02!"s);
    masked.exceptions(std::ios::failbit);
    error(tryReadWireScalar<int>(masked), ErrorCode::INVALID_STREAM_CONFIGURATION);
    masked.exceptions(std::ios::goodbit);
    value(tryReadByte(masked), '\x02');
    std::ostringstream output;
    output.exceptions(std::ios::badbit);
    error(tryWriteBinaryScalar(output, 1.0), ErrorCode::INVALID_STREAM_CONFIGURATION);
    check(output.str().empty(), "scalar wrote despite unsupported stream mask");
#endif
}
void scalar_composition_diagnostics() {
    CCallStackDebugContext context;
    CCallStackDebugContext::CFrame outer(context, {"caller"});
    std::istringstream in("\x80");
    const auto result = lo6rs::serialization::detail::read_wire_scalar_impl<int>(in, context);
    error(result, ErrorCode::UNEXPECTED_END_OF_INPUT);
    frame(result.context(), "caller");
    frame(result.context()->m_pInner.get(), "varint", 1);
    auto rejected =
        lo6rs::serialization::detail::authorize_binary_version_impl({"Example", 1, 2}, {}, context);
    frame(rejected.context(), "caller");
    check(rejected.context()->m_pInner->m_className == "Example", "lost version class");
    auto identity = lo6rs::serialization::detail::parse_address_identity_impl("01", context);
    frame(identity.context(), "caller");
#if LO6RS_ENABLE_EXCEPTIONS
    std::istringstream invalid("\x02");
    bool caught = false;
    try {
        (void)readWireScalar<bool>(invalid);
    } catch (const CSpecificException<CInvalidBooleanError>& e) {
        caught = e.error().code() == ErrorCode::INVALID_BOOLEAN;
    }
    check(caught, "scalar composition lost typed exception");
    std::ostringstream out;
    writeBinaryScalar(out, std::uint16_t{300});
    writeWireScalar(out, std::int16_t{-129});
    std::istringstream roundtrip(out.str());
    check(readBinaryScalar<std::uint16_t>(roundtrip) == 300 &&
              readWireScalar<std::int16_t>(roundtrip) == -129,
          "throwing scalar roundtrip failed");
    check(parseAddressIdentity32("123") == 123, "throwing identity failed");
    authorizeBinaryVersion({"Example", 1, 1});
    caught = false;
    try {
        authorizeBinaryVersion({"Example", 1, 2});
    } catch (const CException& e) {
        caught = e.error().code() == ErrorCode::BINARY_VERSION_MISMATCH;
    }
    check(caught, "version did not throw");
#endif
}
void configurable_integer_results() {
    constexpr auto LE = StreamByteOrder::LITTLE_ENDIAN_ORDER;
    constexpr auto BE = StreamByteOrder::BIG_ENDIAN_ORDER;
    constexpr auto SIGNED = StreamSignedness::SIGNED_VALUE;
    constexpr auto UNSIGNED = StreamSignedness::UNSIGNED_VALUE;
    constexpr CStreamIntegerShape byte_shape{1, UNSIGNED};
    for (auto order : {LE, BE}) {
        for (unsigned width : {1u, 2u, 4u, 8u}) {
            const auto mask = UINT64_MAX >> (64 - width * 8);
            for (auto sign : {SIGNED, UNSIGNED}) {
                const CStreamIntegerShape shape{width, sign};
                for (auto bits : {UINT64_C(0), UINT64_C(1), mask >> 1, (mask >> 1) + 1, mask}) {
                    for (unsigned physical = width; physical <= 8; ++physical) {
                        std::ostringstream out;
                        value(tryWriteFixedWidthInteger(out, bits, shape, physical, order),
                              std::monostate{});
                        check(out.str().size() == physical, "wrong fixed physical extent");
                        std::istringstream in(out.str() + '!');
                        value(tryReadFixedWidthInteger(in, shape, physical, order), bits);
                        value(tryReadByte(in), '!');
                    }
                    std::ostringstream out;
                    value(tryWriteBase128Integer(out, bits, shape, order), std::monostate{});
                    std::istringstream in(out.str() + '!');
                    value(tryReadBase128Integer(in, shape, order), bits);
                    value(tryReadByte(in), '!');
                }
            }
        }
        std::ostringstream golden;
        value(tryWriteFixedWidthInteger(golden, 0x123456, {4, UNSIGNED}, 3, order),
              std::monostate{});
        check(golden.str() == (order == LE ? "\x56\x34\x12" : "\x12\x34\x56"),
              "fixed golden bytes changed");
        golden.str({});
        value(tryWriteBase128Integer(golden, 624485, {4, UNSIGNED}, order), std::monostate{});
        check(golden.str() == (order == LE ? "\xe5\x8e\x26" : "\xa6\x8e\x65"),
              "base128 golden bytes changed");
        std::ostringstream rejected;
        error(tryWriteFixedWidthInteger(rejected, 256, byte_shape, 2, order),
              ErrorCode::INTEGER_WIDTH_EXCEEDED);
        error(tryWriteFixedWidthInteger(rejected, 128, {2, SIGNED}, 1, order),
              ErrorCode::INTEGER_WIDTH_EXCEEDED);
        error(tryWriteFixedWidthInteger(rejected, 1, byte_shape, 0, order),
              ErrorCode::INVALID_INTEGER_REPRESENTATION);
        error(tryWriteFixedWidthInteger(rejected, 1, byte_shape, 9, order),
              ErrorCode::INVALID_INTEGER_REPRESENTATION);
        error(tryWriteBase128Integer(rejected, 256, byte_shape, order),
              ErrorCode::INTEGER_WIDTH_EXCEEDED);
        error(tryWriteBase128Integer(rejected, 0, {3, UNSIGNED}, order),
              ErrorCode::INVALID_INTEGER_SHAPE);
        check(rejected.str().empty(), "invalid configurable integer emitted output");
        std::istringstream invalid_shape("!");
        error(tryReadFixedWidthInteger(invalid_shape, {0, UNSIGNED}, 1, order),
              ErrorCode::INVALID_INTEGER_SHAPE);
        error(tryReadBase128Integer(invalid_shape, {1, static_cast<StreamSignedness>(-1)}, order),
              ErrorCode::INVALID_INTEGER_SHAPE);
        value(tryReadByte(invalid_shape), '!');
        std::istringstream overflow(order == LE ? std::string("\x80\x02!", 3)
                                                : std::string("\x82\x00!", 3));
        auto bad = tryReadBase128Integer(overflow, byte_shape, order);
        error(bad, ErrorCode::VARINT_OVERFLOW);
        frame(bad.context(), "base128 integer", 2);
        value(tryReadByte(overflow), '!');
        std::istringstream noncanonical(std::string("\x80\0!", 3));
        error(tryReadBase128Integer(noncanonical, byte_shape, order),
              ErrorCode::NONCANONICAL_VARINT);
        if (order == BE)
            value(tryReadByte(noncanonical), '\0');
        value(tryReadByte(noncanonical), '!');
        std::istringstream narrow(order == LE ? std::string("\0\x01!", 3)
                                              : std::string("\x01\0!", 3));
        error(tryReadFixedWidthInteger(narrow, byte_shape, 2, order),
              ErrorCode::INTEGER_WIDTH_EXCEEDED);
        value(tryReadByte(narrow), '!');
        std::istringstream truncated("\x80");
        error(tryReadBase128Integer(truncated, byte_shape, order),
              order == LE ? ErrorCode::UNEXPECTED_END_OF_INPUT : ErrorCode::NONCANONICAL_VARINT);
        std::istringstream short_fixed("a");
        const auto short_result = tryReadFixedWidthInteger(short_fixed, byte_shape, 2, order);
        error(short_result, ErrorCode::UNEXPECTED_END_OF_INPUT);
        frame(short_result.context(), "fixed width integer", 1);
        CLimitedOutput fixed_sink(1), base_sink(1);
        std::ostream fixed_out(&fixed_sink), base_out(&base_sink);
#if LO6RS_HAS_EXCEPTIONS
        fixed_out.exceptions(std::ios::badbit | std::ios::failbit);
        base_out.exceptions(std::ios::badbit | std::ios::failbit);
#endif
        error(tryWriteFixedWidthInteger(fixed_out, 0x1234, {2, UNSIGNED}, 2, order),
              ErrorCode::OUTPUT_FAILURE);
        error(tryWriteBase128Integer(base_out, 624485, {4, UNSIGNED}, order),
              ErrorCode::OUTPUT_FAILURE);
        check(fixed_sink.data().size() == 1 && base_sink.data().size() == 1,
              "integer output exceeded sink extent");
#if LO6RS_ENABLE_EXCEPTIONS
        std::ostringstream throwing;
        writeFixedWidthInteger(throwing, 0x1234, {2, UNSIGNED}, 2, order);
        writeBase128Integer(throwing, 624485, {4, UNSIGNED}, order);
        std::istringstream roundtrip(throwing.str());
        check(readFixedWidthInteger(roundtrip, {2, UNSIGNED}, 2, order) == 0x1234 &&
                  readBase128Integer(roundtrip, {4, UNSIGNED}, order) == 624485,
              "throwing configurable integer changed value");
        std::istringstream result_in("a"), throwing_in("a");
        const auto failure = tryReadFixedWidthInteger(result_in, byte_shape, 2, order);
        bool caught = false;
        try {
            (void)readFixedWidthInteger(throwing_in, byte_shape, 2, order);
        } catch (const CException& ex) {
            caught = ex.error().describe() == failure.describeError() &&
                     ex.error().code() == failure.getError()->code();
        }
        check(caught, "configurable integer error mode changed diagnostics");
#endif
    }
    std::istringstream invalid_order("!");
    error(tryReadBase128Integer(invalid_order, byte_shape, static_cast<StreamByteOrder>(-1)),
          ErrorCode::INVALID_INTEGER_REPRESENTATION);
    value(tryReadByte(invalid_order), '!');
#if !LO6RS_HAS_EXCEPTIONS
    std::istringstream masked("!");
    masked.exceptions(std::ios::badbit);
    error(tryReadFixedWidthInteger(masked, byte_shape, 1, LE),
          ErrorCode::INVALID_STREAM_CONFIGURATION);
    error(tryReadBase128Integer(masked, byte_shape, LE), ErrorCode::INVALID_STREAM_CONFIGURATION);
    check(masked.rdbuf()->sgetc() == '!', "masked configurable integer consumed input");
#endif
}
void text_output_results() {
    std::ostringstream out;
    value(tryWriteTextNumber(out, -42), std::monostate{});
    value(tryWriteByte(out, ';'), std::monostate{});
    value(tryWriteTextBoolean(out, true), std::monostate{});
    value(tryWriteByte(out, ','), std::monostate{});
    value(tryWriteTextBoolean(out, false), std::monostate{});
    value(tryWriteByte(out, ';'), std::monostate{});
    value(tryWriteTextNumber(out, 1.25), std::monostate{});
    check(out.str() == "-42;true,false;1.25", "Text scalar output changed");
    std::string input = "a\n\r\t\\\"";
    input.push_back('\0');
    input.push_back('\x7f');
    input.push_back(static_cast<char>(0xff));
    std::string expected = R"("a\n\r\t\\\"\x00\x7f)";
    expected.push_back(static_cast<char>(0xff));
    expected.push_back('"');
    std::ostringstream quoted;
    value(tryWriteQuotedString(quoted, input), std::monostate{});
    check(quoted.str() == expected, "Text quoted bytes changed");
    std::istringstream roundtrip(quoted.str());
    value(tryReadQuotedString(roundtrip, input.size()), input);
    for (std::size_t limit = 0; limit < expected.size(); ++limit) {
        CLimitedOutput sink(limit);
        std::ostream limited(&sink);
        auto result = tryWriteQuotedString(limited, input);
        error(result, ErrorCode::OUTPUT_FAILURE);
        frame(result.context(), limit == 0                     ? "quoted string opening output"
                                : limit + 1 == expected.size() ? "quoted string closing output"
                                                               : "quoted string body output");
        check(sink.data() == expected.substr(0, limit), "Text output continued after failure");
    }
    std::ostringstream empty;
    value(tryWriteQuotedString(empty, {}), std::monostate{});
    check(empty.str() == "\"\"", "empty quoted value changed");
    CLimitedOutput sink(1);
    std::ostream limited(&sink);
    auto number = tryWriteTextNumber(limited, -42);
    error(number, ErrorCode::OUTPUT_FAILURE);
    frame(number.context(), "Text number output");
    check(sink.data() == "-", "Text number output continued after failure");
    CLimitedOutput boolean_sink(2);
    std::ostream boolean_output(&boolean_sink);
    auto boolean = tryWriteTextBoolean(boolean_output, false);
    error(boolean, ErrorCode::OUTPUT_FAILURE);
    frame(boolean.context(), "Text Boolean output");
    check(boolean_sink.data() == "fa", "Text Boolean output continued after failure");
    std::ostringstream masked;
    masked.exceptions(std::ios::badbit);
#if !LO6RS_HAS_EXCEPTIONS
    error(tryWriteQuotedString(masked, "x"), ErrorCode::INVALID_STREAM_CONFIGURATION);
    error(tryWriteTextNumber(masked, 42), ErrorCode::INVALID_STREAM_CONFIGURATION);
    error(tryWriteTextBoolean(masked, true), ErrorCode::INVALID_STREAM_CONFIGURATION);
    check(masked.str().empty(), "masked Text output wrote data");
#else
    value(tryWriteQuotedString(masked, "x"), std::monostate{});
    check(masked.str() == "\"x\"", "masked Text output changed");
#endif
}
void text_scalar_results() {
    std::istringstream in("  -42;true,false 1.25e2");
    value(tryReadTextNumber<int>(in), -42);
    value(tryReadByte(in), ';');
    value(tryReadTextBoolean(in), true);
    value(tryReadByte(in), ',');
    value(tryReadTextBoolean(in), false);
    value(tryReadTextNumber<double>(in), 125.0);
    std::istringstream invalid("12junk;maybe,256");
    auto number = tryReadTextNumber<int>(invalid);
    error(number, ErrorCode::INVALID_TEXT_NUMBER);
    frame(number.context(), "Text number", 6);
    value(tryReadByte(invalid), ';');
    error(tryReadTextBoolean(invalid), ErrorCode::INVALID_BOOLEAN);
    value(tryReadByte(invalid), ',');
    error(tryReadTextNumber<std::uint8_t>(invalid), ErrorCode::INVALID_TEXT_NUMBER);
    std::istringstream empty(",");
    error(tryReadTextNumber<int>(empty), ErrorCode::MISSING_TEXT_TOKEN);
    value(tryReadByte(empty), ',');
    std::istringstream limit(std::string(129, '0') + ";");
    auto too_long = tryReadTextNumber<int>(limit);
    error(too_long, ErrorCode::TEXT_TOKEN_LIMIT_EXCEEDED);
    frame(too_long.context()->m_pInner.get(), "Text scalar token", 128);
    value(tryReadByte(limit), '0');
    value(tryReadByte(limit), ';');
    std::istringstream exact(std::string(128, '0') + ";");
    value(tryReadTextNumber<int>(exact), 0);
    value(tryReadByte(exact), ';');
    std::istringstream bounded("-7)8|true]");
    {
        lo6rs::serialization::detail::CTextTokenBoundary outer(bounded, ']', '|');
        {
            lo6rs::serialization::detail::CTextTokenBoundary inner(bounded, ')');
            value(tryReadTextNumber<int>(bounded), -7);
        }
        value(tryReadByte(bounded), ')');
        value(tryReadTextNumber<int>(bounded), 8);
        value(tryReadByte(bounded), '|');
        value(tryReadTextBoolean(bounded), true);
    }
    value(tryReadByte(bounded), ']');
    std::istringstream bad("42");
    bad.setstate(std::ios::badbit);
    error(tryReadTextNumber<int>(bad), ErrorCode::INPUT_FAILURE);
    std::istringstream masked("42");
    masked.exceptions(std::ios::failbit);
#if !LO6RS_HAS_EXCEPTIONS
    error(tryReadTextNumber<int>(masked), ErrorCode::INVALID_STREAM_CONFIGURATION);
    check(masked.rdbuf()->sgetc() == '4', "masked Text input consumed data");
#else
    value(tryReadTextNumber<int>(masked), 42);
#endif
}
void text_scalar_source_reporting() {
#if LO6RS_HAS_EXCEPTIONS
    for (const char* text_ptr : {"42", " 42"}) {
        std::istringstream in(text_ptr);
        in.exceptions(std::ios::eofbit | std::ios::failbit);
        value(tryReadTextNumber<int>(in), 42);
        check(in.eof() && !in.bad(), "numeric EOF mask changed success");
    }
    std::istringstream missing("  ");
    missing.exceptions(std::ios::eofbit | std::ios::failbit);
    error(tryReadTextBoolean(missing), ErrorCode::MISSING_TEXT_TOKEN);
    CLimitedOutput sink(1);
    std::ostream limited(&sink);
    limited.exceptions(std::ios::badbit | std::ios::failbit);
    error(tryWriteTextNumber(limited, 42), ErrorCode::OUTPUT_FAILURE);
    check(sink.data() == "4", "masked Text numeric write changed extent");
#endif
#if LO6RS_ENABLE_EXCEPTIONS
    std::istringstream valid("42;true");
    check(readTextNumber<int>(valid) == 42, "throwing Text number changed value");
    check(readByte(valid) == ';' && readTextBoolean(valid), "throwing Text Boolean changed value");
    std::ostringstream out;
    writeTextNumber(out, 42);
    writeTextBoolean(out, false);
    check(out.str() == "42false", "throwing Text scalar output changed");
    for (const std::string& text : {std::string("bad"), std::string(129, '0'), std::string(",")}) {
        std::istringstream first(text), second(text);
        const auto failure = tryReadTextNumber<int>(first);
        bool caught = false;
        try {
            (void)readTextNumber<int>(second);
        } catch (const CSpecificException<CError>& ex) {
            caught = ex.error().describe() == failure.describeError() &&
                     ex.error().code() == failure.getError()->code();
        }
        check(caught, "Text numeric diagnostic modes differ");
    }
    CLimitedOutput output_sink(2);
    std::ostream output(&output_sink);
    bool caught = false;
    try {
        writeTextBoolean(output, false);
    } catch (const CException& ex) {
        caught = ex.error().code() == ErrorCode::OUTPUT_FAILURE &&
                 ex.error().describe() == "Text Boolean output: write failed";
    }
    check(caught && output_sink.data() == "fa", "Text Boolean throwing failure changed");
#endif
}
void string_results() {
    std::istringstream binary(std::string("\x03\0\0\0a\0b!", 8));
    value(tryReadBinaryString(binary, 3), std::string("a\0b", 3));
    value(tryReadByte(binary), '!');
    std::istringstream wire(std::string("\x03"
                                        "abc!",
                                        5));
    value(tryReadWireString(wire, 3), std::string("abc"));
    value(tryReadByte(wire), '!');
    std::istringstream empty(std::string(4, '\0') + '!');
    value(tryReadBinaryString(empty, 0), std::string{});
    value(tryReadByte(empty), '!');
    std::istringstream empty_wire(std::string("\0!", 2));
    value(tryReadWireString(empty_wire, 0), std::string{});
    value(tryReadByte(empty_wire), '!');
    std::istringstream prefix(std::string("\x03\0", 2));
    const auto missing_length = tryReadBinaryString(prefix, 10);
    error(missing_length, ErrorCode::UNEXPECTED_END_OF_INPUT);
    const auto* ptr = missing_length.context();
    frame(ptr, "Binary string");
    frame(ptr->m_pInner.get(), "string length");
    frame(ptr->m_pInner->m_pInner.get(), "fixed integer", 2);
    std::istringstream short_wire(std::string("\x03"
                                              "ab",
                                              3));
    const auto missing_payload = tryReadWireString(short_wire, 3);
    error(missing_payload, ErrorCode::UNEXPECTED_END_OF_INPUT);
    ptr = missing_payload.context();
    frame(ptr, "Wire string");
    frame(ptr->m_pInner.get(), "string payload", 2);
    std::istringstream over_limit(std::string("\x04\0\0\0abcd!", 9));
    const auto too_long = tryReadBinaryString(over_limit, 3);
    error(too_long, ErrorCode::STRING_LIMIT_EXCEEDED);
    ptr = too_long.context();
    frame(ptr, "Binary string");
    frame(ptr->m_pInner.get(), "string payload", 0);
    value(tryReadByte(over_limit), 'a');
    std::istringstream noncanonical(std::string("\x80\0!", 3));
    const auto invalid_length = tryReadWireString(noncanonical, 100);
    error(invalid_length, ErrorCode::NONCANONICAL_VARINT);
    ptr = invalid_length.context();
    frame(ptr, "Wire string");
    frame(ptr->m_pInner.get(), "string length");
    frame(ptr->m_pInner->m_pInner.get(), "varint", 2);
    value(tryReadByte(noncanonical), '!');
    std::istringstream overflow(std::string(5, static_cast<char>(0x80)) + '!');
    error(tryReadWireString(overflow, 100), ErrorCode::VARINT_OVERFLOW);
    value(tryReadByte(overflow), '!');
    std::istringstream impossible("!");
    error(tryReadSizedString(impossible, SIZE_MAX, SIZE_MAX), ErrorCode::STRING_LIMIT_EXCEEDED);
    value(tryReadByte(impossible), '!');
    std::istringstream bad("a");
    bad.setstate(std::ios::badbit);
    error(tryReadSizedString(bad, 1, 1), ErrorCode::INPUT_FAILURE);
    std::istringstream masked("\"a\"");
    masked.exceptions(std::ios::failbit);
#if LO6RS_HAS_EXCEPTIONS
    value(tryReadQuotedString(masked, 1), std::string("a"));
#else
    error(tryReadQuotedString(masked, 1), ErrorCode::INVALID_STREAM_CONFIGURATION);
    error(tryReadSizedString(masked, 0, 0), ErrorCode::INVALID_STREAM_CONFIGURATION);
    error(tryReadWireString(masked, 0), ErrorCode::INVALID_STREAM_CONFIGURATION);
    check(masked.rdbuf()->sgetc() == '"', "masked string reader consumed input");
#endif
    // The caller's allocator survives the result and all propagation layers.
    std::pmr::monotonic_buffer_resource resource;
    std::istringstream managed(std::string(1, '\x20') + std::string(32, 'x'));
    auto managed_result = tryReadWireString(managed, 32, std::pmr::string(&resource));
    check(!managed_result.encounteredError() && managed_result.value().size() == 32 &&
              managed_result.value().get_allocator().resource() == &resource,
          "string result lost caller allocator");
}
void quoted_results() {
    std::istringstream valid(R"(  "a\n\r\t\\\"\x00\xAF"!)");
    value(tryReadQuotedString(valid, 8), std::string("a\n\r\t\\\"\0\xaf", 8));
    value(tryReadByte(valid), '!');
    std::istringstream empty("\"\"!");
    value(tryReadQuotedString(empty, 0), std::string{});
    value(tryReadByte(empty), '!');
    std::istringstream wrong("  x!");
    error(tryReadQuotedString(wrong, 10), ErrorCode::INVALID_TEXT_DELIMITER);
    value(tryReadByte(wrong), '!');
    std::istringstream unknown(R"("\q!)");
    const auto invalid_escape = tryReadQuotedString(unknown, 10);
    error(invalid_escape, ErrorCode::INVALID_TEXT_ESCAPE);
    frame(invalid_escape.context(), "quoted string body", 2);
    value(tryReadByte(unknown), '!');
    std::istringstream high(R"("\xG!)");
    error(tryReadQuotedString(high, 10), ErrorCode::INVALID_TEXT_ESCAPE);
    value(tryReadByte(high), '!');
    std::istringstream low(R"("\x0G!)");
    error(tryReadQuotedString(low, 10), ErrorCode::INVALID_TEXT_ESCAPE);
    value(tryReadByte(low), '!');
    std::istringstream control("\"a\n!");
    error(tryReadQuotedString(control, 10), ErrorCode::UNESCAPED_CONTROL_CHARACTER);
    value(tryReadByte(control), '!');
    std::istringstream limit("\"ab!");
    error(tryReadQuotedString(limit, 1), ErrorCode::STRING_LIMIT_EXCEEDED);
    value(tryReadByte(limit), '!');
    for (const char* text_ptr : {"", "  ", "\"", "\"\\", "\"\\x", "\"\\x0", "\"abc"}) {
        std::istringstream truncated(text_ptr);
        error(tryReadQuotedString(truncated, 10), ErrorCode::UNEXPECTED_END_OF_INPUT);
    }
}
void text_name_results() {
    using Name = std::optional<std::string>;
    CScalarInput source("  _Actor42 \"two words\"!");
    std::istream in(&source);
    value(tryReadRequiredTextName(in, 8), std::string("_Actor42"));
    value(tryReadOptionalTextName(in, 9), Name{"two words"});
    value(tryReadOptionalTextName(in, 0), Name{});
    error(tryReadRequiredTextName(in, 10), ErrorCode::MISSING_TEXT_NAME);
    value(tryReadByte(in), '!');
    for (const char* text_ptr : {"", " \t\n"}) {
        std::istringstream absent(text_ptr);
        value(tryReadOptionalTextName(absent, 0), Name{});
        check(absent.good(), "absent Text name changed stream flags");
        error(tryReadRequiredTextName(absent, 0), ErrorCode::MISSING_TEXT_NAME);
        check(absent.good(), "missing Text name changed stream flags");
    }
    std::istringstream bare_eof("abc");
    value(tryReadRequiredTextName(bare_eof, 3), std::string("abc"));
    check(bare_eof.good(), "bare name at EOF changed stream flags");
    std::istringstream empty("\"\"!");
    error(tryReadOptionalTextName(empty, 0), ErrorCode::INVALID_TEXT_NAME);
    value(tryReadByte(empty), '!');
    std::istringstream bare_limit("abc!");
    error(tryReadRequiredTextName(bare_limit, 2), ErrorCode::STRING_LIMIT_EXCEEDED);
    value(tryReadByte(bare_limit), 'c');
    std::istringstream quoted_limit("\"abc\"!");
    error(tryReadOptionalTextName(quoted_limit, 2), ErrorCode::STRING_LIMIT_EXCEEDED);
    value(tryReadByte(quoted_limit), '"');
    std::istringstream malformed(R"("\q!)");
    const auto failure = tryReadRequiredTextName(malformed, 10);
    error(failure, ErrorCode::INVALID_TEXT_ESCAPE);
    check(failure.context() && failure.context()->m_operation == "Text name" &&
              failure.context()->m_pInner &&
              failure.context()->m_pInner->m_operation == "quoted string body",
          "Text name lost quoted-string diagnostic context");
    value(tryReadByte(malformed), '!');
    std::istringstream truncated("\"abc");
    error(tryReadOptionalTextName(truncated, 10), ErrorCode::UNEXPECTED_END_OF_INPUT);
    std::istringstream bad("abc");
    bad.setstate(std::ios::badbit);
    error(tryReadRequiredTextName(bad, 10), ErrorCode::INPUT_FAILURE);
    std::ostringstream out;
    value(tryWriteTextName(out, "_Actor42", 8), std::monostate{});
    out << ' ';
    value(tryWriteTextName(out, "a b", 3), std::monostate{});
    check(out.str() == "_Actor42 \"a b\"", "Text name spelling changed");
    error(tryWriteTextName(out, "", 10), ErrorCode::INVALID_TEXT_NAME);
    error(tryWriteTextName(out, "abc", 2), ErrorCode::STRING_LIMIT_EXCEEDED);
    check(out.str() == "_Actor42 \"a b\"", "invalid name wrote output");
    CLimitedOutput sink(2);
    std::ostream limited(&sink);
    error(tryWriteTextName(limited, "abcd", 4), ErrorCode::OUTPUT_FAILURE);
    check(sink.data() == "ab", "Text name write crossed output boundary");
    CLimitedOutput quoted_sink(2);
    std::ostream quoted_limited(&quoted_sink);
    error(tryWriteTextName(quoted_limited, "a b", 3), ErrorCode::OUTPUT_FAILURE);
    check(quoted_sink.data() == "\"a", "quoted name write crossed output boundary");
#if !LO6RS_HAS_EXCEPTIONS
    std::istringstream masked("  abc!");
    masked.exceptions(std::ios::badbit);
    error(tryReadOptionalTextName(masked, 10), ErrorCode::INVALID_STREAM_CONFIGURATION);
    check(masked.rdbuf()->sgetc() == ' ', "masked name reader consumed whitespace");
    std::ostringstream masked_out;
    masked_out.exceptions(std::ios::badbit);
    error(tryWriteTextName(masked_out, "abc", 10), ErrorCode::INVALID_STREAM_CONFIGURATION);
    check(masked_out.str().empty(), "masked name writer emitted bytes");
#else
    std::istringstream legacy("a \"b c\"!");
    check(lo6rs::serialization::detail::required_text_name(legacy, 10) == "a" &&
              lo6rs::serialization::detail::optional_text_name(legacy, 10) == Name{"b c"},
          "legacy name readers changed");
    bool caught_bool = false;
    try {
        (void)lo6rs::serialization::detail::required_text_name(legacy, 10);
    } catch (const CLegacyException& failure) {
        caught_bool = std::string_view(failure.what()) == "missing Text name";
    }
    check(caught_bool, "legacy missing-name error changed");
#endif
}
#if LO6RS_HAS_EXCEPTIONS
class CFailingNameBuffer final : public std::streambuf {
    int_type underflow() override {
        throw std::ios_base::failure("lookahead failure");
    }
};
#endif
void quoted_and_name_source_reporting() {
#if LO6RS_HAS_EXCEPTIONS
    for (const char* text_ptr : {" ", "\"abc", "\"\\x"}) {
        std::istringstream in(text_ptr);
        in.exceptions(std::ios::eofbit | std::ios::failbit | std::ios::badbit);
        error(tryReadQuotedString(in, 10), ErrorCode::UNEXPECTED_END_OF_INPUT);
    }
    const std::string original("a\n\0", 3);
    std::ostringstream encoded;
    value(tryWriteQuotedString(encoded, original), std::monostate{});
    for (std::size_t limit = 0; limit < encoded.str().size(); ++limit) {
        CLimitedOutput sink(limit);
        std::ostream limited(&sink);
        limited.exceptions(std::ios::badbit | std::ios::failbit);
        error(tryWriteQuotedString(limited, original), ErrorCode::OUTPUT_FAILURE);
        check(sink.data() == encoded.str().substr(0, limit), "masked escape output extent changed");
    }
    CFailingNameBuffer broken_buffer;
    std::istream broken(&broken_buffer);
    error(tryReadOptionalTextName(broken, 10), ErrorCode::INPUT_FAILURE);
#endif
#if LO6RS_ENABLE_EXCEPTIONS
    std::istringstream valid("\"a b\" foo!");
    check(readQuotedString(valid, 3) == "a b" && readRequiredTextName(valid, 3) == "foo" &&
              !readOptionalTextName(valid, 3) && readByte(valid) == '!',
          "throwing quoted or name success changed");
    std::ostringstream written;
    writeQuotedString(written, "a b");
    writeTextName(written, "foo", 3);
    check(written.str() == "\"a b\"foo", "throwing Text lexical output changed");
    for (const char* text_ptr : {"\"\\q", "\"abc", "!", "abcdef"}) {
        std::istringstream first(text_ptr), second(text_ptr);
        const auto failure = tryReadRequiredTextName(first, 3);
        bool caught = false;
        try {
            (void)readRequiredTextName(second, 3);
        } catch (const CException& ex) {
            caught = ex.error().describe() == failure.describeError() &&
                     ex.error().code() == failure.getError()->code();
        }
        check(caught, "Text name error mode changed diagnostics");
    }
    CLimitedOutput result_sink(2), throwing_sink(2);
    std::ostream result_output(&result_sink), throwing_output(&throwing_sink);
    const auto failure = tryWriteTextName(result_output, "a b", 3);
    bool caught = false;
    try {
        writeTextName(throwing_output, "a b", 3);
    } catch (const CException& ex) {
        caught = ex.error().describe() == failure.describeError();
    }
    check(caught && result_sink.data() == throwing_sink.data(), "Text name output modes differ");
    std::pmr::monotonic_buffer_resource resource;
    std::istringstream managed("\"" + std::string(80, 'x') + "\"");
    const auto text = readQuotedString(managed, 80, std::pmr::string(&resource));
    check(text.size() == 80 && text.get_allocator().resource() == &resource,
          "quoted throwing success lost allocator");
#endif
}
void address_identity_results() {
    value(tryParseAddressIdentity32(""), std::uint32_t{0});
    value(tryParseAddressIdentity32("1"), std::uint32_t{1});
    value(tryParseAddressIdentity32("4294967295"), UINT32_MAX);
    for (const auto id : {"0", "00", "01", "-1", "+1", " 1", "1 ", "1x", "4294967296"})
        error(tryParseAddressIdentity32(id), ErrorCode::INVALID_OBJECT_IDENTITY);
    error(tryParseAddressIdentity32(std::string_view("1\0", 2)),
          ErrorCode::INVALID_OBJECT_IDENTITY);
#if LO6RS_HAS_EXCEPTIONS
    check(lo6rs::serialization::detail::address_identity("123") == 123,
          "legacy address identity changed");
    bool caught_bool = false;
    try {
        (void)lo6rs::serialization::detail::address_identity("01");
    } catch (const CLegacyException& failure) {
        caught_bool = std::string_view(failure.what()) == "invalid 32-bit object identity";
    }
    check(caught_bool, "legacy address identity error changed");
#endif
}
void context_propagation() {
    // The caller may add owned semantic context without modifying a shared error.
    std::istringstream in(std::string("\x02", 1));
    std::string field_name = "Enabled";
    const auto invalid = tryReadBinaryBoolean(in, {}, field_name);
    error(invalid, ErrorCode::INVALID_BOOLEAN);
    field_name.clear();
    const auto& original = *invalid.getError();
    check(frame(original.context(), "Boolean", 1).m_fieldName == "Enabled",
          "borrowed callback field name was not copied");
    const auto enriched = original.withContext({"read object", {}, {}, "CSettings"});
    check(enriched.code() == original.code() &&
              std::string_view(enriched.what()) == original.what() &&
              enriched.context()->m_pInner.get() == original.context() &&
              !original.context()->m_pInner,
          "context propagation changed the original failure");
    check(enriched.describe() == "read object [class: CSettings]: Boolean [field: Enabled] "
                                 "[bytes consumed: 1]: invalid boolean",
          "unexpected diagnostic rendering");
#if LO6RS_ENABLE_EXCEPTIONS
    bool caught_bool = false;
    try {
        (void)valueOrThrow(CResult<std::monostate>::failure(std::make_unique<CError>(enriched)));
    } catch (const CException& failure) {
        caught_bool = failure.describe() == enriched.describe();
    }
    check(caught_bool, "optional wrapper lost diagnostic context");
#endif
}
// An example of a compound operation: publish only the fully decoded value.
struct CSettingsValue {
    bool m_bEnabled;
    std::string m_name;
};
[[nodiscard]] CResult<CSettingsValue> try_read_settings(std::istream& input,
                                                        const BooleanResolver& resolver = {}) {
    auto enabled = tryReadBinaryBoolean(input, resolver, "Enabled");
    if (enabled.encounteredError())
        return CResult<CSettingsValue>::propagateFailure(enabled,
                                                         {"read settings", {}, {}, "CSettings"});
    auto name = tryReadBinaryString(input, 256);
    if (name.encounteredError())
        return CResult<CSettingsValue>::propagateFailure(
            name, {"read settings", {}, "Name", "CSettings"});
    return CSettingsValue{enabled.value(), name.value()};
}
void compound_propagation() {
    CSettingsValue destination{true, "original"};
    unsigned calls = 0;
    const BooleanResolver resolver = [&](const CInvalidBoolean& evidence) -> std::optional<bool> {
        ++calls;
        check(evidence.m_fieldName == "Enabled" && evidence.m_stored == 2,
              "compound read lost recovery evidence");
        return false;
    };
    std::istringstream short_input(std::string("\x02\x03\0\0\0ab", 7));
    auto result = try_read_settings(short_input, resolver);
    if (!result.encounteredError())
        destination = result.value();
    error(result, ErrorCode::UNEXPECTED_END_OF_INPUT);
    check(destination.m_bEnabled && destination.m_name == "original" && calls == 1,
          "later failure published a partial compound value or repeated recovery");
    check(result.describeError() ==
              "read settings [class: CSettings] [field: Name]: Binary string: string payload "
              "[bytes consumed: 2]: truncated string",
          "compound read lost the original cause");
    std::istringstream denied(std::string("\x02\x03\0\0\0abc", 8));
    error(try_read_settings(denied), ErrorCode::INVALID_BOOLEAN);
    value(tryReadByte(denied), '\x03');
    check(calls == 1, "missing resolver did not reject compound read");
    std::istringstream valid(std::string("\x02\x03\0\0\0abc!", 9));
    const auto repaired = try_read_settings(valid, resolver);
    check(!repaired.encounteredError(), "compound read rejected authorized repair");
    destination = repaired.value();
    check(!destination.m_bEnabled && destination.m_name == "abc" && calls == 2,
          "compound read lost successful replacement");
    value(tryReadByte(valid), '!');
}
// A polymorphic diagnostic must retain its original address and derived state
// when propagated through results with different payload types.
struct CTrackedError final : CError {
    unsigned& m_destructions;
    explicit CTrackedError(unsigned& destructions)
        : CError(ErrorCode::INVALID_BOOLEAN, "tracked diagnostic"), m_destructions(destructions) {}
    ~CTrackedError() override {
        ++m_destructions;
    }
};
template <class Err>
concept ResultError = requires { typename CValueOrError<int, Err>; };
static_assert(ResultError<CTrackedError>);
static_assert(!ResultError<int>);
static_assert(std::same_as<decltype(std::declval<CResult<int, CTrackedError>&>().getError()),
                           const CTrackedError*>);
static_assert(std::same_as<decltype(std::declval<const CResult<int, CTrackedError>&>().getError()),
                           const CTrackedError*>);
static_assert(std::same_as<decltype(std::declval<CResult<int>&>().getValue()), const int*>);
static_assert(std::same_as<decltype(std::declval<CResult<int>&>().value()), const int&>);
static_assert(std::same_as<decltype(std::declval<CResult<int, CTrackedError>&>().shareError()),
                           std::shared_ptr<const CTrackedError>>);
template <class R>
concept HasTakeError = requires(R r) { std::move(r).takeError(); };
template <class R>
concept HasPublicStorage = requires(R r) { r.m_value; };
static_assert(!HasTakeError<CResult<int>> && !HasPublicStorage<CResult<int>>);
template <class Dest, class Source>
concept CanPropagate = requires(const Source& r) { Dest::propagateFailure(r); };
static_assert(CanPropagate<CResult<int>, CResult<std::monostate, CTrackedError>>);
static_assert(!CanPropagate<CResult<int, CTrackedError>, CResult<std::monostate>>);
void typed_result_contract() {
    // A failure must not construct even an expensive or non-default payload.
    struct CNonDefault {
        int m_number;
        explicit CNonDefault(int number) : m_number(number) {}
        CNonDefault(CNonDefault&&) = default;
        CNonDefault(const CNonDefault&) = delete;
    };
    static_assert(!std::default_initializable<CNonDefault>);
    CResult<CNonDefault, CTrackedError> success(CNonDefault{42});
    check(success.hasValue() && success.getValue()->m_number == 42 && !success.getError(),
          "typed success lost non-default value");
    const auto& const_success = success;
    check(const_success.getValue() && const_success.value().m_number == 42,
          "const value access lost payload");
    unsigned destructions = 0;
    {
        auto error_ptr = std::make_unique<CTrackedError>(destructions);
        auto* original_ptr = error_ptr.get();
        auto failure =
            CResult<CNonDefault, CTrackedError>::failure(std::move(error_ptr), {"inner"});
        check(!failure.hasValue() && !failure.getValue() && failure.encounteredError() &&
                  failure.getError() == original_ptr &&
                  &failure.getError()->m_destructions == &destructions,
              "typed error lost its subtype or constructed a value");
        const auto typed = CResult<int, CTrackedError>::propagateFailure(failure, {"typed"});
        const auto widened = CResult<std::monostate>::propagateFailure(typed, {"outer"});
        const auto copied = typed;
        const auto forwarded = CResult<bool, CTrackedError>::propagateFailure(typed);
        check(forwarded.getError() == original_ptr && forwarded.context() == typed.context(),
              "unadorned propagation lost shared context");
        const auto sibling = CResult<int, CTrackedError>::propagateFailure(failure, {"sibling"});
        check(widened.getError() == original_ptr && copied.getError() == original_ptr &&
                  failure.encounteredError() && typed.encounteredError() &&
                  failure.describeError() == "inner: tracked diagnostic" &&
                  typed.describeError() == "typed: inner: tracked diagnostic" &&
                  widened.describeError() == "outer: typed: inner: tracked diagnostic" &&
                  sibling.describeError() == "sibling: inner: tracked diagnostic" &&
                  copied.context() == typed.context() &&
                  widened.context()->m_pInner.get() == typed.context() &&
                  original_ptr->describe() == "inner: tracked diagnostic",
              "immutable propagation changed an outcome or lost diagnostic identity");
        check(!std::is_copy_constructible_v<decltype(failure)>,
              "move-only payload became copyable");
#if LO6RS_ENABLE_EXCEPTIONS
        try {
            (void)valueOrThrow(CResult<int, CTrackedError>::failure(
                std::make_unique<CTrackedError>(destructions)));
            check(false, "typed throwing adapter returned success");
        } catch (const CSpecificException<CTrackedError>& exception) {
            check(exception.error().code() == ErrorCode::INVALID_BOOLEAN,
                  "typed throwing adapter lost diagnostic");
        }
        check(destructions == 1, "typed throwing adapter leaked its diagnostic");
#endif
    }
#if LO6RS_ENABLE_EXCEPTIONS
    check(destructions == 2, "typed diagnostic lifetime incorrect");
#else
    check(destructions == 1, "typed diagnostic lifetime incorrect");
#endif
#if LO6RS_HAS_EXCEPTIONS
    // A failed construction cannot leave an existing immutable outcome valueless.
    struct CThrowingCopy {
        CThrowingCopy() = default;
        CThrowingCopy(CThrowingCopy&&) = default;
        CThrowingCopy(const CThrowingCopy&) {
            throw std::runtime_error("copy failed");
        }
    };
    const CResult<CThrowingCopy> source(CThrowingCopy{});
    try {
        const auto copy = source;
        (void)copy;
        check(false, "expected throwing copy");
    } catch (const std::runtime_error&) {
        check(source.hasValue() && !source.encounteredError(),
              "failed copy modified the original result");
    }
#endif
}
void ownership_contract() {
    int v = 7;
    CValueOrError<int*> success(&v);
    check(!success.encounteredError() && success.value() == &v,
          "non-null pointer value misclassified");
    CValueOrError<int*> null_success(nullptr);
    check(!null_success.encounteredError() && !null_success.value(),
          "null pointer value misclassified as failure");
    CValueOrError<std::unique_ptr<CError>> empty_success(nullptr);
    check(!empty_success.encounteredError() && !empty_success.value(),
          "successful null error-valued payload misclassified");
    const auto success_copy = success;
    check(success_copy.value() == &v && success.value() == &v && !success.shareError(),
          "success copying changed outcome");
    unsigned destructions = 0;
    {
        auto error_ptr = std::make_unique<CTrackedError>(destructions);
        auto* original_ptr = error_ptr.get();
        const CValueOrError<std::unique_ptr<CError>> error_as_value(std::move(error_ptr));
        check(!error_as_value.encounteredError() && error_as_value.value().get() == original_ptr,
              "success returning an error object confused with failure");
    }
    check(destructions == 1, "successful error-valued payload lifetime incorrect");
    std::shared_ptr<const CTrackedError> retained_ptr;
    {
        auto failed = CResult<int, CTrackedError>::failure(
            std::make_unique<CTrackedError>(destructions), {"inner"});
        const auto* original_ptr = failed.getError();
        retained_ptr = failed.shareError();
        const auto propagated = CResult<int*>::propagateFailure(failed, {"outer"});
        const auto moved = std::move(failed);
        check(propagated.encounteredError() && !propagated.hasValue() &&
                  propagated.getError() == original_ptr &&
                  propagated.describeError() == "outer: inner: tracked diagnostic" &&
                  moved.getError() == original_ptr && failed.getError() == original_ptr &&
                  destructions == 1,
              "sharing or moving a failure lost the immutable diagnostic");
    }
    check(destructions == 1 && retained_ptr, "retained diagnostic destroyed early");
    retained_ptr.reset();
    check(destructions == 2, "diagnostic lifetime incorrect");
    struct CNonDefault {
        int m_number;
        explicit CNonDefault(int number) : m_number(number) {}
    };
    CValueOrError<std::optional<CNonDefault>> optional_value(
        std::optional<CNonDefault>(std::in_place, 42));
    check(!optional_value.encounteredError() && optional_value.value()->m_number == 42,
          "optional non-default-initializable payload lost");
    auto optional_failure = CValueOrError<std::optional<CNonDefault>>::failure(
        std::make_unique<CError>("missing value"));
    check(optional_failure.encounteredError() && !optional_failure.hasValue(),
          "failed optional payload unexpectedly engaged");
#if LO6RS_ENABLE_EXCEPTIONS
    {
        auto error_ptr = std::make_unique<CTrackedError>(destructions);
        auto* original_ptr = error_ptr.get();
        std::exception_ptr exception_ptr;
        try {
            const auto failed = CValueOrError<int>::failure(std::move(error_ptr), {"inner"});
            const auto outer = CResult<int>::propagateFailure(failed, {"outer"});
            try {
                (void)valueOrThrow(outer);
            } catch (const CException& failure) {
                check(outer.encounteredError() && failed.encounteredError() &&
                          failure.describe() == outer.describeError(),
                      "exception changed its source or lost context");
                throw;
            }
        } catch (const CException& failure) {
            check(&failure.error() == original_ptr && destructions == 2,
                  "throwing convenience sliced the diagnostic");
            exception_ptr = std::current_exception();
        }
        check(exception_ptr != nullptr, "missing owning exception carrier");
        try {
            std::rethrow_exception(exception_ptr);
        } catch (const CException& failure) {
            check(&failure.error() == original_ptr && destructions == 2,
                  "exception copy lost diagnostic ownership");
        }
    }
    check(destructions == 3, "exception carrier leaked its diagnostic");
#endif
}
// A structured unpublished error may be prepared before the reporting macro.
struct CPreparedError : CError {
    int m_evidence{};
    CPreparedError() : CError("prepared diagnostic") {}
};
struct COtherError : CError {
    using CError::CError;
};
static_assert(std::is_convertible_v<lo6rs::detail::CReportedFailure<CPreparedError>,
                                    CResult<int, CPreparedError>>);
static_assert(
    std::is_convertible_v<lo6rs::detail::CReportedFailure<CPreparedError>, CResult<double>>);
static_assert(!std::is_convertible_v<lo6rs::detail::CReportedFailure<CPreparedError>,
                                     CResult<double, COtherError>>);
static_assert(!std::is_copy_constructible_v<CCallStackDebugContext>);
static_assert(!std::is_move_constructible_v<CCallStackDebugContext::CFrame>);
template <class T>
concept HasPropagationScope = requires { typename T::CPropagationScope; };
static_assert(HasPropagationScope<CCallStackDebugContext> == bool(LO6RS_ENABLE_EXCEPTIONS));
#if LO6RS_ENABLE_EXCEPTIONS
static_assert(!std::is_copy_constructible_v<CCallStackDebugContext::CPropagationScope>);
static_assert(!std::is_move_constructible_v<CCallStackDebugContext::CPropagationScope>);
#endif
#if LO6RS_ENABLE_EXCEPTIONS
static_assert(std::derived_from<CSpecificException<CPreparedError>, std::exception>);
static_assert(!std::derived_from<CSpecificException<CPreparedError>, CError>);
#endif
CResult<int, CPreparedError> prepared_failure(CCallStackDebugContext& context, int& calls) {
    CCallStackDebugContext::CFrame inner(context, {"prepared", 0, "field"});
    auto error_ptr = std::make_unique<CPreparedError>();
    error_ptr->m_evidence = 42;
    inner.setBytesConsumed(3);
    LO6RS_FAIL((++calls, context), (++calls, std::move(error_ptr)));
}
void source_site_reporting() {
    CCallStackDebugContext context;
    int calls = 0;
    const auto outcome = [&] {
        CCallStackDebugContext::CFrame outer(context, {"outer", {}, {}, "Object"});
        const auto result = prepared_failure(context, calls);
        check(context.snapshot()->m_operation == "outer" && !context.snapshot()->m_pInner,
              "inner scope was not removed");
        return result;
    }();
    check(calls == 2 && outcome.getError()->m_evidence == 42 && !context.snapshot() &&
              outcome.context() == outcome.getError()->context() &&
              outcome.describeError() == "outer [class: Object]: prepared [field: field] [bytes "
                                         "consumed: 3]: prepared diagnostic",
          "source reporting lost typed evidence, scope or snapshot");
    const auto widened = CResult<double>::propagateFailure(outcome);
    check(widened.getError() == outcome.getError() && widened.context() == outcome.context(),
          "ordinary propagation changed source diagnostic");
    {
        CCallStackDebugContext::CFrame frame(context, {"mutable frame", 1});
        const auto snapshot = context.snapshot();
        frame.setBytesConsumed(2);
        check(snapshot->m_bytesConsumed == 1 && context.snapshot()->m_bytesConsumed == 2,
              "captured frame was not immutable");
    }
    std::istringstream delimiters("  ;!");
    value(tryExpectTextDelimiter(delimiters, ';'), std::monostate{});
    error(tryExpectTextDelimiter(delimiters, ';'), ErrorCode::INVALID_TEXT_DELIMITER);
    error(tryExpectTextDelimiter(delimiters, ';'), ErrorCode::UNEXPECTED_END_OF_INPUT);
#if LO6RS_HAS_EXCEPTIONS
    std::istringstream masked_payload("x");
    masked_payload.exceptions(std::ios::failbit);
    error(tryReadSizedString(masked_payload, 2, 2), ErrorCode::UNEXPECTED_END_OF_INPUT);
    CLimitedOutput sink(0);
    std::ostream masked_output(&sink);
    masked_output.exceptions(std::ios::badbit);
    error(tryWriteByte(masked_output, 'x'), ErrorCode::OUTPUT_FAILURE);
#endif
#if LO6RS_ENABLE_EXCEPTIONS
    struct CUnwindProbe {
        bool& m_unwound;
        ~CUnwindProbe() {
            m_unwound = std::uncaught_exceptions() > 0;
        }
    };
    bool unwound = false;
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    auto terminal = [&]() -> CResult<int> {
        CUnwindProbe probe{unwound};
        LO6RS_FAIL(throwing, CError("terminal"));
    };
    try {
        (void)terminal();
        check(false, "terminal throw returned a result");
    } catch (const CException&) {
        check(unwound, "failure did not unwind from source scope");
    }

    {
        CCallStackDebugContext::CFrame outer(throwing, {"outer", {}, {}, "Object"});
        {
            LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(throwing);
            auto result = prepared_failure(throwing, calls);
            check(result.describeError() == outcome.describeError(), "scoped return lost context");
            {
                CCallStackDebugContext::CPropagationScope again(throwing,
                                                                ErrorPropagation::THROW_EXCEPTION);
                bool caught = false;
                try {
                    (void)prepared_failure(throwing, calls);
                } catch (const CSpecificException<CPreparedError>& exception) {
                    caught = exception.error().m_evidence == 42 &&
                             exception.error().describe() == outcome.describeError();
                    auto copied = exception;
                    check(&copied.error() == &exception.error(), "exception copied diagnostic");
                }
                check(caught, "source-site specific exception not caught");
            }
            check(throwing.propagation() == ErrorPropagation::RETURN_ERROR,
                  "nested mode was not restored");
        }
        check(throwing.propagation() == ErrorPropagation::THROW_EXCEPTION &&
                  !throwing.snapshot()->m_pInner,
              "outer mode or frame was lost");
    }
    check(!throwing.snapshot(), "exception leaked active frames");
    std::istringstream encoded("xy");
    check(readByte(encoded) == 'x' && readByte(encoded) == 'y',
          "throwing read consumed extra data");
    std::istringstream invalid("\x07");
    bool typed = false;
    try {
        (void)readBinaryBoolean(invalid, {}, "Enabled");
    } catch (const CSpecificException<CInvalidBooleanError>& exception) {
        typed = exception.error().m_stored == 7 &&
                exception.error().context()->m_fieldName == "Enabled";
    }
    check(typed, "Boolean error lost its concrete evidence");
    std::istringstream repaired("\x07");
    check(readBinaryBoolean(repaired, [](const CInvalidBoolean&) { return true; }),
          "throwing entry point bypassed recovery");
    std::istringstream invalid_length("\x80");
    std::istringstream invalid_length_result("\x80");
    const auto failure = tryReadWireString(invalid_length_result, 5);
    bool same = false;
    try {
        (void)readWireString(invalid_length, 5);
    } catch (const CException& exception) {
        same = exception.error().describe() == failure.describeError() &&
               exception.error().code() == failure.getError()->code();
    }
    check(same, "compound exception and result diagnostics differ");
    std::pmr::monotonic_buffer_resource resource;
    std::istringstream managed(std::string(1, '\x20') + std::string(32, 'x'));
    auto text = readWireString(managed, 32, std::pmr::string(&resource));
    check(text.size() == 32 && text.get_allocator().resource() == &resource,
          "throwing success lost allocator");
    std::ostringstream written;
    writeBinaryString(written, "abc");
    check(written.str() == std::string("\x03\0\0\0abc", 7), "throwing output changed bytes");
    CLimitedOutput throwing_sink(1);
    std::ostream limited(&throwing_sink);
    bool output_failed = false;
    try {
        writeWireString(limited, "abc");
    } catch (const CException& exception) {
        output_failed = exception.error().describe() ==
                        "Wire string output: string payload output: write failed";
    }
    check(output_failed && throwing_sink.data() == "\x03", "partial output failure changed");
#endif
}
void propagation_storage_contract() {
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
#else
    CCallStackDebugContext context;
#endif
    int calls = 0;
    CCallStackDebugContext::CFrame frame(context, {"outer"});
    {
        LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE((++calls, context));
        LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(context);
        {
            LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(context);
            check(context.propagation() == ErrorPropagation::RETURN_ERROR,
                  "nested return scope changed mode");
            check(context.snapshot()->m_operation == "outer", "return scope lost diagnostic frame");
        }
        check(context.propagation() == ErrorPropagation::RETURN_ERROR,
              "inner return scope changed mode on exit");
        const auto result = [&]() -> CResult<int> {
            LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(context);
            LO6RS_FAIL(context, CError("speculative failure"));
        }();
        check(result.encounteredError(), "scoped failure did not return an error");
    }
#if LO6RS_ENABLE_EXCEPTIONS
    check(calls == 1 && context.propagation() == ErrorPropagation::THROW_EXCEPTION,
          "scope did not evaluate once or restore throwing mode");
    try {
        LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(context);
        throw std::runtime_error("foreign exception");
    } catch (const std::runtime_error&) {
        check(context.propagation() == ErrorPropagation::THROW_EXCEPTION,
              "scope did not restore mode on exception unwinding");
    }
#else
    check(calls == 0 && context.propagation() == ErrorPropagation::RETURN_ERROR,
          "disabled scope evaluated its argument or changed propagation");
    // This identifier intentionally has no declaration: the macro must erase it.
    LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(nonexistent_context);
#endif
    check(context.snapshot()->m_operation == "outer",
          "return scope changed diagnostic context on exit");
}
void causal_diagnostics() {
    CCallStackDebugContext context;
    CCallStackDebugContext::CFrame outer(context, {"load resource"});
    std::istringstream invalid("\x07");
    const auto underlying = tryReadBinaryBoolean(invalid);
    const auto cause_ptr = underlying.shareError();
    auto report = [&](const std::shared_ptr<const CError>& cause) -> CResult<int> {
        LO6RS_FAIL(context, CError(ErrorCode::INPUT_FAILURE, "cannot load resource", cause));
    };
    const auto failure = report(cause_ptr);
    check(failure.getError()->cause() == underlying.getError() &&
              failure.getError()->shareCause() == cause_ptr,
          "cause identity was lost");
    check(failure.describeError() == "load resource: cannot load resource\nCaused by: Boolean "
                                     "[bytes consumed: 1]: invalid boolean",
          "causal diagnostic rendering changed");
    auto next = CResult<bool>::propagateFailure(failure);
    check(next.getError() == failure.getError() && next.getError()->cause() == cause_ptr.get(),
          "ordinary propagation invented a causal error");
    const auto copy = failure.getError()->withContext({"outer"});
    check(copy.shareCause() == cause_ptr && copy.describe().find("outer: load resource") == 0,
          "copy lost cause or context");
    std::weak_ptr<const CError> weak;
    {
        auto leaf = CResult<int>::failure(std::make_unique<CError>("leaf"));
        weak = leaf.shareError();
        CError middle(ErrorCode::INPUT_FAILURE, "middle", leaf.shareError());
        CError top(ErrorCode::INPUT_FAILURE, "top", std::make_shared<CError>(middle));
        check(top.describe() == "top\nCaused by: middle\nCaused by: leaf",
              "nested causal description failed");
        check(!weak.expired(), "cause expired while owned");
    }
    check(weak.expired(), "cause owner leaked");
#if LO6RS_ENABLE_EXCEPTIONS
    static_assert(!std::derived_from<CException, CError>);
    static_assert(!std::derived_from<CSpecificException<CError>, CError>);
    bool caught = false;
    try {
        CCallStackDebugContext::CPropagationScope mode(context, ErrorPropagation::THROW_EXCEPTION);
        (void)report(cause_ptr);
    } catch (const CSpecificException<CError>& exception) {
        caught = exception.error().cause() == cause_ptr.get() &&
                 exception.describe() == failure.describeError();
    }
    check(caught, "source-site exception lost causal diagnostic");
#endif
}
void result_contract() {
    const CError legacy("legacy");
    check(legacy.code() == ErrorCode::UNSPECIFIED, "legacy error category changed");
#if LO6RS_ENABLE_EXCEPTIONS
    check(valueOrThrow(CResult<int>{42}) == 42, "throwing wrapper lost value");
    const CResult<std::string> successful(std::string(128, 'a'));
    auto copied = valueOrThrow(successful);
    copied[0] = 'b';
    check(successful.value()[0] == 'a' && copied[0] == 'b', "optional wrapper modified success");
    std::pmr::monotonic_buffer_resource resource;
    std::pmr::string managed(128, 'x', &resource);
    auto preserved =
        serialization::detail::legacy_result_value(CResult<std::pmr::string>(std::move(managed)));
    check(preserved.size() == 128 && preserved.get_allocator().resource() == &resource,
          "legacy adapter lost string allocator");
    const auto inner = CResult<int>::failure(std::make_unique<CError>("failure"), {"inner"});
    const auto outer = CResult<int>::propagateFailure(inner, {"outer"});
    try {
        (void)serialization::detail::legacy_result_value(outer);
        check(false, "legacy failure returned a value");
    } catch (const CLegacyException& failure) {
        check(failure.shareError() == outer.shareError() &&
                  failure.describe() == outer.describeError() &&
                  inner.describeError() == "inner: failure",
              "legacy bridge changed source or lost outer frames");
    }
    // Legacy boundaries now retain the original typed diagnostic too.
    const auto typed = CResult<int, CPreparedError>::failure(std::make_unique<CPreparedError>());
    try {
        (void)serialization::detail::legacy_result_value(typed);
        check(false, "legacy typed failure returned a value");
    } catch (const CLegacyException& failure) {
        check(failure.shareError().get() == typed.getError(), "legacy diagnostic was sliced");
    }
    bool runtime_caught = false;
    try {
        throw CLegacyException("legacy runtime catch");
    } catch (const std::runtime_error& failure) {
        runtime_caught = std::string_view(failure.what()) == "legacy runtime catch";
    }
    check(runtime_caught, "legacy std::runtime_error catch contract changed");
    bool caught_bool = false;
    try {
        (void)valueOrThrow(CResult<int>::failure(
            std::make_unique<CError>(ErrorCode::INVALID_BOOLEAN, "invalid boolean")));
    } catch (const CSpecificException<CError>& failure) {
        caught_bool = failure.error().code() == ErrorCode::INVALID_BOOLEAN &&
                      std::string_view(failure.what()) == "invalid boolean";
    }
    check(caught_bool, "throwing wrapper lost error evidence");
#endif
}
void stream_index_results() {
    using Boundary = StreamBoundaryKind;
    using Scope = StreamBoundaryContext;
    check(tryRequireStreamRepresentation(StreamRepresentation::TEXT_COMPATIBLE,
                                         StreamDocumentKind::TEXT)
              .hasValue(),
          "text representation");
    check(
        tryRequireStreamRepresentation(StreamRepresentation::BINARY_ONLY, StreamDocumentKind::TEXT)
            .encounteredError(),
        "binary in text");
    check(tryRequireStreamRepresentation(StreamRepresentation::BINARY_ONLY,
                                         static_cast<StreamDocumentKind>(99))
              .encounteredError(),
          "invalid kind");
    check(tryValidateStreamBoundary({Boundary::FIXED_BYTES, 4}).hasValue(), "valid byte width");
    check(tryValidateStreamBoundary({Boundary::FIXED_BYTES, 0}).encounteredError(), "zero width");
    check(tryValidateStreamBoundary({Boundary::FIXED_BITS, 4, 4}).encounteredError(), "two widths");
    check(tryValidateStreamBoundary({Boundary::INTRINSIC, 4}).encounteredError(),
          "unexpected width");
    check(tryValidateStreamBoundary({static_cast<Boundary>(99)}).encounteredError(),
          "invalid boundary");
    check(tryRequireStreamBoundary({Boundary::DELEGATED}, Scope::PAYLOAD_FRAME).hasValue(),
          "bounded delegate");
    check(tryRequireStreamBoundary({Boundary::DELEGATED}, Scope::CONSECUTIVE_VALUES)
              .encounteredError(),
          "unbounded delegate");
    check(tryRequireStreamBoundary({Boundary::GRAMMAR_SEPARATOR}, Scope::GRAMMAR_SEPARATED)
              .hasValue(),
          "grammar boundary");
    check(tryRequireStreamBoundary({Boundary::REMAINING_EXTENT}, Scope::CONSECUTIVE_VALUES)
              .encounteredError(),
          "remaining extent");
    check(tryRequireStreamIndexBoundary({Boundary::SCHEMA_EXTENT}).encounteredError(),
          "schema index");
    check(tryRequireStreamIndexBoundary({Boundary::FIXED_BITS, {}, 4}).encounteredError(),
          "bit index");
    const std::pair<std::shared_ptr<const CStreamIndexCodec>, std::string> fixtures[] = {
        {little_endian_index32(), std::string("\xac\x02\0\0", 4)},
        {network_index32(), std::string("\0\0\x02\xac", 4)},
        {varuint_index(), std::string("\xac\x05", 2)},
        {decimal_index(), "684;"}};
    for (const auto& [codec_ptr, encoded] : fixtures) {
        std::ostringstream out;
        check(codec_ptr->tryWrite(out, 684).hasValue() && out.str() == encoded, "index wire bytes");
        std::istringstream in(encoded + "!");
        const auto result = codec_ptr->tryRead(in);
        check(result.hasValue() && result.value() == 684 && in.get() == '!', "index round trip");
        for (std::size_t i = 0; i < encoded.size(); ++i) {
            std::istringstream truncated(encoded.substr(0, i));
            auto failure = codec_ptr->tryRead(truncated);
            check(failure.encounteredError() &&
                      failure.describeError().find("stream index") != std::string::npos,
                  "index truncation context");
        }
        if constexpr (sizeof(std::size_t) > sizeof(std::uint32_t)) {
            std::ostringstream rejected;
            check(codec_ptr->tryWrite(rejected, static_cast<std::size_t>(UINT64_C(0x100000000)))
                          .encounteredError() &&
                      rejected.str().empty(),
                  "index overflow before output");
        }
        std::ostringstream failed_out;
        failed_out.setstate(std::ios::badbit);
        check(codec_ptr->tryWrite(failed_out, 1).encounteredError(), "index failed stream");
    }
    std::istringstream overlong(std::string("\x80\0", 2));
    check(varuint_index()->tryRead(overlong).encounteredError(), "noncanonical index");
    std::istringstream invalid_decimal("-1;");
    check(decimal_index()->tryRead(invalid_decimal).encounteredError(), "negative index");
    std::istringstream truncated("x");
    CCallStackDebugContext context;
    CCallStackDebugContext::CFrame frame(context, {"outer dictionary"});
    auto failed = little_endian_index32()->readImpl(truncated, context);
    check(failed.encounteredError() &&
              failed.describeError().find("outer dictionary: stream index") == 0,
          "index propagates caller context");
#if LO6RS_ENABLE_EXCEPTIONS
    bool caught = false;
    try {
        requireStreamIndexBoundary({Boundary::SCHEMA_EXTENT});
    } catch (const CSpecificException<CError>& error) {
        caught = error.describe() ==
                 tryRequireStreamIndexBoundary({Boundary::SCHEMA_EXTENT}).describeError();
    }
    check(caught, "boundary exception equivalence");
    caught = false;
    CCallStackDebugContext throw_context(ErrorPropagation::THROW_EXCEPTION);
    CCallStackDebugContext::CFrame throw_frame(throw_context, {"outer dictionary"});
    std::istringstream input("x");
    try {
        (void)little_endian_index32()->readImpl(input, throw_context);
    } catch (const CSpecificException<CError>& error) {
        caught = error.describe() == failed.describeError();
    }
    check(caught, "index exception equivalence");
#endif
}
} // namespace

int main(int argc, char** argv) {
    // A null failure owner would otherwise masquerade as success. Exercise
    // the invariant in a separate invocation without aborting the suite.
    if (argc == 2 && std::string_view(argv[1]) == "--null-error") {
        std::set_terminate([] { std::exit(EXIT_SUCCESS); });
        (void)CValueOrError<int>::failure(nullptr);
        return EXIT_FAILURE;
    }
    if (argc == 2 && std::string_view(argv[1]) == "--null-context-error") {
        std::set_terminate([] { std::exit(EXIT_SUCCESS); });
        (void)CValueOrError<int>::failure(nullptr, {"invalid"});
        return EXIT_FAILURE;
    }
    if (argc == 2 && std::string_view(argv[1]) == "--typed-null-error") {
        std::set_terminate([] { std::exit(EXIT_SUCCESS); });
        (void)CResult<int, CTrackedError>::failure(nullptr);
        return EXIT_FAILURE;
    }
    if (argc == 2 && std::string_view(argv[1]) == "--failed-value-access") {
        std::set_terminate([] { std::exit(EXIT_SUCCESS); });
        auto result = CResult<int>::failure(std::make_unique<CError>("failure"));
        (void)result.value();
        return EXIT_FAILURE;
    }
    if (argc == 2 && std::string_view(argv[1]) == "--invalid-error-access") {
        std::set_terminate([] { std::exit(EXIT_SUCCESS); });
        (void)CResult<int>::propagateFailure(CResult<int>{42});
        return EXIT_FAILURE;
    }
    if (argc == 2 && std::string_view(argv[1]) == "--invalid-propagation-context") {
        std::set_terminate([] { std::exit(EXIT_SUCCESS); });
        CCallStackDebugContext context(static_cast<ErrorPropagation>(-1));
        return EXIT_FAILURE;
    }
#if LO6RS_ENABLE_EXCEPTIONS
    if (argc == 2 && std::string_view(argv[1]) == "--invalid-propagation-scope") {
        std::set_terminate([] { std::exit(EXIT_SUCCESS); });
        CCallStackDebugContext context;
        CCallStackDebugContext::CPropagationScope scope(context, static_cast<ErrorPropagation>(-1));
        return EXIT_FAILURE;
    }
#else
    if (argc == 2 && std::string_view(argv[1]) == "--disabled-throw-context") {
        std::set_terminate([] { std::exit(EXIT_SUCCESS); });
        CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
        return EXIT_FAILURE;
    }
#endif
    typed_result_contract();
    ownership_contract();
    byte_and_fixed();
    varints();
    boolean_resolution();
    version_resolution();
    source_site_reporting();
    result_contract();
    causal_diagnostics();
    propagation_storage_contract();
    string_results();
    text_scalar_results();
    text_scalar_source_reporting();
    output_results();
    binary_scalar_results();
    scalar_composition_diagnostics();
    configurable_integer_results();
    stream_index_results();
    unicode_scalar_results();
    virtual_integer_results();
    virtual_boolean_results();
    text_output_results();
    quoted_results();
    text_name_results();
    quoted_and_name_source_reporting();
    address_identity_results();
    context_propagation();
    compound_propagation();
}
