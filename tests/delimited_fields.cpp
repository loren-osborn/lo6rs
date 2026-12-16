#include <lo6rs/stream/framed_values.hpp>
#include <lo6rs/stream/base64.hpp>
#include <iostream>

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
void write(const CStreamFieldCodec& frame, std::ostream& out, const CContext& context,
           std::string_view bytes) {
    frame.write(out, context, [&](std::ostream& payload) { detail::literal(payload, bytes); });
}
std::string read(const CStreamFieldCodec& frame, std::istream& in, const CContext& context) {
    std::string bytes;
    frame.read(in, context, [&](std::istream& payload) {
        for (auto b = payload.rdbuf()->sbumpc(); b != EOF; b = payload.rdbuf()->sbumpc())
            bytes.push_back(static_cast<char>(b));
    });
    return bytes;
}
void composition() {
    const CContext context;
    const auto frame_ptr = delimited_field({'"', '"', ',', {{'\n', 'n'}, {'\0', '0'}}});
    check(frame_ptr->boundaryContract().m_kind == StreamBoundaryKind::ENCLOSURE &&
              frame_ptr->skipping() == StreamFieldSkipping::SUPPORTED &&
              frame_ptr->representation() == StreamRepresentation::TEXT_COMPATIBLE,
          "custom enclosure contract");
    const std::string source("a\",b\n\0", 6);
    std::ostringstream out;
    write(*frame_ptr, out, context, source);
    write(*frame_ptr, out, context, "");
    check(out.str() == "\"a,\",,b,n,0\"\"\"", "comma escape golden bytes");
    std::istringstream in(out.str() + "!");
    check(read(*frame_ptr, in, context) == source && read(*frame_ptr, in, context).empty() &&
              in.get() == '!',
          "consecutive enclosures");
    std::istringstream skip_input(out.str() + "!");
    frame_ptr->skip(skip_input, context);
    frame_ptr->skip(skip_input, context);
    check(skip_input.get() == '!', "skip enclosure extent");

    const auto asymmetric_ptr =
        delimited_field({'[', ']', '~', {{']', 'e'}, {'~', 't'}, {'[', 'o'}}});
    std::ostringstream asymmetric;
    write(*asymmetric_ptr, asymmetric, context, "[]~");
    check(asymmetric.str() == "[~o~e~t]", "custom delimiter replacement golden bytes");
    std::istringstream asymmetric_input(asymmetric.str() + "!");
    check(read(*asymmetric_ptr, asymmetric_input, context) == "[]~" &&
              asymmetric_input.get() == '!',
          "asymmetric enclosure roundtrip");

    std::string all;
    for (unsigned b = 0; b < 256; ++b)
        all.push_back(static_cast<char>(b));
    std::ostringstream binary;
    write(*asymmetric_ptr, binary, context, all);
    std::istringstream binary_input(binary.str());
    check(read(*asymmetric_ptr, binary_input, context) == all, "all byte values roundtrip");
    check(asymmetric_ptr->payloadRepresentation(StreamRepresentation::BINARY_ONLY) ==
              StreamRepresentation::BINARY_ONLY,
          "framing does not make binary text");

    const auto index_ptr = framed_index(network_index32(), base64_field(asymmetric_ptr));
    std::ostringstream index;
    index_ptr->write(index, 5);
    check(index.str() == "[AAAABQ==]" &&
              index_ptr->representation() == StreamRepresentation::TEXT_COMPATIBLE,
          "Base64 index in custom enclosure");
    std::istringstream index_input(index.str() + "!");
    check(index_ptr->read(index_input) == 5 && index_input.get() == '!', "composed index read");

    const auto end_ptr = delimited_field({std::nullopt, ';', ',', {}});
    std::ostringstream end;
    write(*end_ptr, end, context, ";,");
    check(end.str() == ",;,,;" &&
              end_ptr->boundaryContract().m_kind == StreamBoundaryKind::TERMINATOR,
          "custom terminator golden bytes");
    std::istringstream end_input(end.str() + "!");
    check(read(*end_ptr, end_input, context) == ";," && end_input.get() == '!', "terminated read");
    const auto raw_ptr = delimited_field({std::nullopt, '\0', std::nullopt, {}});
    check(raw_ptr->representation() == StreamRepresentation::BINARY_ONLY,
          "binary delimiter contract");
    const auto binary_escape_ptr = delimited_field({'[', ']', '~', {{'a', '\0'}}});
    check(binary_escape_ptr->representation() == StreamRepresentation::BINARY_ONLY,
          "binary replacement contract");
}
void errors() {
    rejects([] { (void)delimited_field({'[', ']', ']', {}}); }, "escape equals terminator");
    rejects([] { (void)delimited_field({'[', ']', std::nullopt, {{'a', 'b'}}}); },
            "table without escape");
    rejects([] { (void)delimited_field({'[', ']', '~', {{'a', 'b'}, {'a', 'c'}}}); },
            "duplicate source");
    rejects([] { (void)delimited_field({'[', ']', '~', {{'a', 'b'}, {'c', 'b'}}}); },
            "duplicate code");
    rejects([] { (void)delimited_field({'[', ']', '~', {{'a', ']'}}}); },
            "implicit close collision");
    rejects([] { (void)delimited_field({'[', ']', '~', {{'a', '~'}}}); },
            "implicit escape collision");
    CContext context;
    const auto frame_ptr = delimited_field({'[', ']', '~', {}});
    for (const char* malformed_ptr : {"x]", " [x]", "[x", "[x~", "[~q]"}) {
        std::istringstream in(malformed_ptr);
        bool called = false;
        rejects([&] { frame_ptr->read(in, context, [&](std::istream&) { called = true; }); },
                "malformed enclosure accepted");
        check(!called, "malformed frame reached decoder");
        std::istringstream skip_input(malformed_ptr);
        rejects([&] { frame_ptr->skip(skip_input, context); }, "malformed skip accepted");
    }
    std::istringstream unused("[abc]");
    rejects([&] { frame_ptr->read(unused, context, [](std::istream&) {}); }, "unconsumed payload");
    const auto unescaped_ptr = delimited_field({'[', ']', std::nullopt, {}});
    std::ostringstream out;
    out << '!';
    rejects([&] { write(*unescaped_ptr, out, context, "a]b"); }, "unescaped delimiter in payload");
    check(out.str() == "!", "rejected writer published partial frame");
    rejects(
        [&] {
            frame_ptr->write(out, context,
                             [](std::ostream&) { throw CLegacyException("failure"); });
        },
        "failed callback accepted");
    check(out.str() == "!", "failed callback published partial frame");
    context.limits().m_maxGraphBytes = 2;
    rejects([&] { write(*frame_ptr, out, context, "abc"); }, "oversized write");
    check(out.str() == "!", "oversized writer published frame");
    std::istringstream over("[a~]b]");
    rejects([&] { (void)read(*frame_ptr, over, context); }, "oversized read");
    std::istringstream skip_over("[a~]b]");
    rejects([&] { frame_ptr->skip(skip_over, context); }, "oversized skip");
    std::ostringstream exact;
    write(*frame_ptr, exact, context, "]~");
    check(exact.str() == "[~]~~]", "decoded budget counts bytes not escapes");
    std::istringstream exact_input(exact.str());
    check(read(*frame_ptr, exact_input, context) == "]~", "exact decoded budget read");
}
void legacy() {
    const CContext context;
    const auto legacy_ptr = escaped_terminator_field('"', ',');
    std::ostringstream out;
    write(*legacy_ptr, out, context, "a\",b");
    check(out.str() == "a,\",,b\"" &&
              legacy_ptr->representation() == StreamRepresentation::BINARY_ONLY,
          "legacy terminator bytes and classification");
    std::istringstream in(out.str() + "!");
    check(read(*legacy_ptr, in, context) == "a\",b" && in.get() == '!', "legacy terminator read");
    const auto quoted_ptr = quoted_field();
    std::ostringstream quoted;
    write(*quoted_ptr, quoted, context, "\n\"\\");
    check(quoted.str() == "\"\\n\\\"\\\\\"", "legacy quoted bytes");
}
} // namespace
int main() {
    try {
        composition();
        errors();
        legacy();
        std::cout << "delimited field tests passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
