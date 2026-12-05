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
struct Item {
    int* destroyed;
    int value;
    Item(int& count, int n) : destroyed(&count), value(n) {}
    ~Item() {
        ++*destroyed;
    }
};
int main() {
    int destroyed = 0;
    ObjectRegistry registry;
    ObjectRegistry second;
    auto owned = registry.make<Item>(destroyed, 7);
    CHECK(owned && owned.type() == type_id<Item>());
    CHECK(owned.get<Item>()->value == 7 && !owned.get<int>());
    auto readonly = owned.as_const();
    CHECK(readonly.id() == owned.id() && !readonly.get<Item>());
    CHECK(readonly.get<const Item>()->value == 7);
    BoundaryValue boundary = owned;
    CHECK(std::get<ObjectHandle>(boundary).id() == owned.id());
    CHECK(!convert<int>(boundary));
    auto id = owned.id();
    {
        auto outer = registry.execution();
        {
            auto inner = registry.execution();
            owned = {};
            readonly = {};
            boundary = Null{};
            registry.collect();
            CHECK(destroyed == 0);
        }
        CHECK(destroyed == 0);
    }
    CHECK(destroyed == 1);
    auto next = second.make<Item>(destroyed, 8);
    CHECK(next.id() > id);
    next = {};
    second.collect();
    CHECK(destroyed == 2);
    {
        Item item(destroyed, 9);
        auto a = registry.borrow(item);
        auto b = registry.borrow(std::as_const(item));
        CHECK(a.id() == b.id() && b.get<const Item>() == &item && !b.get<Item>());
        CHECK(a.get<Item>() == &item);
        CHECK(!second.invalidate(a));
        CHECK(!registry.share(std::shared_ptr<Item>(&item, [](Item*) {})));
        CHECK(registry.invalidate(a));
        CHECK(!a && !b && !a.get<Item>());
        CHECK(!registry.invalidate(a));
        auto fresh = registry.borrow(item);
        CHECK(fresh.id() != a.id());
        CHECK(registry.invalidate(fresh));
        CHECK(destroyed == 2);
    }
    CHECK(destroyed == 3);
    {
        auto shared = std::make_shared<Item>(destroyed, 10);
        auto handle = registry.share(shared);
        auto again = registry.share(shared);
        CHECK(handle.id() == again.id());
        CHECK(!registry.invalidate(handle));
        shared.reset();
        handle = {};
        registry.collect();
        CHECK(destroyed == 3 && again.get<Item>()->value == 10);
        again = {};
        registry.collect();
        CHECK(destroyed == 4);
    }
    CHECK(!registry.share(std::shared_ptr<Item>{}));
    CHECK(!second.invalidate(ObjectHandle{}));
    ObjectHandle expired;
    ObjectHandle retained;
    {
        Item item(destroyed, 11);
        ObjectRegistry temporary;
        expired = temporary.borrow(item);
        retained = temporary.make<Item>(destroyed, 12);
    }
    CHECK(!expired && retained.get<Item>()->value == 12);
    CHECK(destroyed == 5);
    retained = {};
    CHECK(destroyed == 6);
    return 0;
}
