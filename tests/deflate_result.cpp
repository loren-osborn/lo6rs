#include <lo6rs/stream/deflate_transform.hpp>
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
void test() {
    CCallStackDebugContext ctx;
    CContext c;
    check(tryDeflateTransform(static_cast<DeflateWrapper>(99)).encounteredError());
    check(tryDeflateTransform(DeflateWrapper::RAW, 10).encounteredError());
    for (auto wrapper : {DeflateWrapper::RAW, DeflateWrapper::ZLIB, DeflateWrapper::GZIP}) {
        const auto transform = tryDeflateTransform(wrapper, 6);
        check(transform.hasValue());
        const auto plan =
            CByteTransformPipeline::createImpl(10000, {{transform.value(), 20000}}, ctx);
        check(plan.hasValue());
        const std::string payload(9000, 'A');
        const auto encoded = plan.value().encodeImpl(payload, c, ctx);
        check(encoded.hasValue() && encoded.value().size() < payload.size());
        const auto decoded = plan.value().decodeImpl(encoded.value(), c, ctx);
        check(decoded.hasValue() && decoded.value() == payload);
        for (std::size_t i = 0; i < encoded.value().size(); ++i)
            check(plan.value().decodeImpl(encoded.value().substr(0, i), c, ctx).encounteredError());
        check(plan.value().decodeImpl(encoded.value() + "!", c, ctx).encounteredError());
        const auto limited =
            CByteTransformPipeline::createImpl(10, {{transform.value(), 20000}}, ctx);
        check(limited.hasValue() &&
              limited.value().decodeImpl(encoded.value(), c, ctx).encounteredError());
        const auto exact = tryDeflateTransform(wrapper, 6, 10);
        check(exact.hasValue());
        std::ostringstream out;
        check(exact.value()->encodeImpl(payload, out, ctx).encounteredError() && out.str().empty());
        check(exact.value()->decodeImpl(encoded.value(), out, ctx).encounteredError());
    }
}
} // namespace
int main() {
    test();
}
