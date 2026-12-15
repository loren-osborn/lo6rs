#include <lo6rs/stream/framed_values.hpp>
#include <lo6rs/stream/base64.hpp>
#include <lo6rs/stream/collections.hpp>
#include <lo6rs/stream/bit_frames.hpp>
#include <iostream>
#include <limits>

using namespace lo6rs::serialization;
namespace {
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

void composition() {
    const auto index_ptr = framed_index(network_index32(), base64_field(quoted_field()));
    check(index_ptr->representation() == StreamRepresentation::TEXT_COMPATIBLE &&
              index_ptr->boundaryContract().m_kind == StreamBoundaryKind::ENCLOSURE,
          "incorrect composed index contract");
    std::ostringstream out;
    index_ptr->write(out, 0);
    index_ptr->write(out, 5);
    index_ptr->write(out, UINT32_MAX);
    check(out.str() == "\"AAAAAA==\"\"AAAABQ==\"\"/////w==\"", "index golden bytes");
    std::istringstream in(out.str() + "!");
    check(index_ptr->read(in) == 0 && index_ptr->read(in) == 5 &&
              index_ptr->read(in) == UINT32_MAX && in.get() == '!',
          "consecutive indices");

    const auto string_ptr = length_prefixed_string(index_ptr);
    const CContext context;
    std::ostringstream strings;
    string_ptr->write(strings, "Hello", context, {});
    string_ptr->write(strings, "", context, {});
    check(strings.str() == "\"AAAABQ==\"Hello\"AAAAAA==\"", "string length golden bytes");
    std::istringstream string_input(strings.str() + "!");
    check(string_ptr->read(string_input, context, {}) == "Hello" &&
              string_ptr->read(string_input, context, {}).empty() && string_input.get() == '!',
          "framed string length roundtrip");
    check(string_ptr->representation() == StreamRepresentation::BINARY_ONLY,
          "raw string bytes are not guaranteed text-compatible");

    const auto collection_ptr = counted_collection(index_ptr);
    std::ostringstream count;
    collection_ptr->beginWrite(count, 5, context);
    check(count.str() == "\"AAAABQ==\"", "collection count golden bytes");
    std::istringstream count_input(count.str() + "!");
    check(collection_ptr->beginRead(count_input, context) == 5 && count_input.get() == '!',
          "collection count consumed following data");

    for (const auto order :
         {StreamBitOrder::MOST_SIGNIFICANT_FIRST, StreamBitOrder::LEAST_SIGNIFICANT_FIRST}) {
        const CBitLengthFrame frame(index_ptr, order, StreamPaddingBit::ZERO);
        std::ostringstream bits;
        frame.write(bits, context, 3, [](CBitWriter& writer) {
            check(writer.writeBits(6, 3, StreamValueBitOrder::MOST_SIGNIFICANT_FIRST) ==
                      StreamBitError::NONE,
                  "bit payload write");
        });
        const auto packed = order == StreamBitOrder::MOST_SIGNIFICANT_FIRST ? 0xc0 : 0x03;
        check(bits.str() == std::string("\"AAAAAw==\"") + static_cast<char>(packed),
              "framed bit length golden bytes");
        std::istringstream bit_input(bits.str() + "!");
        frame.read(bit_input, context, [](CBitReader& reader) {
            std::uint64_t value = 0;
            check(reader.readBits(value, 3, StreamValueBitOrder::MOST_SIGNIFICANT_FIRST) ==
                          StreamBitError::NONE &&
                      value == 6,
                  "bit payload read");
        });
        check(bit_input.get() == '!', "bit frame consumed following data");
    }

    const auto nested_ptr = framed_index(index_ptr, length_framed_field(decimal_index()));
    std::ostringstream nested;
    nested_ptr->write(nested, 5);
    check(nested.str() == "10;\"AAAABQ==\"", "nested index golden bytes");
    std::istringstream nested_input(nested.str() + "!");
    check(nested_ptr->read(nested_input) == 5 && nested_input.get() == '!', "nested index read");
    const auto binary_ptr = framed_index(network_index32(), quoted_field());
    check(binary_ptr->representation() == StreamRepresentation::BINARY_ONLY,
          "ordinary framing cannot turn binary bytes into text");
    const auto decimal_ptr = framed_index(decimal_index(), quoted_field());
    check(decimal_ptr->representation() == StreamRepresentation::TEXT_COMPATIBLE,
          "text framing lost text capability");
}

class CInvalidIndex final : public stream_detail::CLegacyIndexCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::FIXED_BITS, std::nullopt, 5};
    }
    void write(std::ostream&, std::size_t) const override {}
    std::size_t read(std::istream&) const override {
        return 0;
    }
};

void errors() {
    const auto frame_ptr = base64_field(quoted_field());
    rejects([&] { (void)framed_index(nullptr, frame_ptr); }, "null index");
    rejects([] { (void)framed_index(network_index32(), nullptr); }, "null frame");
    rejects([] { (void)framed_index(network_index32(), positional_field()); }, "unbounded frame");
    rejects([&] { (void)framed_index(network_index32(), frame_ptr, 0); }, "zero budget");
    rejects([&] { (void)framed_index(std::make_shared<CInvalidIndex>(), frame_ptr); },
            "bit-only inner index");
    const auto index_ptr = framed_index(network_index32(), frame_ptr, 8);
    for (const char* malformed_ptr : {"\"AAAABQ=\"", "\"AAAA\"", "\"AAAABQA=\"", "\"AAAABQ=="}) {
        std::istringstream in(malformed_ptr);
        rejects([&] { (void)index_ptr->read(in); }, "malformed index accepted");
    }
    const auto limited_ptr = framed_index(network_index32(), frame_ptr, 7);
    std::ostringstream out;
    out << '!';
    rejects([&] { limited_ptr->write(out, 5); }, "write budget ignored");
    check(out.str() == "!", "failed index published bytes");
    std::istringstream in("\"AAAABQ==\"");
    rejects([&] { (void)limited_ptr->read(in); }, "read budget ignored");
    if constexpr (sizeof(std::size_t) > sizeof(std::uint32_t)) {
        rejects([&] { index_ptr->write(out, std::numeric_limits<std::size_t>::max()); },
                "index overflow accepted");
        check(out.str() == "!", "overflow published bytes");
    }
    auto string_ptr = length_prefixed_string(index_ptr);
    CContext context;
    context.limits().m_maxString = 4;
    std::istringstream oversized("\"AAAABQ==\"Hello");
    rejects([&] { (void)string_ptr->read(oversized, context, {}); }, "string limit ignored");
    std::istringstream truncated("\"AAAABQ==\"Hell");
    rejects([&] { (void)string_ptr->read(truncated, {}, {}); }, "truncated string accepted");
}
} // namespace

int main() {
    try {
        composition();
        errors();
        std::cout << "framed index tests passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
