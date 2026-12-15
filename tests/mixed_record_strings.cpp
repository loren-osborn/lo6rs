#include <lo6rs/stream/record_layout.hpp>
#include <iostream>
#include <source_location>

using namespace lo6rs::serialization;
namespace {
void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}
template <class Action>
void rejects(Action action, std::source_location where = std::source_location::current()) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("expected string error at " + std::to_string(where.line()));
}
class CConsecutiveInput final : public std::streambuf {
    std::string m_data;

public:
    explicit CConsecutiveInput(std::string data) : m_data(std::move(data)) {
        setg(m_data.data(), m_data.data(), m_data.data() + m_data.size());
    }
};
enum class Choice : std::uint8_t { FIRST = 1, SECOND = 2 };
// Use the existing public value extension point for a wider physical enum.
auto choiceCodec() {
    const auto wire = record_integer<std::uint16_t>(little_endian_integer());
    return CStreamRecordValue<Choice>{[wire](auto& in, Choice& value, const auto& c) {
                                          std::uint16_t bits{};
                                          wire.read(in, bits, c);
                                          if (bits != 1 && bits != 2)
                                              throw CLegacyException("unknown choice");
                                          value = static_cast<Choice>(bits);
                                      },
                                      [wire](auto& out, const Choice& value, const auto& c) {
                                          if (value != Choice::FIRST && value != Choice::SECOND)
                                              throw CLegacyException("unknown choice");
                                          wire.write(out, static_cast<std::uint16_t>(value), c);
                                      }};
}
struct CRecord {
    std::string m_plain;
    std::uint8_t m_separator{};
    std::string m_terminated;
    bool m_enabled{};
    Choice m_choice = Choice::FIRST;
    std::string m_tail;
    bool operator==(const CRecord&) const = default;
};
auto layout() {
    CStreamRecordLayout<CRecord> result;
    const auto le_ptr = little_endian_integer();
    result.constant("signature", std::uint32_t{0x42004100}, le_ptr)
        .string("plain", &CRecord::m_plain, length_prefixed_string(little_endian_index32()))
        .integer("separator", &CRecord::m_separator, le_ptr)
        .string("terminated", &CRecord::m_terminated,
                length_prefixed_terminated_string(little_endian_index32()))
        .value("enabled", &CRecord::m_enabled, record_boolean(integer_boolean(le_ptr, 1, 0, 0xff)))
        .value("choice", &CRecord::m_choice, choiceCodec())
        .string("tail", &CRecord::m_tail, terminated_string());
    return result;
}
void mixedRecord() {
    const auto codec = layout();
    const CRecord record{"abc", 0x7e, "abc", true, Choice::SECOND, ""};
    const unsigned char bytes[] = {0, 'A', 0, 'B', 3,   0,   0,   0, 'a',  'b', 'c', 0x7e,
                                   3, 0,   0, 0,   'a', 'b', 'c', 0, 0xff, 2,   0,   0};
    const std::string golden(reinterpret_cast<const char*>(bytes), sizeof(bytes));
    check(codec.encode(record) == golden, "mixed string golden bytes");
    check(codec.decode(golden) == record, "mixed record decode");
    CConsecutiveInput buffer(golden + golden + "!");
    std::istream in(&buffer);
    check(codec.readPrefix(in) == record && codec.readPrefix(in) == record && in.get() == '!',
          "nonseekable sibling boundary");
    for (std::size_t n = 0; n < golden.size(); ++n)
        rejects([&] { (void)codec.decode(std::string_view(golden).substr(0, n)); });
    for (const auto offset : {0u, 19u, 20u, 21u, 22u}) {
        auto bad = golden;
        bad[offset] = 3;
        rejects([&] { (void)codec.decode(bad); });
    }
    rejects([&] { (void)codec.decode(golden + "!"); });
    auto changed = codec.decode(golden);
    changed.m_terminated = "";
    changed.m_enabled = false;
    auto edited = golden.substr(0, 12) + std::string("\0\0\0\0\0\0\x02\0\0", 9);
    check(codec.encode(changed) == edited && codec.decode(edited) == changed,
          "semantic edit independently specified");
    changed.m_choice = static_cast<Choice>(3);
    rejects([&] { (void)codec.encode(changed); });
    CContext exact;
    exact.limits().m_maxString = 3;
    exact.limits().m_maxGraphBytes = golden.size();
    check(codec.encode(record, exact) == golden && codec.decode(golden, exact) == record,
          "exact mixed record limits");
    --exact.limits().m_maxGraphBytes;
    rejects([&] { (void)codec.encode(record, exact); });
    rejects([&] { (void)codec.decode(golden, exact); });
}
void directCodec() {
    CContext c;
    const auto codec_ptr = length_prefixed_terminated_string(little_endian_index32());
    const auto allow_ptr =
        length_prefixed_terminated_string(little_endian_index32(), EmbeddedNulPolicy::ALLOW);
    const std::string multibyte("\xc3\xa9", 2);
    const std::string expected("\x02\0\0\0\xc3\xa9\0", 7);
    c.limits().m_maxString = 2;
    c.limits().m_maxGraphBytes = expected.size();
    std::ostringstream out;
    codec_ptr->write(out, multibyte, c, {});
    check(out.str() == expected, "byte count, not code points");
    CConsecutiveInput buffer(expected + "!");
    std::istream in(&buffer);
    check(codec_ptr->read(in, c, {}) == multibyte && in.get() == '!', "exact direct budget");
    const std::string embedded("a\0", 2);
    const std::string embedded_bytes("\x02\0\0\0a\0\0", 7);
    std::ostringstream invalid;
    rejects([&] { codec_ptr->write(invalid, embedded, c, {}); });
    check(invalid.str().empty(), "invalid string wrote bytes");
    std::istringstream embedded_input(embedded_bytes);
    rejects([&] { (void)codec_ptr->read(embedded_input, c, {}); });
    std::ostringstream allowed;
    allow_ptr->write(allowed, embedded, c, {});
    std::istringstream allowed_input(embedded_bytes);
    check(allowed.str() == embedded_bytes && allow_ptr->read(allowed_input, c, {}) == embedded,
          "explicit embedded NUL policy");
    for (std::size_t n = 0; n < expected.size(); ++n) {
        std::istringstream truncated(expected.substr(0, n));
        rejects([&] { (void)codec_ptr->read(truncated, c, {}); });
    }
    std::istringstream oversized(std::string("\xff\xff\xff\xff", 4));
    rejects([&] { (void)codec_ptr->read(oversized, c, {}); });
    --c.limits().m_maxGraphBytes;
    std::istringstream short_budget(expected + "!");
    rejects([&] { (void)codec_ptr->read(short_budget, c, {}); });
    std::ostringstream short_output;
    rejects([&] { codec_ptr->write(short_output, multibyte, c, {}); });
    c.limits().m_maxGraphBytes = expected.size();
    --c.limits().m_maxString;
    std::istringstream long_input(expected);
    rejects([&] { (void)codec_ptr->read(long_input, c, {}); });
    rejects([&] { codec_ptr->write(invalid, multibyte, c, {}); });
    rejects([] { (void)length_prefixed_terminated_string({}); });
    rejects([] {
        (void)length_prefixed_terminated_string(little_endian_index32(),
                                                static_cast<EmbeddedNulPolicy>(99));
    });
    const auto var_ptr = length_prefixed_terminated_string(varuint_index());
    c.limits().m_maxString = 0;
    c.limits().m_maxGraphBytes = 2;
    std::ostringstream empty;
    var_ptr->write(empty, "", c, {});
    std::istringstream empty_input(empty.str() + "!");
    check(empty.str() == std::string(2, '\0') && var_ptr->read(empty_input, c, {}).empty() &&
              empty_input.get() == '!',
          "zero-length string still requires terminator");
}
} // namespace
int main() {
    try {
        mixedRecord();
        directCodec();
        std::cout << "mixed record strings passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
