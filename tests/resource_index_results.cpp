#include <lo6rs/resources/basic_list.hpp>
#include <lo6rs/resources/index.hpp>
#include <cstdlib>
using namespace lo6rs;
using namespace lo6rs::resources;
namespace {
struct Tag { using Dependencies = CDependencies<>; };
using Catalog = DynamicResourceList<int, Tag>;
Catalog& catalog() { static Catalog list({"numbers", "Numbers"}); return list; }
using Ref = CResourceIndex<catalog, true>;
using Required = CResourceIndex<catalog>;
void check(bool b) { if (!b) std::abort(); }
}
int main() {
    auto& list = catalog();
    auto a = list.appendNamed("a", [] { return std::make_unique<int>(1); });
    auto b = list.appendNamed("b", [] { return std::make_unique<int>(2); });
    auto local = std::make_shared<Catalog>(CName{"numbers", "Numbers"}, Catalog::Edges{}, CAsciibetical{}, ListRegistration::CONTEXT_LOCAL);
    auto local_a = local->appendNamed("a", [] { return std::make_unique<int>(10); });
    CCallStackDebugContext ctx;
    check(Required::createImpl(-1, ctx).encounteredError());
    check(Ref::createImpl(999, ctx).encounteredError());
    auto made = Ref::createImpl(a, ctx);
    check(made.hasValue() && list.count(a) == 1);
    auto ref = detail::take_fresh_success(std::move(made));
    check(ref.index() == a && !list.resident(a));
    auto accept = [](const auto&, auto, auto, auto&) -> CResult<std::monostate> { return std::monostate{}; };
    auto reject = [&](const auto& old_ref, auto old, auto next, auto& callback_ctx) -> CResult<std::monostate> {
        check(old_ref.index() == a && old == a && next == b && list.count(a) == 1 && list.count(b) == 1);
        LO6RS_FAIL(callback_ctx, CError(ErrorCode::INVALID_RESOURCE_OPERATION, "rejected change"));
    };
    auto rejected = ref.setImpl(b, reject, ctx);
    check(rejected.encounteredError() && ref.index() == a && list.count(a) == 1 && list.count(b) == 0);
    check(ref.setImpl(999, accept, ctx).encounteredError());
    auto reenter = [&](const auto&, auto, auto, auto& callback_ctx) -> CResult<std::monostate> {
        const auto inner = ref.setImpl(-1, accept, callback_ctx);
        check(inner.encounteredError());
        return CResult<std::monostate>::propagateFailure(inner);
    };
    check(ref.setImpl(b, reenter, ctx).encounteredError() && list.count(b) == 0);
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try { (void)ref.setImpl(b, reject, throwing); }
    catch (const CException& e) { caught = e.error().code() == ErrorCode::INVALID_RESOURCE_OPERATION; }
    check(caught && ref.index() == a && list.count(a) == 1 && list.count(b) == 0);
#endif
    check(ref.setImpl(b, accept, ctx).hasValue() && ref.index() == b && list.count(b) == 1 && list.count(a) == 0);
    const auto local_ref = Ref::createImpl(local_a, local, ctx);
    check(local_ref.hasValue() && local->count(local_a) == 1);
    check(ref.setImpl(local_ref.value(), accept, ctx).hasValue());
    check(&ref.catalog() == local.get() && local->count(local_a) == 2 && list.count(b) == 0);
    auto same_catalog = ref.withIndexImpl(-1, ctx);
    check(same_catalog.hasValue() && !same_catalog.value() && &same_catalog.value().catalog() == local.get());
    check(ref.setImpl(-1, accept, ctx).hasValue() && local->count(local_a) == 1);
}
