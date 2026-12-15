#include <lo6rs/stream/array_transforms.hpp>
#include <lo6rs/stream/byte_regions.hpp>
#include <lo6rs/stream/checksum_fields.hpp>
#include <lo6rs/stream/record_layout.hpp>
#include <lo6rs/stream/base64.hpp>
#include <iostream>

namespace lo6rs_test_transform_framing {
using namespace lo6rs::serialization;
namespace {
void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("expected framing rejection");
}
void rearrange() {
    CContext context;
    const std::string original = "aA1!bB2@cC3#dD4$";
    const std::string planar = "abcdABCD1234!@#$";
    const CByteTransformPipeline dense(16, {{planar_byte_transform({2, 2, 4, 1}), 16}});
    check(dense.encode(original, context) == planar && dense.decode(planar, context) == original,
          "dense planar fixture");
    const CByteTransformPipeline padded(
        20, {{planar_byte_transform({2, 2, 4, 1, 10, {3, 0, 2, 1}}), 20}});
    const std::string strided = "aA1!bB2@pqcC3#dD4$rs";
    const std::string permuted = "!@#$abcd1234ABCDpqrs";
    check(padded.encode(strided, context) == permuted &&
              padded.decode(permuted, context) == strided,
          "padded permutation fixture");
    const CByteTransformPipeline words(8, {{planar_byte_transform({1, 2, 2, 2}), 8}});
    check(words.encode("ab12cd34", context) == "abcd1234" &&
              words.decode("abcd1234", context) == "ab12cd34",
          "multibyte elements");
    const CByteTransformPipeline empty(0, {{planar_byte_transform({0, 2, 4, 1}), 0}});
    check(empty.encode("", context).empty() && empty.decode("", context).empty(), "zero rows");
    const CByteTransformPipeline combined(
        16, {{planar_byte_transform({2, 2, 4, 1}), 16}, {modular_byte_delta({4, 8, 12}), 16}});
    const std::string expected("a\x01\x01\x01"
                               "A\x01\x01\x01"
                               "1\x01\x01\x01"
                               "!\x1f\xe3\x01",
                               16);
    check(combined.encode(original, context) == expected &&
              combined.decode(expected, context) == original,
          "plane-specific predictor reset");
    rejects([&] { (void)dense.encode(original.substr(1), context); });
    rejects([&] { (void)padded.decode(permuted + "x", context); });
    rejects([] { (void)planar_byte_transform({1, 0, 4, 1}); });
    rejects([] { (void)planar_byte_transform({1, 1, 0, 1}); });
    rejects([] { (void)planar_byte_transform({1, 1, 1, 0}); });
    rejects([] { (void)planar_byte_transform({2, 2, 4, 1, 7}); });
    rejects([] { (void)planar_byte_transform({2, 2, 4, 1, 8, {0, 1, 2, 2}}); });
    rejects([] { (void)planar_byte_transform({2, 2, 4, 1, 8, {0, 1, 2, 4}}); });
    rejects([] { (void)planar_byte_transform({2, 2, 4, 1, 8, {0}}); });
    rejects(
        [] { (void)planar_byte_transform({2, std::numeric_limits<std::size_t>::max(), 2, 2}); });
}
void regions() {
    const std::string source = "0123456789";
    check(checked_byte_region(source, {6, 2}) == "67" &&
              checked_byte_region(source, {2, 3}) == "234" &&
              checked_byte_region(source, {6, 2}) == "67" &&
              checked_byte_region(source, {10, 0}).empty(),
          "independent nonmonotonic regions");
    check(checked_byte_region(source, {2, 1, 2, 3, 2, 2}) == "678", "element units and base");
    rejects([&] { (void)checked_byte_region(source, {11, 0}); });
    rejects([&] { (void)checked_byte_region(source, {9, 2}); });
    rejects([&] { (void)checked_byte_region(source, {1, 1, 0}); });
    rejects([&] { (void)checked_byte_region(source, {1, 1, 1, 0}); });
    rejects([&] { (void)checked_byte_region(source, {1, 1, 1, 1, 0, 2}); });
    rejects([&] { (void)checked_byte_region(source, {0, 0, 1, 1, 11}); });
    rejects([&] {
        (void)checked_byte_region(source, {2, 1, std::numeric_limits<std::size_t>::max()});
    });
    rejects([&] {
        (void)checked_byte_region(source, {1, 2, 1, std::numeric_limits<std::size_t>::max()});
    });
}
struct CRecord {
    std::vector<std::uint8_t> m_samples;
    std::uint8_t m_tail{};
    bool operator==(const CRecord&) const = default;
};
void framing() {
    CContext context;
    const auto inclusive = inclusive_length_framed_field(little_endian_index32());
    const auto exclusive = length_framed_field(little_endian_index32());
    std::ostringstream out;
    inclusive->write(out, context, [](auto& stream) { stream << "abc"; });
    exclusive->write(out, context, [](auto& stream) { stream << "abc"; });
    inclusive->write(out, context, [](auto&) {});
    check(out.str() == std::string("\x07\0\0\0abc\x03\0\0\0abc\x04\0\0\0", 18),
          "inclusive/exclusive golden framing");
    std::istringstream in(out.str() + "T");
    inclusive->skip(in, context);
    exclusive->skip(in, context);
    inclusive->read(in, context,
                    [](auto& stream) { check(stream.rdbuf()->sgetc() == EOF, "empty extent"); });
    check(in.get() == 'T', "length framing consumed sibling");
    rejects([] { (void)inclusive_length_framed_field(varuint_index()); });
    std::istringstream underflow(std::string("\x03\0\0\0", 4));
    rejects([&] { inclusive->skip(underflow, context); });
    const auto small = [&] {
        auto c = context;
        c.limits().m_maxGraphBytes = 2;
        return c;
    }();
    std::istringstream oversized(std::string("\x07\0\0\0abc", 7));
    rejects([&] { inclusive->skip(oversized, small); });
    const auto crc = crc32_digest();
    const auto adler = adler32_digest();
    const auto prefix = checksummed_field(fixed_byte_field(13), crc, 4, DigestPlacement::PREFIX);
    const auto trailer = checksummed_field(fixed_byte_field(13), adler, 4);
    std::ostringstream digests;
    prefix->write(digests, context, [](auto& stream) { stream << "123456789"; });
    trailer->write(digests, context, [](auto& stream) { stream << "123456789"; });
    check(digests.str() == std::string("\xcb\xf4\x39\x26", 4) + "123456789123456789" +
                               std::string("\x09\x1e\x01\xde", 4),
          "checksum field golden bytes");
    const auto reversed = checksummed_field(fixed_byte_field(13), crc, 4, DigestPlacement::PREFIX,
                                            DigestByteOrder::REVERSED);
    std::ostringstream little_endian;
    reversed->write(little_endian, context, [](auto& stream) { stream << "123456789"; });
    check(little_endian.str() == std::string("\x26\x39\xf4\xcb", 4) + "123456789",
          "explicit reversed CRC bytes");
    std::istringstream little_input(little_endian.str());
    reversed->skip(little_input, context);
    std::istringstream wrong_order(little_endian.str());
    rejects([&] { prefix->skip(wrong_order, context); });
    std::istringstream good(digests.str() + "T");
    prefix->skip(good, context);
    trailer->skip(good, context);
    check(good.get() == 'T', "checksum skip boundary");
    for (std::size_t i = 0; i < 13; ++i) {
        auto corrupted = digests.str().substr(0, 13);
        corrupted[i] ^= 1;
        std::istringstream bad(corrupted);
        bool invoked = false;
        rejects([&] { prefix->read(bad, context, [&](auto&) { invoked = true; }); });
        check(!invoked, "corrupt data reached reader");
        std::istringstream truncated(digests.str().substr(0, i));
        rejects([&] { prefix->skip(truncated, context); });
    }
    rejects([&] { (void)checksummed_field(positional_field(), crc, 4); });
    rejects([&] { (void)checksummed_field(fixed_byte_field(13), crc, 0); });
    const auto wrong = checksummed_field(fixed_byte_field(13), adler, 4, DigestPlacement::PREFIX);
    std::istringstream wrong_algorithm(digests.str());
    rejects([&] { wrong->skip(wrong_algorithm, context); });
    const CByteTransformPipeline delta(3, {{modular_byte_delta(), 3}});
    const auto encoded_checksum =
        transformed_field(delta, checksummed_field(fixed_byte_field(7), crc, 4));
    const auto decoded_checksum =
        checksummed_field(transformed_field(CByteTransformPipeline(7, {{modular_byte_delta(), 7}}),
                                            fixed_byte_field(7)),
                          crc, 4);
    std::ostringstream encoded, decoded;
    encoded_checksum->write(encoded, context, [](auto& stream) { stream << "abc"; });
    decoded_checksum->write(decoded, context, [](auto& stream) { stream << "abc"; });
    check(encoded.str() == std::string("a\x01\x01", 3) + crc->digest(std::string("a\x01\x01", 3)) &&
              encoded.str() != decoded.str(),
          "checksum stage must affect coverage");
    std::istringstream verify_encoded(encoded.str()), verify_decoded(decoded.str());
    encoded_checksum->skip(verify_encoded, context);
    decoded_checksum->skip(verify_decoded, context);
    // Real record composition, without writing an application framing loop.
    const auto element = record_integer<std::uint8_t>(little_endian_integer());
    CStreamRecordLayout<CRecord> layout;
    const auto frame =
        checksummed_field(inclusive_length_framed_field(little_endian_index32()), crc, 4);
    layout
        .value(
            "samples", &CRecord::m_samples,
            record_framed(record_extent_sequence<std::vector<std::uint8_t>>(3, element), frame, 3))
        .integer("tail", &CRecord::m_tail, little_endian_integer());
    const CRecord record{{'a', 'b', 'c'}, 9};
    const auto expected = std::string("\x0b\0\0\0abc", 7) + crc->digest("abc") + "\x09";
    check(layout.encode(record) == expected && layout.decode(expected) == record,
          "typed record integration");
    auto changed = record;
    changed.m_samples[0] = 'd';
    const auto changed_wire = layout.encode(changed);
    check(changed_wire != expected && layout.decode(changed_wire) == changed &&
              changed_wire.substr(7, 4) == crc->digest("dbc"),
          "semantic edit recomputes digest");
    auto bad = expected;
    bad[5] ^= 1;
    rejects([&] { (void)layout.decode(bad); });
}
} // namespace
int run() try {
    rearrange();
    regions();
    framing();
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}

} // namespace lo6rs_test_transform_framing

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_transform_framing::run();
}
#endif
