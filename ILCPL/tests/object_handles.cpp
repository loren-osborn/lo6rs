#include <ilcpl/ilcpl.hpp>
#include <cstdio>
#include <memory>
#include <utility>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif

#define ILCPL_TEST_CHECK(...)                                                                                 \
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
        ILCPL_TEST_CHECK(!registry.invalidate(handle));
        shared_ptr.reset();
        handle = {};
        registry.collect();
        ILCPL_TEST_CHECK(destroyed == 3 && again.get<CItem>()->m_value == 10);
        again = {};
        registry.collect();
        ILCPL_TEST_CHECK(destroyed == 4);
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
