#include <lo6rs/stream/byte_transforms.hpp>
#include <lo6rs/stream/base64.hpp>
#include <iostream>

namespace lo6rs_test_byte_transform {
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
    throw std::runtime_error("expected transform rejection");
}
class CNonseekableBuffer final : public std::stringbuf {
protected:
    pos_type seekoff(off_type, std::ios_base::seekdir, std::ios_base::openmode) override {
        return pos_type(off_type(-1));
    }
    pos_type seekpos(pos_type, std::ios_base::openmode) override {
        return pos_type(off_type(-1));
    }

public:
    explicit CNonseekableBuffer(std::string bytes) : std::stringbuf(std::move(bytes)) {}
};
// Independent reversible expansion; the encoded byte is followed by its complement.
class CPairTransform final : public CByteTransform {
public:
    std::size_t encode(std::string_view input, std::ostream& out) const override {
        for (auto byte : input) {
            out.put(byte);
            out.put(static_cast<char>(static_cast<unsigned char>(byte) ^ 255u));
        }
        return input.size();
    }
    std::size_t decode(std::string_view input, std::ostream& out) const override {
        if (input.size() % 2)
            throw CLegacyException("incomplete pair");
        for (std::size_t i = 0; i < input.size(); i += 2) {
            if ((static_cast<unsigned char>(input[i]) ^ static_cast<unsigned char>(input[i + 1])) !=
                255u)
                throw CLegacyException("incorrect complement");
            out.put(input[i]);
        }
        return input.size();
    }
};
class CPartialTransform final : public CByteTransform {
public:
    std::size_t encode(std::string_view, std::ostream&) const override {
        return 0;
    }
    std::size_t decode(std::string_view, std::ostream&) const override {
        return 0;
    }
};
void exercise() {
    CContext context;
    context.limits().m_maxGraphBytes = 128;
    const std::string original("\xfa\x03\x03\x01\xff\x00\x80\x7f", 8);
    const std::string delta("\xfa\x09\x00\xfe\xfe\x01\x80\xff", 8);
    const CByteTransformPipeline plain(8, {{modular_byte_delta(), 8}});
    check(plain.encode(original, context) == delta, "delta golden vector");
    check(plain.decode(delta, context) == original, "inverse delta golden vector");
    check(plain.encode("", context).empty() && plain.decode("x", context) == "x",
          "empty or single delta");
    const CByteTransformPipeline segmented(8, {{modular_byte_delta({4}), 8}});
    auto expected = delta;
    expected[4] = original[4];
    check(segmented.encode(original, context) == expected &&
              segmented.decode(expected, context) == original,
          "segmented delta");
    rejects([] { (void)modular_byte_delta({0}); });
    rejects([] { (void)modular_byte_delta({2, 2}); });
    rejects([&] { (void)segmented.decode("abc", context); });
    const CByteTransformPipeline composed(
        8, {{modular_byte_delta(), 8}, {std::make_shared<CPairTransform>(), 16}});
    auto frame = transformed_field(composed, base64_field(length_framed_field(varuint_index())));
    std::ostringstream out;
    frame->write(out, context, [&](auto& stream) { stream.write(original.data(), 8); });
    const std::string wire = out.str();
    // Independently calculated padded Base64 of the delta/complement pairs.
    check(wire == std::string("\x18", 1) + "+gUJ9gD//gH+AQH+gH//AA==", "composed golden bytes");
    CNonseekableBuffer buffer(wire + "T");
    std::istream in(&buffer);
    std::string restored;
    frame->read(in, context, [&](auto& stream) {
        for (auto ch = stream.rdbuf()->sbumpc(); ch != EOF; ch = stream.rdbuf()->sbumpc())
            restored.push_back(static_cast<char>(ch));
    });
    check(restored == original && in.get() == 'T', "composed read boundary");
    CNonseekableBuffer skip_buffer(wire + "T");
    std::istream skipped(&skip_buffer);
    frame->skip(skipped, context);
    check(skipped.get() == 'T', "composed skip boundary");
    for (std::size_t i = 0; i < wire.size(); ++i) {
        std::istringstream truncated(wire.substr(0, i));
        bool called = false;
        rejects([&] { frame->read(truncated, context, [&](auto&) { called = true; }); });
        check(!called, "invalid transformed payload published");
    }
    const CByteTransformPipeline too_small(
        8, {{modular_byte_delta(), 7}, {std::make_shared<CPairTransform>(), 16}});
    rejects([&] { (void)too_small.encode(original, context); });
    rejects([&] { (void)too_small.decode(composed.encode(original, context), context); });
    rejects([&] { (void)composed.decode("bad", context); });
    const CByteTransformPipeline partial(8, {{std::make_shared<CPartialTransform>(), 8}});
    rejects([&] { (void)partial.encode("x", context); });
    rejects([&] { (void)partial.decode("x", context); });
    const CByteTransformPipeline late_failure(
        8, {{modular_byte_delta(), 8}, {std::make_shared<CPartialTransform>(), 8}});
    auto failing = transformed_field(late_failure, length_framed_field(varuint_index()));
    std::ostringstream failed;
    rejects([&] { failing->write(failed, context, [](auto& stream) { stream.put('x'); }); });
    check(failed.str().empty(), "failed transform wrote frame");
    rejects([&] { (void)transformed_field(plain, positional_field()); });
    rejects([] { (void)CByteTransformPipeline(8, {{nullptr, 8}}); });
}
} // namespace
int run() try {
    exercise();
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}

} // namespace lo6rs_test_byte_transform

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_byte_transform::run();
}
#endif
