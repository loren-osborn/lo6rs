#include <lo6rs/stream/array_transforms.hpp>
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
    check(tryPlanarByteTransform({1, 0, 2, 1}).encounteredError());
    check(tryPlanarByteTransform({1, SIZE_MAX, 2, 2}).encounteredError());
    check(tryPlanarByteTransform({SIZE_MAX, 2, 2, 1}).encounteredError());
    check(tryPlanarByteTransform({1, 2, 2, 1, 3}).encounteredError());
    check(tryPlanarByteTransform({1, 2, 2, 1, 4, {1, 1}}).encounteredError());
    check(tryPlanarByteTransform({1, 2, 2, 1, 4, {0, 2}}).encounteredError());
    const auto transform = tryPlanarByteTransform({2, 2, 2, 1, 5, {1, 0}});
    check(transform.hasValue());
    const auto plan = CByteTransformPipeline::createImpl(10, {{transform.value(), 10}}, ctx);
    check(plan.hasValue());
    const auto forward = plan.value().encodeImpl("aAbBxcCdDy", c, ctx);
    check(forward.hasValue() && forward.value() == "ABCDabcdxy");
    const auto inverse = plan.value().decodeImpl(forward.value(), c, ctx);
    check(inverse.hasValue() && inverse.value() == "aAbBxcCdDy");
    check(plan.value().decodeImpl("ABCDabcdx", c, ctx).encounteredError());
    check(plan.value().encodeImpl("aAbBxcCdD", c, ctx).encounteredError());
    c.limits().m_maxGraphBytes = 9;
    check(plan.value().decodeImpl(forward.value(), c, ctx).encounteredError());
    const auto empty = tryPlanarByteTransform({0, 2, 2, 1});
    check(empty.hasValue());
    std::ostringstream out;
    const auto done = empty.value()->encodeImpl("", out, ctx);
    check(done.hasValue() && done.value() == 0 && out.str().empty());
    std::ostringstream invalid;
    invalid.setstate(std::ios::badbit);
    check(transform.value()->encodeImpl("aAbBxcCdDy", invalid, ctx).encounteredError());
}
} // namespace
int main() {
    test();
}
