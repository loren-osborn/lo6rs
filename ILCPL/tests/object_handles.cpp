#include <ilcpl/ilcpl.hpp>
#include <cstdio>
#include <memory>
#include <utility>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif

#define CHECK(...)                                                                                 \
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
    CHECK(owned && owned.type() == type_id<CItem>());
    CHECK(owned.get<CItem>()->m_value == 7 && !owned.get<int>());
    auto readonly = owned.asConst();
    CHECK(readonly.id() == owned.id() && !readonly.get<CItem>());
    CHECK(readonly.get<const CItem>()->m_value == 7);
    BoundaryValue boundary = owned;
    CHECK(std::get<CObjectHandle>(boundary).id() == owned.id());
    CHECK(!convert<int>(boundary));
    auto id = owned.id();
    {
        auto outer = registry.execution();
        {
            auto inner = registry.execution();
            owned = {};
            readonly = {};
            boundary = CNull{};
            registry.collect();
            CHECK(destroyed == 0);
        }
        CHECK(destroyed == 0);
    }
    CHECK(destroyed == 1);
    auto next = second.make<CItem>(destroyed, 8);
    CHECK(next.id() > id);
    next = {};
    second.collect();
    CHECK(destroyed == 2);
    {
        CItem item(destroyed, 9);
        auto a = registry.borrow(item);
        auto b = registry.borrow(std::as_const(item));
        CHECK(a.id() == b.id() && b.get<const CItem>() == &item && !b.get<CItem>());
        CHECK(a.get<CItem>() == &item);
        CHECK(!second.invalidate(a));
        CHECK(!registry.share(std::shared_ptr<CItem>(&item, [](CItem*) {})));
        CHECK(registry.invalidate(a));
        CHECK(!a && !b && !a.get<CItem>());
        CHECK(!registry.invalidate(a));
        auto fresh = registry.borrow(item);
        CHECK(fresh.id() != a.id());
        CHECK(registry.invalidate(fresh));
        CHECK(destroyed == 2);
    }
    CHECK(destroyed == 3);
    {
        auto shared_ptr = std::make_shared<CItem>(destroyed, 10);
        auto handle = registry.share(shared_ptr);
        auto again = registry.share(shared_ptr);
        CHECK(handle.id() == again.id());
        CHECK(!registry.invalidate(handle));
        shared_ptr.reset();
        handle = {};
        registry.collect();
        CHECK(destroyed == 3 && again.get<CItem>()->m_value == 10);
        again = {};
        registry.collect();
        CHECK(destroyed == 4);
    }
    CHECK(!registry.share(std::shared_ptr<CItem>{}));
    CHECK(!second.invalidate(CObjectHandle{}));
    CObjectHandle expired;
    CObjectHandle retained;
    {
        CItem item(destroyed, 11);
        CObjectRegistry temporary;
        expired = temporary.borrow(item);
        retained = temporary.make<CItem>(destroyed, 12);
    }
    CHECK(!expired && retained.get<CItem>()->m_value == 12);
    CHECK(destroyed == 5);
    retained = {};
    CHECK(destroyed == 6);
    return 0;
}
