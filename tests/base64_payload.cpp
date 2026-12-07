#include <lo6rs/stream/base64.hpp>
#include <lo6rs/stream/framed_values.hpp>
#include <array>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;

namespace {
void check(bool condition_bool, const char* message_ptr) {
    if (!condition_bool)
        throw std::runtime_error(message_ptr);
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CError&) {
        return;
    }
    throw std::runtime_error("expected Base64 payload rejection");
}
std::string encode(const CStreamFieldCodec& frame, std::string_view bytes,
                   const CContext& c = {}) {
    std::ostringstream out;
    frame.write(out, c, [&](std::ostream& payload) { lo6rs::serialization::detail::literal(payload, bytes); });
    return out.str();
}
std::string decode(const CStreamFieldCodec& frame, std::istream& in, const CContext& c = {}) {
    std::string bytes;
    frame.read(in, c, [&](std::istream& payload) {
        for (auto b = payload.rdbuf()->sbumpc(); b != EOF; b = payload.rdbuf()->sbumpc())
            bytes.push_back(static_cast<char>(b));
    });
    return bytes;
}
void vectors() {
    const auto frame_ptr = base64_field(quoted_field());
    const auto& frame = *frame_ptr;
    check(frame.payloadByteBudget(0) == 0 && frame.payloadByteBudget(1) == 4 &&
              frame.payloadByteBudget(3) == 4 && frame.payloadByteBudget(4) == 8 &&
              frame.payloadByteBudget(std::numeric_limits<std::size_t>::max()) ==
                  std::numeric_limits<std::size_t>::max(),
          "invalid Base64 staging budget");
    check(frame.representation() == StreamRepresentation::TEXT_COMPATIBLE,
          "quoted Base64 must be text-compatible");
    check(frame.payloadRepresentation(StreamRepresentation::BINARY_ONLY) ==
              StreamRepresentation::TEXT_COMPATIBLE,
          "Base64 must adapt arbitrary bytes");
    check(frame.boundaryContract().m_kind == StreamBoundaryKind::ENCLOSURE &&
              frame.skipping() == StreamFieldSkipping::SUPPORTED,
          "Base64 must preserve outer boundary");
    for (const auto& [raw, encoded] :
         std::array{std::pair{"", "\"\""}, std::pair{"f", "\"Zg==\""},
                    std::pair{"fo", "\"Zm8=\""}, std::pair{"foo", "\"Zm9v\""},
                    std::pair{"foob", "\"Zm9vYg==\""}, std::pair{"fooba", "\"Zm9vYmE=\""},
                    std::pair{"foobar", "\"Zm9vYmFy\""}}) {
        check(encode(frame, raw) == encoded, "RFC 4648 vector mismatch");
        std::istringstream in(std::string(encoded) + "!");
        check(decode(frame, in) == raw && in.get() == '!', "Base64 vector read mismatch");
    }
    std::string bytes;
    for (unsigned i = 0; i < 256; ++i)
        bytes.push_back(static_cast<char>(i));
    std::istringstream in(encode(frame, bytes) + encode(frame, "next") + "!");
    check(decode(frame, in) == bytes, "all byte values must roundtrip");
    frame.skip(in, {});
    check(in.get() == '!', "skip crossed the payload boundary");
    auto prefixed_ptr = base64_field(length_framed_field(decimal_index()));
    check(encode(*prefixed_ptr, "foo") == "4;Zm9v", "independent framing mismatch");
    std::istringstream prefixed("4;Zm9v!");
    check(decode(*prefixed_ptr, prefixed) == "foo" && prefixed.get() == '!',
          "length frame consumed beyond its boundary");
    std::istringstream truncated("8;Zm9v");
    rejects([&] { decode(*prefixed_ptr, truncated); });
    auto binary_ptr = base64_field(length_framed_field(little_endian_index32()));
    check(binary_ptr->representation() == StreamRepresentation::BINARY_ONLY,
          "binary prefix must remain binary-only");
    const auto nested_ptr = base64_field(base64_field(quoted_field()));
    CContext nested_limit;
    nested_limit.m_maxGraphBytes = 8;
    check(nested_ptr->payloadByteBudget(3) == 8, "nested transformation budget mismatch");
    const auto nested = encode(*nested_ptr, "foo", nested_limit);
    check(nested == "\"Wm05dg==\"", "nested Base64 encoding mismatch");
    std::istringstream nested_input(nested);
    check(decode(*nested_ptr, nested_input, nested_limit) == "foo",
          "nested Base64 did not roundtrip");
    rejects([] { base64_field(nullptr); });
    rejects([] { base64_field(positional_field()); });
}
void errors() {
    const auto frame_ptr = base64_field(quoted_field());
    const auto& frame = *frame_ptr;
    for (const char* text_ptr : {"\"A\"", "\"AA\"", "\"AAA\"", "\"=AAA\"", "\"A=AA\"",
                                 "\"AA=A\"", "\"AB==\"", "\"AAB=\"", "\"AA==AAAA\"",
                                 "\"AA-_\"", "\"AA A\"", "\"AA=="}) {
        std::istringstream in(text_ptr);
        bool called_bool = false;
        rejects([&] { frame.read(in, {}, [&](std::istream&) { called_bool = true; }); });
        check(!called_bool, "invalid Base64 invoked semantic reader");
        std::istringstream skipped(text_ptr);
        rejects([&] { frame.skip(skipped, {}); });
    }
    std::istringstream unread("\"Zm9v\"");
    rejects([&] { frame.read(unread, {}, [](std::istream&) {}); });
    std::istringstream overread("\"Zg==\"");
    rejects([&] {
        frame.read(overread, {}, [](std::istream& payload) {
            std::array<char, 2> bytes{};
            payload.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        });
    });
    std::ostringstream out;
    out << "prefix";
    rejects([&] {
        frame.write(out, {}, [](std::ostream& payload) {
            payload.put('a');
            throw CError("deliberate writer failure");
        });
    });
    check(out.str() == "prefix", "failed writer published a partial frame");
    CContext limit;
    limit.m_maxGraphBytes = 4;
    check(encode(frame, "abc", limit) == "\"YWJj\"", "exact encoded budget rejected");
    rejects([&] { encode(frame, "abcd", limit); });
    std::istringstream excessive("\"YWJjZA==\"");
    rejects([&] { decode(frame, excessive, limit); });
    limit.m_maxGraphBytes = 0;
    check(encode(frame, "", limit) == "\"\"", "zero budget should permit empty payload");
    std::istringstream empty("\"\"");
    check(decode(frame, empty, limit).empty(), "empty read failed");
    rejects([&] { encode(frame, "a", limit); });
}
void composed_values() {
    auto frame_ptr = base64_field(quoted_field());
    const auto integer_ptr = framed_integer(little_endian_integer(), frame_ptr);
    const CStreamIntegerShape shape{4, StreamSignedness::UNSIGNED_VALUE};
    check(integer_ptr->representation() == StreamRepresentation::TEXT_COMPATIBLE,
          "binary integer wrapped in Base64 must be text-compatible");
    std::stringstream io;
    integer_ptr->write(io, 123456, shape);
    check(io.str() == "\"QOIBAA==\"" && integer_ptr->read(io, shape) == 123456,
          "composed integer encoding mismatch");
    const auto string_ptr = framed_string(frame_ptr);
    const std::string bytes("\0\xff\x80", 3);
    std::stringstream text;
    check(string_ptr->representation() == StreamRepresentation::TEXT_COMPATIBLE,
          "arbitrary string wrapped in Base64 must be text-compatible");
    string_ptr->write(text, bytes, {}, {});
    check(text.str() == "\"AP+A\"" && string_ptr->read(text, {}, {}) == bytes,
          "composed string encoding mismatch");
    CContext limit;
    limit.m_maxString = 1;
    limit.m_maxGraphBytes = 4;
    std::stringstream limited;
    string_ptr->write(limited, "f", limit, {});
    check(limited.str() == "\"Zg==\"" && string_ptr->read(limited, limit, {}) == "f",
          "semantic string budget must be independent of encoded payload budget");
    rejects([&] { string_ptr->write(limited, "fo", limit, {}); });
    std::istringstream too_long("\"Zm8=\"");
    rejects([&] { string_ptr->read(too_long, limit, {}); });
    check(framed_string(quoted_field())->representation() == StreamRepresentation::BINARY_ONLY &&
              framed_integer(little_endian_integer(), quoted_field())->representation() ==
                  StreamRepresentation::BINARY_ONLY,
          "ordinary framing must not claim to transform bytes");
}
} // namespace
int main() {
    try {
        vectors();
        errors();
        composed_values();
        std::cout << "Base64 payload tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
