#include <lo6rs/stream/deflate_transform.hpp>
#include <lo6rs/stream/base64.hpp>
#include <lo6rs/stream/record_layout.hpp>
#include <iostream>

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
    throw std::runtime_error("expected DEFLATE rejection");
}
std::string hex(std::string_view text) {
    std::string result;
    for (std::size_t i = 0; i < text.size(); i += 2)
        result.push_back(static_cast<char>(std::stoi(std::string(text.substr(i, 2)), nullptr, 16)));
    return result;
}
// Exercise the backend independently of the adapter's decode loop.
std::string independent_decode(const std::string& encoded, int window_bits) {
    z_stream stream{};
    check(inflateInit2(&stream, window_bits) == Z_OK, "independent init");
    std::array<char, 16384> buffer{};
    stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(encoded.data()));
    stream.avail_in = static_cast<uInt>(encoded.size());
    stream.next_out = reinterpret_cast<Bytef*>(buffer.data());
    stream.avail_out = static_cast<uInt>(buffer.size());
    const auto status = inflate(&stream, Z_FINISH);
    const auto remaining = stream.avail_in;
    const auto output_size = buffer.size() - stream.avail_out;
    (void)inflateEnd(&stream);
    check(status == Z_STREAM_END && !remaining, "independent decode failed");
    return std::string(buffer.data(), output_size);
}
struct CPacket {
    std::vector<std::uint8_t> m_samples;
    std::uint8_t m_tail{};
    bool operator==(const CPacket&) const = default;
};
void exercise() {
    CContext context;
    context.limits().m_maxGraphBytes = 32768;
    // Python zlib.compressobj(level=9,wbits=-15/15/31), independent fixtures.
    const std::string source = "123456789";
    const std::array fixtures{hex("33343236313533b7b00400"),
                              hex("78da33343236313533b7b00400091e01de"),
                              hex("1f8b080000000000020333343236313533b7b004002639f4cb09000000")};
    const std::array wrappers{DeflateWrapper::RAW, DeflateWrapper::ZLIB, DeflateWrapper::GZIP};
    const std::array windows{-15, 15, 31};
    for (std::size_t i = 0; i < wrappers.size(); ++i) {
        const CByteTransformPipeline plan(16384, {{deflate_transform(wrappers[i], 9), 32768}});
        check(plan.decode(fixtures[i], context) == source, "independent fixture");
        std::string large;
        std::uint32_t random = 1;
        for (std::size_t n = 0; n < 10000; ++n) {
            random = random * 1664525u + 1013904223u;
            large.push_back(static_cast<char>(random >> 24));
        }
        for (const auto& data : {std::string{}, source, large, std::string(10000, 'x')}) {
            const auto encoded = plan.encode(data, context);
            check(independent_decode(encoded, windows[i]) == data, "independent re-encoding");
            check(plan.decode(encoded, context) == data, "adapter round trip");
        }
        for (std::size_t n = 0; n < fixtures[i].size(); ++n)
            rejects([&] { (void)plan.decode(fixtures[i].substr(0, n), context); });
        rejects([&] { (void)plan.decode(fixtures[i] + "x", context); });
        rejects([&] { (void)plan.decode(fixtures[i] + fixtures[i], context); });
        const CByteTransformPipeline too_small(8, {{deflate_transform(wrappers[i]), 32768}});
        rejects([&] { (void)too_small.decode(fixtures[i], context); });
        const CByteTransformPipeline exact(20, {{deflate_transform(wrappers[i], 0, 9), 32768}});
        check(exact.decode(fixtures[i], context) == source, "exact decoded size");
        rejects([&] { (void)exact.encode("x", context); });
        rejects([&] { (void)exact.decode(plan.encode("x", context), context); });
        rejects([&] { (void)exact.decode(plan.encode(source + "x", context), context); });
        if (wrappers[i] != DeflateWrapper::RAW) {
            auto damaged = fixtures[i];
            damaged.back() ^= 1;
            rejects([&] { (void)plan.decode(damaged, context); });
        }
    }
    rejects([] { (void)deflate_transform(DeflateWrapper::RAW, 10); });
    const CByteTransformPipeline chain(
        128, {{modular_byte_delta(), 128}, {deflate_transform(DeflateWrapper::ZLIB, 9), 256}});
    const auto frame = transformed_field(chain, base64_field(length_framed_field(varuint_index())));
    std::ostringstream out;
    frame->write(out, context, [&](auto& stream) { stream << source; });
    std::istringstream in(out.str() + "T");
    std::string decoded;
    frame->read(in, context, [&](auto& stream) {
        for (auto ch = stream.rdbuf()->sbumpc(); ch != EOF; ch = stream.rdbuf()->sbumpc())
            decoded.push_back(static_cast<char>(ch));
    });
    check(decoded == source && in.get() == 'T', "delta/DEFLATE/Base64/length chain");
    const auto element = record_integer<std::uint8_t>(little_endian_integer());
    CStreamRecordLayout<CPacket> layout;
    layout
        .value(
            "samples", &CPacket::m_samples,
            record_framed(record_extent_sequence<std::vector<std::uint8_t>>(9, element), frame, 9))
        .integer("tail", &CPacket::m_tail, little_endian_integer());
    const CPacket packet{{'1', '2', '3', '4', '5', '6', '7', '8', '9'}, 42};
    const auto wire = layout.encode(packet, context);
    check(layout.decode(wire, context) == packet, "typed compressed record");
    auto edited = packet;
    edited.m_samples[2] = 'A';
    const auto changed_wire = layout.encode(edited, context);
    check(changed_wire != wire && layout.decode(changed_wire, context) == edited,
          "semantic edit regenerated compressed payload");
    rejects([&] { (void)layout.decode(wire.substr(0, wire.size() - 1), context); });
    rejects([&] {
        CByteTransformPipeline wrong_wrapper(128, {{deflate_transform(DeflateWrapper::GZIP), 256}});
        (void)wrong_wrapper.decode(fixtures[1], context);
    });
}
} // namespace
int main() try {
    exercise();
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
