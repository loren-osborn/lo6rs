#include <lo6rs/stream/unicode.hpp>
#include <lo6rs/stream/framed_values.hpp>
#include <lo6rs/stream/base64.hpp>
#include <iostream>

using namespace lo6rs::serialization;
namespace {
void check(bool condition, const char* message_ptr) {
    if (!condition)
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
constexpr auto UTF8 = StreamCharacterEncoding::UTF8;
constexpr auto LE = StreamCharacterEncoding::UTF16_LE;
constexpr auto BE = StreamCharacterEncoding::UTF16_BE;
constexpr auto BYTES = StreamCharacterLengthUnit::BYTES;
constexpr auto UNITS = StreamCharacterLengthUnit::CODE_UNITS;
constexpr auto SCALARS = StreamCharacterLengthUnit::SCALAR_VALUES;
const std::string SAMPLE = "A\xe2\x82\xac\xf0\x9f\x98\x80";
void golden() {
    const CContext context;
    const CStreamStringServices services;
    const std::string le("A\0\xac\x20\x3d\xd8\0\xde", 8);
    const std::string be("\0A\x20\xac\xd8\x3d\xde\0", 8);
    for (const auto encoding : {UTF8, LE, BE}) {
        for (const auto unit : {BYTES, UNITS, SCALARS}) {
            const auto codec_ptr = unicode_length_string(decimal_index(), encoding, unit);
            const auto payload = encoding == UTF8 ? SAMPLE : encoding == LE ? le : be;
            const auto prefix = unit == SCALARS                     ? "3;"
                                : unit == UNITS && encoding != UTF8 ? "4;"
                                                                    : "8;";
            std::ostringstream out;
            codec_ptr->write(out, SAMPLE, context, services);
            codec_ptr->write(out, "", context, services);
            check(out.str() == prefix + payload + "0;", "Unicode count golden bytes");
            std::istringstream in(out.str() + "!");
            check(codec_ptr->read(in, context, services) == SAMPLE &&
                      codec_ptr->read(in, context, services).empty() && in.get() == '!',
                  "consecutive Unicode strings");
            std::ostringstream result_out;
            check(codec_ptr->tryWrite(result_out, SAMPLE, context).hasValue(), "result write");
            check(result_out.str() == prefix + payload, "result golden bytes");
            std::istringstream result_in(result_out.str() + "!");
            const auto decoded = codec_ptr->tryRead(result_in, context);
            check(decoded.hasValue() && decoded.value() == SAMPLE && result_in.get() == '!',
                  "result extent and value");
            const auto expected_boundary = unit == BYTES   ? StreamBoundaryKind::BYTE_LENGTH_PREFIX
                                           : unit == UNITS ? StreamBoundaryKind::CODE_UNIT_COUNT
                                                           : StreamBoundaryKind::SCALAR_VALUE_COUNT;
            check(codec_ptr->boundaryContract().m_kind == expected_boundary,
                  "explicit count boundary");
            require_stream_boundary(codec_ptr->boundaryContract(),
                                    StreamBoundaryContext::CONSECUTIVE_VALUES);
            if (unit != BYTES)
                rejects([&] { require_stream_index_boundary(codec_ptr->boundaryContract()); },
                        "character count is not an index boundary");
            check(codec_ptr->representation() == StreamRepresentation::BINARY_ONLY,
                  "raw Unicode is not necessarily text-safe");
        }
    }
    const auto count_ptr = framed_index(network_index32(), base64_field(quoted_field()));
    const auto codec_ptr = unicode_length_string(count_ptr, BE, SCALARS);
    std::ostringstream out;
    codec_ptr->write(out, SAMPLE, context, services);
    check(out.str() == "\"AAAAAw==\"" + be, "composed Unicode count");
    std::istringstream in(out.str());
    check(codec_ptr->read(in, context, services) == SAMPLE, "composed Unicode read");
}
void scalar_boundaries() {
    for (const auto encoding : {UTF8, LE, BE}) {
        for (const char32_t value : {U'\0', U'\x7f', U'\x80', U'\x7ff', U'\x800', U'\xd7ff',
                                     U'\xe000', U'\xffff', U'\x10000', U'\x10ffff'}) {
            std::ostringstream out;
            write_unicode_scalar(out, encoding, value);
            std::istringstream in(out.str() + "!");
            auto remaining = out.str().size();
            check(read_unicode_scalar(in, encoding, remaining) == value && remaining == 0 &&
                      in.get() == '!',
                  "scalar roundtrip and exact extent");
        }
        for (const char32_t value : {static_cast<char32_t>(0xd800), static_cast<char32_t>(0xdfff),
                                     static_cast<char32_t>(0x110000)}) {
            std::ostringstream out;
            rejects([&] { write_unicode_scalar(out, encoding, value); }, "invalid scalar write");
            check(out.str().empty(), "invalid scalar must not publish bytes");
        }
    }
}
void errors() {
    CContext context;
    const CStreamStringServices services;
    const auto codec_ptr = unicode_length_string(decimal_index(), UTF8, BYTES);
    for (const std::string& bad :
         {std::string("\xc0\x80"), std::string("\xe0\x80\x80"), std::string("\xed\xa0\x80"),
          std::string("\xf4\x90\x80\x80"), std::string("\x80"), std::string("\xf5\x80\x80\x80"),
          std::string("\xe2"), std::string("\xe2!\xac")}) {
        std::ostringstream out;
        rejects([&] { codec_ptr->write(out, bad, context, services); }, "invalid UTF-8 write");
        check(out.str().empty(), "invalid source must not publish prefix");
        std::istringstream in(std::to_string(bad.size()) + ";" + bad + "!");
        rejects([&] { static_cast<void>(codec_ptr->read(in, context, services)); },
                "invalid UTF-8 read");
    }
    std::ostringstream result_out;
    check(codec_ptr->tryWrite(result_out, "\xe2", context).encounteredError() &&
              result_out.str().empty(),
          "result malformed source is not published");
    std::istringstream result_split("1;\xe2!");
    check(codec_ptr->tryRead(result_split, context).encounteredError() && result_split.get() == '!',
          "result malformed extent leaves following field alone");
    std::istringstream split("1;\xe2!");
    rejects([&] { static_cast<void>(codec_ptr->read(split, context, services)); },
            "split UTF-8 extent");
    check(split.get() == '!', "do not consume next field at byte boundary");
    const auto utf16_ptr = unicode_length_string(decimal_index(), BE, UNITS);
    std::istringstream high(std::string("1;\xd8\x00!", 5));
    rejects([&] { static_cast<void>(utf16_ptr->read(high, context, services)); },
            "split surrogate pair");
    check(high.get() == '!', "do not consume next field at code unit boundary");
    std::istringstream low(std::string("1;\xdc\x00", 4));
    rejects([&] { static_cast<void>(utf16_ptr->read(low, context, services)); },
            "isolated low surrogate");
    std::istringstream wrong(std::string("2;\xd8\x00\x00"
                                         "A",
                                         6));
    rejects([&] { static_cast<void>(utf16_ptr->read(wrong, context, services)); },
            "invalid surrogate pair");
    const auto bytes_ptr = unicode_length_string(decimal_index(), LE, BYTES);
    std::istringstream odd("1;!");
    rejects([&] { static_cast<void>(bytes_ptr->read(odd, context, services)); },
            "odd UTF-16 extent");
    check(odd.get() == '!', "odd extent rejected before payload");
    context.limits().m_maxString = 3;
    std::ostringstream out;
    rejects([&] { utf16_ptr->write(out, SAMPLE, context, services); }, "semantic byte limit write");
    check(out.str().empty(), "limit before publication");
    std::istringstream too_long(std::string("2;\xd8\x3d\xde\x00", 6));
    rejects([&] { static_cast<void>(utf16_ptr->read(too_long, context, services)); },
            "semantic byte limit read");
    context.limits().m_maxString = 100;
    context.limits().m_maxGraphBytes = 3;
    rejects([&] { utf16_ptr->write(out, SAMPLE, context, services); }, "wire byte limit write");
    std::istringstream budget(std::string("2;\xd8\x3d\xde\x00", 6));
    rejects([&] { static_cast<void>(utf16_ptr->read(budget, context, services)); },
            "wire byte limit read");
    rejects([&] { static_cast<void>(unicode_length_string({}, UTF8, BYTES)); },
            "missing count codec");
    rejects(
        [&] {
            static_cast<void>(unicode_length_string(
                decimal_index(), static_cast<StreamCharacterEncoding>(99), BYTES));
        },
        "invalid encoding");
    rejects(
        [&] {
            static_cast<void>(unicode_length_string(decimal_index(), UTF8,
                                                    static_cast<StreamCharacterLengthUnit>(99)));
        },
        "invalid length unit");
    context.limits().m_maxGraphBytes = 100;
    const std::string exact("\xef\xbb\xbf"
                            "e\xcc\x81\0",
                            7);
    const auto exact_ptr = unicode_length_string(decimal_index(), LE, SCALARS);
    std::ostringstream exact_out;
    exact_ptr->write(exact_out, exact, context, services);
    std::istringstream exact_in(exact_out.str());
    check(exact_ptr->read(exact_in, context, services) == exact,
          "BOM scalar, combining sequence and embedded NUL preserved");
    context.limits().m_maxString = 0;
    context.limits().m_maxGraphBytes = 0;
    std::ostringstream empty;
    exact_ptr->write(empty, "", context, services);
    std::istringstream empty_in(empty.str() + "!");
    check(empty.str() == "0;" && exact_ptr->read(empty_in, context, services).empty() &&
              empty_in.get() == '!',
          "empty with zero budgets");
    context.limits().m_maxString = 100;
    context.limits().m_maxGraphBytes = 100;
    const std::string binary("\xff\0", 2);
    std::ostringstream legacy;
    length_prefixed_string(decimal_index())->write(legacy, binary, context, services);
    std::istringstream legacy_in(legacy.str());
    check(length_prefixed_string(decimal_index())->read(legacy_in, context, services) == binary,
          "legacy raw byte preservation");
}
} // namespace
int main() {
    try {
        golden();
        scalar_boundaries();
        errors();
        std::cout << "Unicode string tests passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
