#include <lo6rs/graph/identity.hpp>
#include <cstdlib>
#include <limits>

using namespace lo6rs;
namespace graph = lo6rs::serialization::detail;
namespace {
void check(bool value) {
    if (!value)
        std::abort();
}
} // namespace
int main() {
    graph::CAddressIdentity32 allocator;
    CCallStackDebugContext ctx;
    auto rejects = [](const auto& result) {
        check(result.encounteredError() &&
              result.getError()->code() == ErrorCode::INVALID_OBJECT_IDENTITY);
    };
    rejects(allocator.reserveImpl(0, ctx));
    rejects(allocator.reserveSpellingImpl("", ctx));
    rejects(allocator.reserveSpellingImpl("01", ctx));
    rejects(allocator.reserveSpellingImpl("4294967296", ctx));
    check(allocator.reserveSpellingImpl("4294967295", ctx).hasValue());
    rejects(allocator.reserveImpl(UINT32_MAX, ctx));
    // Collision at the largest ID wraps to one; zero is never allocated.
    const auto wrapped = allocator.assignImpl(UINT32_MAX, ctx);
    check(wrapped.hasValue() && wrapped.value() == 1);
    const auto folded = allocator.assignImpl(UINT64_C(0x100000001), ctx);
    check(folded.hasValue() && folded.value() == 2);
    check(allocator.reserveSpellingImpl("3", ctx).hasValue());
    rejects(allocator.reserveSpellingImpl("3", ctx));
    const auto next = allocator.assignImpl(3, ctx);
    check(next.hasValue() && next.value() == 4);
    graph::GraphIndices indices{{"second", 5}, {"first", 0}};
    const auto found = graph::graph_index_impl("first", indices, ctx);
    check(found.hasValue() && found.value() == 0);
    const auto missing = graph::graph_index_impl("missing", indices, ctx);
    rejects(missing);
    check(missing.context() && missing.context()->m_operation == "resolve graph identity");
    check(indices.size() == 2);
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)allocator.reserveImpl(3, throwing);
    } catch (const CSpecificException<CError>& error) {
        caught = error.error().code() == ErrorCode::INVALID_OBJECT_IDENTITY;
    }
    check(caught);
#endif
}
