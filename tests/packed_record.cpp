#include <lo6rs/serialization/record_layout.hpp>
#include <lo6rs/serialization/modes.hpp>
#include <sstream>
#include <source_location>
#include <iostream>
#include <cmath>
#include <limits>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
constexpr auto LSB = StreamBitOrder::LEAST_SIGNIFICANT_FIRST;
constexpr auto MSB = StreamBitOrder::MOST_SIGNIFICANT_FIRST;
constexpr auto ZERO = StreamPaddingBit::ZERO;
constexpr auto FIXED = BoundedBitEncoding::FIXED_WIDTH;
constexpr auto COMPACT = BoundedBitEncoding::COMPACT_LOW_PREFIX;
void check(bool condition, std::source_location where = std::source_location::current()) {
    if (!condition)
        throw std::runtime_error("packed record check failed at " + std::to_string(where.line()));
}
template <class F>
void rejects(F action, std::source_location where = std::source_location::current()) {
    try {
        action();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("expected packed record rejection at " + std::to_string(where.line()));
}
class CNonseekable final : public std::streambuf {
    std::string m_data;

public:
    explicit CNonseekable(std::string bytes) : m_data(std::move(bytes)) {
        setg(m_data.data(), m_data.data(), m_data.data() + m_data.size());
    }
};
struct CPacked : CObject {
    int m_index = 2, m_marker = 1, m_constant = -7;
    std::uint16_t m_word = 0x1234;
    std::string m_name = "xy";
    int m_tail = 5;
    LO6RS_DECLARE_CLASS(CPacked, CObject);
};
LO6RS_BEGIN_CLASS(CPacked, "Packed")
LO6RS_PROPERTY(m_index, "Index", integer_type<int>(0, 20));
LO6RS_PROPERTY(m_marker, "Marker", integer_type<int>(0, 1));
LO6RS_PROPERTY(m_constant, "Constant", integer_type<int>());
LO6RS_PROPERTY(m_word, "Word", integer_type<std::uint16_t>());
LO6RS_PROPERTY(m_name, "Name", string_type());
LO6RS_PROPERTY(m_tail, "Tail", integer_type<int>(0, 7));
LO6RS_PROFILE("fixed", "Fixed",
              {{"m_index", "Index"},
               {"m_marker", "Marker"},
               {"m_constant", "Constant"},
               {"m_word", "Word"},
               {"m_name", "Name"},
               {"m_tail", "Tail"}});
LO6RS_PROFILE("compact", "Compact",
              {{"m_index", "Index"},
               {"m_marker", "Marker"},
               {"m_constant", "Constant"},
               {"m_word", "Word"},
               {"m_name", "Name"},
               {"m_tail", "Tail"}});
LO6RS_END_CLASS()
struct CFacts {
    int m_slotCount;
    BoundedBitEncoding m_encoding;
};
CSerializationOptions options(int slots, BoundedBitEncoding encoding) {
    CSerializationOptions result;
    result.select(CPacked::GetStaticClassInfo(), encoding == FIXED ? "fixed" : "compact");
    result.formatState() = CFacts{slots, encoding};
    return result;
}
auto index_value(BoundedBitEncoding expected) {
    return bit_bounded_integer_from<int>([expected](const CContext& c) {
        const auto* facts_ptr = memory::any_cast<CFacts>(&c.formatState());
        if (!facts_ptr || facts_ptr->m_slotCount < 1 || facts_ptr->m_slotCount > 21 ||
            facts_ptr->m_encoding != expected)
            throw CLegacyException("missing or incompatible historical slot facts");
        return CBitBoundedIntegerCodec<int>(0, facts_ptr->m_slotCount - 1, expected);
    });
}
auto small(int maximum) {
    return bit_bounded_integer(CBitBoundedIntegerCodec<int>(0, maximum));
}
CReflectedRecordLayout layout(const CSerializationOptions& opts, BoundedBitEncoding encoding,
                              StreamBitOrder packing = LSB) {
    auto result = CReflectedRecordLayout::forContextualClass<CPacked>(opts);
    result.bitFields(
        packing, ZERO, bit_field("Index", index_value(encoding)),
        bit_field("Constant", bit_bounded_integer(CBitBoundedIntegerCodec<int>(-7, -7))),
        bit_field("Marker", small(1)),
        bit_field("Word",
                  bit_aligned_value(record_integer<std::uint16_t>(little_endian_integer()), ZERO)),
        bit_field("Name", bit_aligned_value(record_string(terminated_string()), ZERO)),
        bit_field("Tail", small(7)));
    return result;
}
std::string golden(unsigned first, unsigned tail = 5) {
    const unsigned char bytes[]{static_cast<unsigned char>(first), 0x34, 0x12, 'x', 'y', 0,
                                static_cast<unsigned char>(tail)};
    return {reinterpret_cast<const char*>(bytes), sizeof(bytes)};
}
void exercise() {
    CPacked source;
    const auto fixed = options(6, FIXED);
    const auto compact = options(6, COMPACT);
    auto fixed_layout = layout(fixed, FIXED).prepare();
    auto compact_layout = layout(compact, COMPACT).prepare();
    check(fixed_layout->encodeObject(source, fixed) == golden(0x0a));
    check(compact_layout->encodeObject(source, compact) == golden(0x06));
    check(layout(compact, COMPACT, MSB).encodeObject(source, compact) == golden(0x60, 0xa0));
    check(!compact_layout->binaryDescription());
    for (const auto& [plan_ptr, opts, bytes] :
         {std::tuple{fixed_layout, fixed, golden(0x0a)},
          std::tuple{compact_layout, compact, golden(0x06)}}) {
        CPacked target;
        target.m_index = 0;
        target.m_name = "previous";
        CNonseekable buffer(bytes + "!");
        std::istream input(&buffer);
        plan_ptr->readObject(input, bytes.size(), target, opts);
        check(target.m_index == 2 && target.m_name == "xy" && target.m_word == 0x1234 &&
              target.m_marker == 1 && target.m_constant == -7 && target.m_tail == 5 &&
              input.get() == '!');
        target.m_index = 3;
        const auto edited = plan_ptr->encodeObject(target, opts);
        check(edited == golden(opts.knowledge().m_profiles.at(
                                   CClassReference(&CPacked::GetStaticClassInfo())) == "fixed"
                                   ? 0x0b
                                   : 0x07));
        for (std::size_t n = 0; n < bytes.size(); ++n) {
            std::istringstream truncated(bytes.substr(0, n));
            rejects([&] { plan_ptr->readObject(truncated, bytes.size(), target, opts); });
            check(target.m_index == 3 && target.m_name == "xy" && target.m_word == 0x1234);
        }
        auto bad = bytes;
        bad[0] = static_cast<char>(static_cast<unsigned char>(bad[0]) | 0x80u);
        std::istringstream invalid(bad);
        rejects([&] { plan_ptr->readObject(invalid, bad.size(), target, opts); });
        check(target.m_index == 3);
        std::istringstream extra(bytes + "!");
        rejects([&] { plan_ptr->readObject(extra, bytes.size() + 1, target, opts); });
        auto limited = opts;
        limited.limits().m_maxGraphBytes = bytes.size() - 1;
        rejects([&] { (void)plan_ptr->encodeObject(source, limited); });
        limited = opts;
        limited.limits().m_maxString = 1;
        rejects([&] { (void)plan_ptr->encodeObject(source, limited); });
        std::istringstream long_name(bytes);
        rejects([&] { plan_ptr->readObject(long_name, bytes.size(), target, limited); });
        check(target.m_index == 3 && target.m_name == "xy");
        auto absent = opts;
        absent.formatState().reset();
        rejects([&] { (void)plan_ptr->encodeObject(source, absent); });
    }
    rejects([&] { (void)compact_layout->encodeObject(source, fixed); });
    auto wrong = compact;
    wrong.formatState() = CFacts{6, FIXED};
    rejects([&] { (void)compact_layout->encodeObject(source, wrong); });
    auto count21 = options(21, FIXED), count3 = options(3, FIXED), singleton = options(1, FIXED);
    check(fixed_layout->encodeObject(source, count21) == golden(0x22));
    check(fixed_layout->encodeObject(source, count3) == golden(0x06));
    rejects([&] { (void)fixed_layout->encodeObject(source, singleton); });
    source.m_index = 0;
    check(fixed_layout->encodeObject(source, singleton) == golden(0x01));
    source.m_constant = -6;
    rejects([&] { (void)fixed_layout->encodeObject(source, singleton); });
    CPacked invalid_target;
    std::istringstream unused(golden(0x0e));
    rejects([&] { fixed_layout->readObject(unused, 7, invalid_target, fixed); });
    check(invalid_target.m_index == 2);
}
struct CDependent : CObject {
    int m_count = 6, m_index = 2;
    std::uint8_t m_padding = 7;
    LO6RS_DECLARE_CLASS(CDependent, CObject);
};
LO6RS_BEGIN_CLASS(CDependent, "Dependent")
LO6RS_PROPERTY(m_count, "Count", integer_type<int>(1, 7));
LO6RS_PROPERTY(m_index, "Index", integer_type<int>(0, 6));
LO6RS_PROPERTY(m_padding, "Padding", integer_type<std::uint8_t>());
LO6RS_END_CLASS()
void dependent_padding() {
    const auto index = bit_field_from<int>("m_index", [](const auto& values, const CContext&) {
        const auto count = values.template get<int>("m_count");
        if (count < 1 || count > 7)
            throw CLegacyException("invalid dependent count");
        return bit_bounded_integer(CBitBoundedIntegerCodec<int>(0, count - 1, COMPACT));
    });
    auto plan = CReflectedRecordLayout::forClass<CDependent>();
    plan.bitFields(LSB, ZERO, bit_field("m_count", small(7)), index,
                   bit_field("m_padding", bit_padding_bits()));
    // count 6 (3 bits), index 2 (short prefix 2 bits), padding 7 (3 bits).
    const std::string golden("\xf6", 1);
    CDependent source, target;
    target.m_index = 0;
    check(plan.encodeObject(source) == golden);
    std::istringstream input(golden + "!");
    plan.readObject(input, 1, target);
    check(target.m_count == 6 && target.m_index == 2 && target.m_padding == 7 &&
          input.get() == '!');
    check(plan.encodeObject(target) == golden);
    source.m_padding = 8;
    rejects([&] { (void)plan.encodeObject(source); });
    auto invalid = CReflectedRecordLayout::forClass<CDependent>();
    invalid.bitFields(LSB, ZERO, index, bit_field("m_count", small(7)),
                      bit_field("m_padding", bit_padding_bits()));
    std::istringstream wrong(golden);
    rejects([&] { invalid.readObject(wrong, 1, target); });
    check(target.m_index == 2 && target.m_padding == 7);
}
// An exact biased integer-valued float needs no new general quantizer.
// This neutral policy is consumer composition, not a default float codec.
CBitRecordValue<float> biased_float(bool quantize_bool) {
    const auto physical = bit_bounded_integer(CBitBoundedIntegerCodec<int>(-190, 833));
    return {[physical](auto& in, float& value, const CContext& c) {
                int integer{};
                physical.read(in, integer, c);
                value = static_cast<float>(integer);
            },
            [physical, quantize_bool](auto& out, const float& value, const CContext& c) {
                if (!std::isfinite(value))
                    throw CLegacyException("nonfinite biased value");
                const auto integer = quantize_bool ? std::round(value) : value;
                if (integer < -190 || integer > 833 || std::trunc(integer) != integer)
                    throw CLegacyException("nonrepresentable biased value");
                physical.write(out, static_cast<int>(integer), c);
            }};
}
void biased_example() {
    struct CNumber {
        float m_value;
    };
    const auto layout = [](bool quantize_bool) {
        CStreamRecordLayout<CNumber> result;
        result.value(
            "biased", [](auto& record) -> auto& { return record; },
            record_bit_group<CNumber>(
                LSB, ZERO, bit_member("value", &CNumber::m_value, biased_float(quantize_bool))));
        return result;
    };
    const auto exact = layout(false);
    check(exact.encode({-190}) == std::string("\0\0", 2));
    check(exact.encode({833}) == std::string("\xff\x03", 2));
    check(exact.decode(std::string("\xff\x03", 2)).m_value == 833);
    check(exact.encode({0}) == std::string("\xbe\0", 2));
    for (const auto value : {-191.0f, 834.0f, 0.5f, std::numeric_limits<float>::infinity(),
                             std::numeric_limits<float>::quiet_NaN()})
        rejects([&] { (void)exact.encode({value}); });
    const auto rounded = layout(true);
    check(rounded.encode({0.5f}) == std::string("\xbf\0", 2));
    check(rounded.encode({-0.5f}) == std::string("\xbd\0", 2));
    rejects([&] { (void)rounded.encode({833.5f}); });
}
void binding_errors() {
    auto builder = CReflectedRecordLayout::forClass<CPacked>();
    rejects([&] {
        builder.bitFields(LSB, ZERO, bit_field("m_index", small(7)),
                          bit_field("m_index", small(7)));
    });
    rejects([&] {
        builder.bitFields(LSB, ZERO, bit_field("m_index", small(7)),
                          bit_field("missing", small(7)));
    });
    rejects([&] { builder.bitFields(LSB, ZERO, bit_field("m_word", small(7))); });
    rejects([&] {
        builder.bitFields(static_cast<StreamBitOrder>(99), ZERO, bit_field("m_index", small(7)));
    });
    auto text = CReflectedRecordLayout::forClass<CPacked>();
    text.sequenceFields<CText>();
    rejects([&] { text.bitFields(LSB, ZERO, bit_field("m_index", small(7))); });
    builder.bitFields(LSB, ZERO, bit_field("m_index", small(7)));
    rejects([&] { builder.sequenceFields<CText>(); });
    rejects([&] { builder.textDelimitedFields('[', ']', ';'); });
    rejects([&] { builder.value("m_index", record_integer<int>(little_endian_integer())); });
    rejects([&] { (void)builder.prepare(); });
}
} // namespace
int main() {
    exercise();
    binding_errors();
    dependent_padding();
    biased_example();
    std::cout << "packed record tests passed\n";
}
