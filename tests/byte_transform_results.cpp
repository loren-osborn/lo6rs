#include <lo6rs/stream/byte_transforms.hpp>
#include <lo6rs/stream/base64.hpp>
#include <cstdlib>
#include <cstdio>
#include <source_location>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition, std::source_location location = std::source_location::current()) {
    if (!condition) {
        std::fprintf(stderr, "failed at %u\n", location.line());
        std::abort();
    }
}
class CPartial final : public CNativeByteTransform {
public:
    CResult<std::size_t> encodeImpl(std::string_view, std::ostream&,
                                    CCallStackDebugContext&) const override {
        return std::size_t(0);
    }
    CResult<std::size_t> decodeImpl(std::string_view, std::ostream&,
                                    CCallStackDebugContext&) const override {
        return std::size_t(0);
    }
};
void test() {
    CCallStackDebugContext ctx;
    CContext c;
    check(tryModularByteDelta({0}).encounteredError());
    check(tryModularByteDelta({2, 2}).encounteredError());
    check(CByteTransformPipeline::createImpl(8, {{nullptr, 8}}, ctx).encounteredError());
    const auto delta = tryModularByteDelta({2});
    check(delta.hasValue());
    const auto pipeline = CByteTransformPipeline::createImpl(4, {{delta.value(), 4}}, ctx);
    check(pipeline.hasValue());
    const std::string input("\xfa\x03\x08\x07", 4), encoded("\xfa\x09\x08\xff", 4);
    const auto forward = pipeline.value().encodeImpl(input, c, ctx);
    check(forward.hasValue() && forward.value() == encoded);
    const auto inverse = pipeline.value().decodeImpl(encoded, c, ctx);
    check(inverse.hasValue() && inverse.value() == input);
    check(pipeline.value().decodeImpl("ab", c, ctx).encounteredError());
    const auto partial =
        CByteTransformPipeline::createImpl(4, {{std::make_shared<CPartial>(), 4}}, ctx);
    check(partial.hasValue() && partial.value().encodeImpl("x", c, ctx).encounteredError());
    const auto tight = CByteTransformPipeline::createImpl(4, {{delta.value(), 3}}, ctx);
    check(tight.hasValue() && tight.value().encodeImpl(input, c, ctx).encounteredError());
    check(tight.value().decodeImpl(encoded, c, ctx).encounteredError());
    check(tryTransformedField(pipeline.value(), positional_field()).encounteredError());
    const auto outer = tryLengthFramedField(varuint_index());
    check(outer.hasValue());
    const auto frame = tryTransformedField(pipeline.value(), outer.value());
    check(frame.hasValue());
    std::ostringstream out;
    const auto written = tryWriteFramedValue(*frame.value(), out, c, [&](auto& stream) {
        return serialization::detail::write_bytes_impl(stream, input, ctx);
    });
    check(written.hasValue() && out.str() == std::string("\x04", 1) + encoded);
    std::istringstream in(out.str() + "!");
    std::string actual;
    check(tryReadFramedValue(*frame.value(), in, c, [&](auto& stream) -> FieldStatus {
              actual.assign(std::istreambuf_iterator<char>(stream), {});
              return std::monostate{};
          }).hasValue());
    check(actual == input && in.get() == '!');
    std::istringstream skipped(out.str() + "!");
    check(trySkipFramedValue(*frame.value(), skipped, c).hasValue() && skipped.get() == '!');
    for (std::size_t i = 0; i < out.str().size(); ++i) {
        std::istringstream truncated(out.str().substr(0, i));
        bool called = false;
        check(tryReadFramedValue(*frame.value(), truncated, c, [&](auto&) -> FieldStatus {
                  called = true;
                  return std::monostate{};
              }).encounteredError());
        check(!called);
    }
    std::istringstream unconsumed(out.str());
    check(tryReadFramedValue(*frame.value(), unconsumed, c, [](auto&) -> FieldStatus {
              return std::monostate{};
          }).encounteredError());
    std::ostringstream failed;
    auto fail = [&](std::ostream&) -> FieldStatus {
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOOLEAN, "test failure"));
    };
    const auto error = tryWriteFramedValue(*frame.value(), failed, c, fail);
    check(error.encounteredError() && error.getError()->code() == ErrorCode::INVALID_BOOLEAN &&
          failed.str().empty());
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)pipeline.value().decodeImpl("a", c, throwing);
    } catch (const CException&) {
        caught = true;
    }
    check(caught);
#endif
}
} // namespace
int main() {
    test();
}
