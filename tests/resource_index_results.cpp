#include <lo6rs/resources/basic_list.hpp>
#include <lo6rs/resources/index_codec.hpp>
#include <lo6rs/resources/class_catalog.hpp>
#include <sstream>
#include <cstdlib>
using namespace lo6rs;
using namespace lo6rs::resources;
namespace {
struct Tag {
    using Dependencies = CDependencies<>;
};
using Catalog = DynamicResourceList<int, Tag>;
Catalog& catalog() {
    static Catalog list({"numbers", "Numbers"});
    return list;
}
using Ref = CResourceIndex<catalog, true>;
using Required = CResourceIndex<catalog>;
void check(bool b) {
    if (!b)
        std::abort();
}
using namespace lo6rs::serialization;
template <class F> void codecCheck(const Ref& ref, const CContext& c, CCallStackDebugContext& ctx) {
    using Codec = CCodec<Ref, F>;
    std::ostringstream out, expected;
    check(Codec::writeChecked(out, ref, c, ctx).hasValue());
    CCodec<std::string, F>::write(expected, "a", c);
    check(out.str() == expected.str());
    std::istringstream input(out.str());
    const auto decoded = Codec::readChecked(input, c, ctx);
    check(decoded.hasValue() && decoded.value().index() == ref.index() &&
          &decoded.value().catalog() == &ref.catalog());
    std::ostringstream invalid;
    CCodec<std::string, F>::write(invalid, "missing", c);
    std::istringstream malformed(invalid.str());
    check(Codec::readChecked(malformed, c, ctx).encounteredError());
    std::istringstream truncated;
    check(Codec::readChecked(truncated, c, ctx).encounteredError());
}
} // namespace
int main() {
    auto& list = catalog();
    auto a = list.appendNamed("a", [] { return std::make_unique<int>(1); });
    auto b = list.appendNamed("b", [] { return std::make_unique<int>(2); });
    auto local = std::make_shared<Catalog>(CName{"numbers", "Numbers"}, Catalog::Edges{},
                                           CAsciibetical{}, ListRegistration::CONTEXT_LOCAL);
    auto local_a = local->appendNamed("a", [] { return std::make_unique<int>(10); });
    CCallStackDebugContext ctx;
    check(Required::createImpl(-1, ctx).encounteredError());
    check(Ref::createImpl(999, ctx).encounteredError());
    auto made = Ref::createImpl(a, ctx);
    check(made.hasValue() && list.count(a) == 1);
    auto ref = lo6rs::detail::take_fresh_success(std::move(made));
    check(ref.index() == a && !list.resident(a));
    CContext global;
    codecCheck<CText>(ref, global, ctx);
    codecCheck<CBinary>(ref, global, ctx);
    codecCheck<CWire>(ref, global, ctx);
    check(list.count(a) == 1);
    auto accept = [](const auto&, auto, auto, auto&) -> CResult<std::monostate> {
        return std::monostate{};
    };
    auto reject = [&](const auto& old_ref, auto old, auto next,
                      auto& callback_ctx) -> CResult<std::monostate> {
        check(old_ref.index() == a && old == a && next == b && list.count(a) == 1 &&
              list.count(b) == 1);
        LO6RS_FAIL(callback_ctx, CError(ErrorCode::INVALID_RESOURCE_OPERATION, "rejected change"));
    };
    auto rejected = ref.setImpl(b, reject, ctx);
    check(rejected.encounteredError() && ref.index() == a && list.count(a) == 1 &&
          list.count(b) == 0);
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
    try {
        (void)ref.setImpl(b, reject, throwing);
    } catch (const CException& e) {
        caught = e.error().code() == ErrorCode::INVALID_RESOURCE_OPERATION;
    }
    check(caught && ref.index() == a && list.count(a) == 1 && list.count(b) == 0);
#endif
    // The legacy callback boundary shares the same staged-retention cleanup.
    // A rejected or reentrant change must leave the stack reusable and preserve
    // the exact exception, not only its category.
    const auto failure = std::make_exception_ptr(std::logic_error("legacy rejection"));
    auto legacy_reject = [&](const auto& old_ref, auto old, auto next) {
        check(old_ref.index() == a && old == a && next == b && list.count(b) == 1);
        std::rethrow_exception(failure);
    };
    const auto legacy_failed = ref.trySet(b, legacy_reject);
    check(!legacy_failed.m_bSuccess && legacy_failed.m_error == failure);
    check(ref.index() == a && list.count(a) == 1 && list.count(b) == 0);
    auto legacy_accept = [](const auto&, auto, auto) {};
    const auto legacy_reentered = ref.trySet(b, [&](const auto&, auto, auto) {
        const auto inner = ref.trySet(-1, legacy_accept);
        check(!inner.m_bSuccess && inner.m_error);
        std::rethrow_exception(inner.m_error);
    });
    check(!legacy_reentered.m_bSuccess && ref.index() == a && list.count(b) == 0);
    check(ref.trySet(b, legacy_accept).m_bSuccess && ref.index() == b && list.count(b) == 1);
    check(ref.trySet(a, legacy_accept).m_bSuccess && ref.index() == a && list.count(b) == 0);
    check(ref.setImpl(b, accept, ctx).hasValue() && ref.index() == b && list.count(b) == 1 &&
          list.count(a) == 0);
    const auto local_ref = Ref::createImpl(local_a, local, ctx);
    check(local_ref.hasValue() && local->count(local_a) == 1);
    check(ref.setImpl(local_ref.value(), accept, ctx).hasValue());
    check(&ref.catalog() == local.get() && local->count(local_a) == 2 && list.count(b) == 0);
    auto same_catalog = ref.withIndexImpl(-1, ctx);
    check(same_catalog.hasValue() && !same_catalog.value() &&
          &same_catalog.value().catalog() == local.get());
    CContext local_context;
    local_context.knowledge().m_pAssetContext = std::make_shared<CAssetContext>();
    check(local_context.knowledge().m_pAssetContext->tryBindCatalog(local).hasValue());
    codecCheck<CText>(ref, local_context, ctx);
    codecCheck<CBinary>(ref, local_context, ctx);
    codecCheck<CWire>(ref, local_context, ctx);
    check(ref.setImpl(-1, accept, ctx).hasValue() && local->count(local_a) == 1);
    CClassResourceList classes;
    (void)CObject::GetStaticClassInfo();
    const auto class_id = classes.findIdImpl("lo6rs::CObject", false, ctx);
    check(class_id.hasValue());
    const auto name = classes.itemNameImpl(class_id.value(), ctx);
    check(name.hasValue() && name.value()->m_programmatic == "lo6rs::CObject");
    check(classes.findIdImpl("not registered", false, ctx).encounteredError());
}
