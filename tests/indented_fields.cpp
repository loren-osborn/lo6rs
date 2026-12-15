#include <lo6rs/stream/indented_fields.hpp>
#include <lo6rs/stream/base64.hpp>
#include <cstdlib>
#include <iostream>
#include <iterator>
#include <sstream>

using namespace lo6rs::serialization;
namespace {
void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}
template <class Action> void rejects(Action action, const char* message) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error(message);
}
std::string encode(const CStreamFieldCodec& frame, const CContext& context,
                   std::string_view value) {
    std::ostringstream out;
    frame.write(out, context, [&](std::ostream& field) { detail::literal(field, value); });
    return out.str();
}
std::string decode(const CStreamFieldCodec& frame, const CContext& context, std::istream& in) {
    std::string result;
    frame.read(in, context, [&](std::istream& field) {
        result.assign(std::istreambuf_iterator<char>(field), {});
    });
    return result;
}
void roundtrips() {
    CContext context;
    const auto frame = indented_field("  ");
    check(frame->representation() == StreamRepresentation::TEXT_COMPATIBLE &&
              frame->payloadRepresentation(StreamRepresentation::BINARY_ONLY) ==
                  StreamRepresentation::BINARY_ONLY &&
              frame->boundaryContract().m_kind == StreamBoundaryKind::ENCLOSURE &&
              frame->skipping() == StreamFieldSkipping::SUPPORTED,
          "indentation contract");
    check(encode(*frame, context, "first\n.\n  last\n") == "|\n  first\n  .\n    last\n  \n.\n",
          "indentation golden bytes");
    for (const auto& value : {std::string{}, std::string("\n"), std::string("\n\n"),
                              std::string(".|\n\tX\n"), std::string("a\0b\n", 4)}) {
        const auto bytes = encode(*frame, context, value);
        std::istringstream in(bytes + bytes + "!");
        check(decode(*frame, context, in) == value, "indentation roundtrip");
        frame->skip(in, context);
        check(in.get() == '!', "indentation overread");
        for (std::size_t n = 0; n < bytes.size(); ++n) {
            std::istringstream truncated(bytes.substr(0, n));
            bool called = false;
            rejects([&] { frame->read(truncated, context, [&](std::istream&) { called = true; }); },
                    "truncated frame accepted");
            check(!called, "truncated frame called decoder");
        }
    }
    std::istringstream edited("|\n  first\n  added line\n.\n!");
    check(decode(*frame, context, edited) == "first\nadded line" && edited.get() == '!',
          "manual edit required length change");
    const auto nested = indented_field("\t");
    std::ostringstream out;
    frame->write(out, context, [&](std::ostream& field) {
        nested->write(field, context, [](std::ostream& payload) { payload << "A\nB"; });
    });
    std::istringstream in(out.str());
    frame->read(in, context, [&](std::istream& field) {
        check(decode(*nested, context, field) == "A\nB", "nested indentation");
    });
    const auto transformed = base64_field(frame);
    std::istringstream binary(encode(*transformed, context, std::string("\0\xff", 2)));
    check(decode(*transformed, context, binary) == std::string("\0\xff", 2), "indented Base64");
}
void errors() {
    CContext context;
    const auto frame = indented_field("  ");
    for (const auto* indent : {"", "x", " \n", "                 "})
        rejects([&] { (void)indented_field(indent); }, "invalid indentation accepted");
    for (const auto* malformed :
         {"|\n.\n", "|\n x\n.\n", "|\n  x\n.x\n", "|\n  x\n\n.\n", "?\n  x\n.\n"}) {
        std::istringstream in(malformed);
        rejects([&] { frame->skip(in, context); }, "bad indentation accepted");
    }
    context.limits().m_maxGraphBytes = 0;
    std::istringstream empty(encode(*frame, context, "") + "!");
    check(decode(*frame, context, empty).empty() && empty.get() == '!', "zero budget empty frame");
    std::ostringstream failed;
    rejects([&] { frame->write(failed, context, [](std::ostream& field) { field.put('x'); }); },
            "budget write accepted");
    check(failed.str().empty(), "failed write published");
    std::istringstream extra("|\n  \n  \n.\n");
    rejects([&] { frame->skip(extra, context); }, "newline not counted");
    context.limits().m_maxGraphBytes = 2;
    std::istringstream oversized("|\n  abc\n.\n");
    rejects([&] { frame->skip(oversized, context); }, "oversized frame accepted");
    std::istringstream partial("|\n  ab\n.\n!");
    rejects([&] { frame->read(partial, context, [](std::istream& field) { (void)field.get(); }); },
            "unconsumed payload accepted");
    check(partial.get() == '!', "failed continuation crossed boundary");
}
} // namespace
int main() {
    try {
        roundtrips();
        errors();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
