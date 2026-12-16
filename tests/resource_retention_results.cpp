#include <lo6rs/resources/basic_list.hpp>
#include <lo6rs/resources/class_catalog.hpp>
#include <cstdlib>
using namespace lo6rs;
using namespace lo6rs::resources;
namespace {
struct Tag {
    using Dependencies = CDependencies<>;
};
struct Other {
    using Dependencies = CDependencies<>;
};
void check(bool value) {
    if (!value)
        std::abort();
}
} // namespace
int main() {
    DynamicResourceList<int, Tag> list({"numbers", "Numbers"});
    DynamicResourceList<int, Other> other({"other", "Other"});
    auto a = list.appendNamed("a", [] { return std::make_unique<int>(1); });
    auto b = list.appendNamed("b", [] { return std::make_unique<int>(2); });
    list.erase(b);
    CCallStackDebugContext ctx;
    CResourceList& erased = list;
    check(erased.supportsResultRetention());
    auto id = erased.findIdImpl("a", true, ctx);
    check(id.hasValue() && id.value() == a);
    check(erased.findIdImpl("b", true, ctx).encounteredError());
    check(erased.itemNameImpl(b, ctx).encounteredError());
    check(erased.retainImpl(b, ctx).encounteredError());
    check(erased.releaseImpl(a, ctx).getError()->code() == ErrorCode::INVALID_RESOURCE_OPERATION);
    check(erased.retainImpl(a, ctx).hasValue() && list.count(a) == 1 && !list.resident(a));
    {
        catalog_detail::CLoadingScope scope(&other);
        check(erased.retainImpl(a, ctx).getError()->code() ==
              ErrorCode::INVALID_RESOURCE_OPERATION);
        check(list.count(a) == 1);
    }
    check(erased.releaseImpl(a, ctx).hasValue() && list.count(a) == 0);
    list.preload(a);
    check(list.purgeCandidateCount() == 1);
    check(erased.retainImpl(a, ctx).hasValue() && list.purgeCandidateCount() == 0);
    check(erased.releaseImpl(a, ctx).hasValue() && list.purgeCandidateCount() == 1);
    check(list.purge() == 1 && !list.resident(a));
    auto overflow = catalog_detail::increment_count_impl(DELETED_REFCOUNT - 1, ctx);
    check(overflow.getError()->code() == ErrorCode::RESOURCE_RETENTION_OVERFLOW);
    auto last = catalog_detail::increment_count_impl(DELETED_REFCOUNT - 2, ctx);
    check(last.hasValue() && last.value() == DELETED_REFCOUNT - 1);
    check(catalog_detail::decrement_count_impl(DELETED_REFCOUNT, ctx).encounteredError());
    (void)CObject::GetStaticClassInfo();
    CClassResourceList classes;
    auto class_id = classes.findId("lo6rs::CObject");
    check(classes.retainImpl(class_id, ctx).hasValue() && classes.count(class_id) == 1);
    check(classes.releaseImpl(class_id, ctx).hasValue() && classes.count(class_id) == 0);
    check(classes.releaseImpl(class_id, ctx).encounteredError());
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)erased.retainImpl(b, throwing);
    } catch (const CException& e) {
        caught = e.error().code() == ErrorCode::PROPERTY_RANGE_VIOLATION;
    }
    check(caught);
#endif
}
