#include <ilcpl/ilcpl.hpp>
#include <cstdio>
#include <memory>
#include <utility>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif

#define ILCPL_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__)) {                                                                      \
            std::fprintf(stderr, "handle check failed at %d: %s\n", __LINE__, #__VA_ARGS__);       \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)
using namespace ilcpl;
struct CItem {
    int* m_pDestroyed;
    int m_value;
    CItem(int& count, int n) : m_pDestroyed(&count), m_value(n) {}
    ~CItem() {
        ++*m_pDestroyed;
    }
};
int main() {
    int destroyed = 0;
    CObjectRegistry registry;
    CObjectRegistry second;
    auto owned = registry.make<CItem>(destroyed, 7);
    ILCPL_TEST_CHECK(owned && owned.type() == type_id<CItem>());
    ILCPL_TEST_CHECK(owned.get<CItem>()->m_value == 7 && !owned.get<int>());
    auto readonly = owned.asConst();
    ILCPL_TEST_CHECK(readonly.id() == owned.id() && !readonly.get<CItem>());
    ILCPL_TEST_CHECK(readonly.get<const CItem>()->m_value == 7);
    BoundaryValue boundary = owned;
    ILCPL_TEST_CHECK(std::get<CObjectHandle>(boundary).id() == owned.id());
    ILCPL_TEST_CHECK(!convert<int>(boundary));
    auto id = owned.id();
    {
        auto outer = registry.execution();
        {
            auto inner = registry.execution();
            owned = {};
            readonly = {};
            boundary = CNull{};
            registry.collect();
            ILCPL_TEST_CHECK(destroyed == 0);
        }
        ILCPL_TEST_CHECK(destroyed == 0);
    }
    ILCPL_TEST_CHECK(destroyed == 1);
    auto next = second.make<CItem>(destroyed, 8);
    ILCPL_TEST_CHECK(next.id() > id);
    next = {};
    second.collect();
    ILCPL_TEST_CHECK(destroyed == 2);
    {
        CItem item(destroyed, 9);
        auto a = registry.borrow(item);
        auto b = registry.borrow(std::as_const(item));
        ILCPL_TEST_CHECK(a.id() == b.id() && b.get<const CItem>() == &item && !b.get<CItem>());
        ILCPL_TEST_CHECK(a.get<CItem>() == &item);
        ILCPL_TEST_CHECK(!second.invalidate(a));
        ILCPL_TEST_CHECK(!registry.share(std::shared_ptr<CItem>(&item, [](CItem*) {})));
        ILCPL_TEST_CHECK(registry.invalidate(a));
        ILCPL_TEST_CHECK(!a && !b && !a.get<CItem>());
        ILCPL_TEST_CHECK(!registry.invalidate(a));
        auto fresh = registry.borrow(item);
        ILCPL_TEST_CHECK(fresh.id() != a.id());
        ILCPL_TEST_CHECK(registry.invalidate(fresh));
        ILCPL_TEST_CHECK(destroyed == 2);
    }
    ILCPL_TEST_CHECK(destroyed == 3);
    {
        auto shared_ptr = std::make_shared<CItem>(destroyed, 10);
        auto handle = registry.share(shared_ptr);
        auto again = registry.share(shared_ptr);
        ILCPL_TEST_CHECK(handle.id() == again.id());
        // The same address is not sufficient: independent ownership must reject
        // without changing the original registry entry or its lifetime.
        {
            std::shared_ptr<CItem> unrelated_ptr(shared_ptr.get(), [](CItem*) {});
            ILCPL_TEST_CHECK(!registry.share(unrelated_ptr));
            ILCPL_TEST_CHECK(!registry.share(std::shared_ptr<const CItem>(unrelated_ptr)));
            const auto retained_ptr = handle.getShared<CItem>();
            ILCPL_TEST_CHECK(retained_ptr && !retained_ptr.owner_before(shared_ptr) &&
                             !shared_ptr.owner_before(retained_ptr));
        }
        ILCPL_TEST_CHECK(!registry.invalidate(handle));
        shared_ptr.reset();
        handle = {};
        registry.collect();
        ILCPL_TEST_CHECK(destroyed == 3 && again.get<CItem>()->m_value == 10);
        again = {};
        registry.collect();
        ILCPL_TEST_CHECK(destroyed == 4);
    }
    // Guarded borrowed objects expire without a manual invalidation call.
    // The guard never owns the object, and an address reused by a new lifetime
    // receives a fresh identity rather than reviving expired handles.
    {
        int item = 9;
        auto lifetime_ptr = std::make_shared<int>(0);
        auto guarded = registry.borrowGuarded(item, lifetime_ptr);
        auto constant = registry.borrowGuarded(std::as_const(item), lifetime_ptr);
        ILCPL_TEST_CHECK(guarded && constant && guarded.id() == constant.id());
        ILCPL_TEST_CHECK(guarded.get<int>() == &item && !constant.get<int>());
        auto unrelated_ptr = std::make_shared<int>(0);
        ILCPL_TEST_CHECK(!registry.borrowGuarded(item, unrelated_ptr));
        ILCPL_TEST_CHECK(!registry.borrow(item));
        auto dependent = registry.alias(guarded, destroyed);
        ILCPL_TEST_CHECK(dependent && dependent.get<int>() == &destroyed);
        std::weak_ptr<const void> expired_lifetime = lifetime_ptr;
        lifetime_ptr.reset();
        ILCPL_TEST_CHECK(!guarded && !constant && !dependent);
        ILCPL_TEST_CHECK(!registry.findRegistered(item));
        ILCPL_TEST_CHECK(!registry.borrowGuarded(item, expired_lifetime));
        auto fresh = registry.borrowGuarded(item, unrelated_ptr);
        ILCPL_TEST_CHECK(fresh && fresh.id() != guarded.id());
        registry.collect();
        ILCPL_TEST_CHECK(fresh.get<int>() == &item && !guarded.get<int>());
    }
    ILCPL_TEST_CHECK(!registry.share(std::shared_ptr<CItem>{}));
    ILCPL_TEST_CHECK(!second.invalidate(CObjectHandle{}));
    CObjectHandle expired;
    CObjectHandle retained;
    {
        CItem item(destroyed, 11);
        CObjectRegistry temporary;
        expired = temporary.borrow(item);
        retained = temporary.make<CItem>(destroyed, 12);
    }
    ILCPL_TEST_CHECK(!expired && retained.get<CItem>()->m_value == 12);
    ILCPL_TEST_CHECK(destroyed == 5);
    retained = {};
    ILCPL_TEST_CHECK(destroyed == 6);
    return 0;
}
