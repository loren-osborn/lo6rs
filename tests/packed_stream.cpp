#include <lo6rs/stream/bit_record_values.hpp>
#include <lo6rs/stream/record_stream.hpp>
#include <lo6rs/serialization/record_layout.hpp>
#include <lo6rs/serialization/modes.hpp>
#include <lo6rs/reflection/variant.hpp>
#include <iostream>
#include <sstream>
#include <source_location>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
constexpr auto LSB = StreamBitOrder::LEAST_SIGNIFICANT_FIRST;
constexpr auto ZERO = StreamPaddingBit::ZERO;
void check(bool condition, std::source_location where = std::source_location::current()) {
    if (!condition)
        throw std::runtime_error("packed stream check failed at " + std::to_string(where.line()));
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("expected packed stream rejection");
}
using Command =
    std::variant<std::uint8_t, std::uint8_t, std::uint8_t, std::uint8_t, std::uint8_t, std::uint8_t,
                 std::uint8_t, std::uint8_t, std::uint8_t, std::uint8_t, std::string, std::uint8_t>;
// Deliberately not semantic ordinal order; 2 and 9 are distinct aliases of
// the same value shape. Code 15 is a zero-payload control.
constexpr std::array<std::uint64_t, 12> TAGS{9, 2, 11, 0, 5, 3, 8, 4, 6, 1, 7, 15};
auto tag_codec() {
    return bit_bounded_integer(CBitBoundedIntegerCodec<std::uint64_t>(0, 15));
}
template <std::size_t I> auto command_case() {
    if constexpr (I == 10)
        return bit_variant_case<I, Command>(
            TAGS[I], bit_aligned_value(record_string(terminated_string()), ZERO));
    else
        return bit_variant_case<I, Command>(
            TAGS[I],
            bit_bounded_integer(CBitBoundedIntegerCodec<std::uint8_t>(0, I == 11 ? 0 : 7)));
}
template <std::size_t... I> auto table(std::index_sequence<I...>) {
    return std::vector<CBitVariantCase<Command>>{command_case<I>()...};
}
auto command_value() {
    return bit_variant<Command>(tag_codec(), table(std::make_index_sequence<12>{}));
}
struct CRecord {
    Command m_command;
};
auto layout() {
    CStreamRecordLayout<CRecord> result;
    result.value(
        "command", [](auto& record) -> auto& { return record; },
        record_bit_group<CRecord>(LSB, ZERO,
                                  bit_member("opcode", &CRecord::m_command, command_value())));
    return result;
}
template <std::size_t... I> auto all_commands(std::index_sequence<I...>) {
    auto make = []<std::size_t J>(std::integral_constant<std::size_t, J>) {
        if constexpr (J == 10)
            return CRecord{Command(std::in_place_index<J>, "ab")};
        else
            return CRecord{
                Command(std::in_place_index<J>, static_cast<std::uint8_t>(J == 11 ? 0 : J % 8))};
    };
    return std::vector<CRecord>{make(std::integral_constant<std::size_t, I>{})...};
}
class CNonseekable : public std::streambuf {
    std::string m_bytes;

public:
    explicit CNonseekable(std::string bytes) : m_bytes(std::move(bytes)) {
        setg(m_bytes.data(), m_bytes.data(), m_bytes.data() + m_bytes.size());
    }
};
void stream_cases() {
    const auto records = all_commands(std::make_index_sequence<12>{});
    const auto codec = layout();
    const std::string golden("\x09\x12\x2b\x30\x45\x53\x68\x74\x06\x11\x07"
                             "ab\0\x0f",
                             15);
    check(encode_record_stream(records, codec) == golden);
    CNonseekable buffer(golden);
    std::istream input(&buffer);
    const auto decoded = read_records_to_eof(input, codec);
    check(decoded.size() == 12);
    for (std::size_t i = 0; i < decoded.size(); ++i)
        check(decoded[i].m_command == records[i].m_command);
    check(encode_record_stream(decoded, codec) == golden);
    auto edited = decoded;
    edited[0].m_command.emplace<0>(7);
    check(encode_record_stream(edited, codec) == std::string("\x79", 1) + golden.substr(1));
    for (auto invalid : {std::string("\x0a", 1), std::string("\x0c", 1), std::string("\x0d", 1),
                         std::string("\x0e", 1), std::string("\x87", 1), golden.substr(0, 12),
                         golden.substr(0, 13)}) {
        std::istringstream in(invalid);
        rejects([&] { (void)read_records_to_eof(in, codec); });
    }
    std::istringstream valid_prefix(golden.substr(0, 10));
    check(read_records_to_eof(valid_prefix, codec).size() == 10);
    std::istringstream empty("");
    check(read_records_to_eof(empty, codec).empty());
    CSerializationOptions limits;
    limits.limits().m_maxGraphBytes = golden.size();
    std::istringstream exact(golden);
    check(read_records_to_eof(exact, codec, limits).size() == 12);
    --limits.limits().m_maxGraphBytes;
    std::istringstream over_budget(golden);
    rejects([&] { (void)read_records_to_eof(over_budget, codec, limits); });
    rejects([&] { (void)encode_record_stream(records, codec, limits); });
    limits.limits().m_maxGraphBytes = golden.size();
    limits.limits().m_maxCollection = 11;
    std::istringstream too_many(golden);
    rejects([&] { (void)read_records_to_eof(too_many, codec, limits); });
    rejects([&] { (void)encode_record_stream(records, codec, limits); });
    CStreamRecordLayout<CRecord> zero;
    std::istringstream no_progress("!");
    rejects([&] { (void)read_records_to_eof(no_progress, zero); });
    rejects([&] { (void)encode_record_stream(records, zero); });
    auto invalid_table = table(std::make_index_sequence<12>{});
    invalid_table[1].m_tag = invalid_table[0].m_tag;
    rejects([&] { (void)bit_variant<Command>(tag_codec(), invalid_table); });
}
using Small = std::variant<std::uint8_t, std::string>;
struct CReflectedCommand : CObject {
    Small m_value{std::uint8_t{0}};
    LO6RS_DECLARE_CLASS(CReflectedCommand, CObject);
};
LO6RS_BEGIN_CLASS(CReflectedCommand, "Command")
LO6RS_PROPERTY(m_value, "Value", variant_type(integer_type<std::uint8_t>(0, 7), string_type()));
LO6RS_END_CLASS()
void reflected_variant() {
    auto value = bit_variant<Small>(
        tag_codec(), {bit_variant_case<0, Small>(
                          11, bit_bounded_integer(CBitBoundedIntegerCodec<std::uint8_t>(0, 7))),
                      bit_variant_case<1, Small>(
                          3, bit_aligned_value(record_string(terminated_string()), ZERO))});
    auto plan = CReflectedRecordLayout::forClass<CReflectedCommand>();
    plan.bitFields(LSB, ZERO, bit_field("m_value", value));
    CReflectedCommand source, target;
    source.m_value.emplace<1>("ab");
    const std::string golden("\x03"
                             "ab\0",
                             4);
    check(plan.encodeObject(source) == golden);
    std::istringstream good(golden);
    plan.readObject(good, golden.size(), target);
    check(target.m_value == source.m_value);
    source.m_value.emplace<0>(4);
    check(plan.encodeObject(source) == std::string("\x4b", 1));
    std::istringstream invalid(std::string("\x02", 1));
    rejects([&] { plan.readObject(invalid, 1, target); });
    check(target.m_value == Small(std::in_place_index<1>, "ab"));
}
} // namespace
int main() {
    stream_cases();
    reflected_variant();
    std::cout << "packed stream tests passed\n";
}
