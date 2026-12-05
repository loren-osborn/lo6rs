#include <ilcpl/ilcpl.hpp>
#include <array>
#include <cstdio>
#include <memory>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::fprintf(stderr, "native ownership check failed at %d: %s\n", __LINE__, #__VA_ARGS__); return 1; } } while (false)
using namespace ilcpl;
struct Item {
    int* destroyed;
    int value;
    Item(int& count, int n) : destroyed(&count), value(n) {}
    Item(const Item&) = delete;
    Item(Item&&) = delete;
    ~Item() { ++*destroyed; }
    int& cell() { return value; }
};
static int factory_destroyed = 0;
static std::unique_ptr<Item> create(int n) { return std::make_unique<Item>(factory_destroyed, n); }
static std::unique_ptr<Item> empty() { return {}; }
struct Factory {
    std::unique_ptr<Item> create_item(int n) const { return create(n); }
};
static ObjectHandle result_handle(const InvocationResult& result) {
    if (result && result.value)
        if (const auto* handle = std::get_if<ObjectHandle>(&*result.value))
            return *handle;
    return {};
}
int main() {
    int destroyed = 0;
    ObjectRegistry objects;
    TypeCatalog types;
    std::unique_ptr<Item> source = std::make_unique<Item>(destroyed, 7);
    auto* address = source.get();
    auto handle = objects.adopt(source);
    CHECK(handle && !source && handle.get<Item>() == address && handle.ownership() == ObjectOwnership::exclusive);
    auto view = handle.as_const();
    const auto cell = CMethod::bind<&Item::cell, ReturnLifetime::receiver>(types);
    auto alias = result_handle(cell.invoke(objects, handle, {}));
    CHECK(alias && *alias.get<int>() == 7);
    CHECK(!objects.take_unique<Item>(view));
    CHECK(!objects.take_unique<int>(handle));
    CHECK(!objects.take_unique<int>(alias));
    ObjectRegistry separate;
    CHECK(!separate.take_unique<Item>(handle));
    {
        auto execution = objects.execution();
        CHECK(!objects.take_unique<Item>(handle));
        CHECK(handle && alias);
    }
    auto result = objects.take_unique<Item>(handle);
    CHECK(result.get() == address && !handle && !view && !alias && destroyed == 0);
    CHECK(!objects.take_unique<Item>(handle));
    auto moved_back = objects.adopt(result);
    CHECK(moved_back && moved_back.id() != handle.id() && !result);
    CHECK(!handle && !alias);
    moved_back = {}; objects.collect();
    CHECK(destroyed == 1);
    CHECK(!objects.adopt(result));
    {
        auto unique = std::make_unique<Item>(destroyed, 9);
        auto borrowed = objects.borrow(*unique);
        CHECK(!objects.adopt(unique) && unique && borrowed);
        CHECK(objects.invalidate(borrowed));
        CHECK(!objects.take_unique<Item>(borrowed));
    }
    CHECK(destroyed == 2);
    auto ordinary = objects.make<Item>(destroyed, 10);
    CHECK(!objects.take_unique<Item>(ordinary));
    ordinary = {}; objects.collect();
    CHECK(destroyed == 3);
    auto shared = std::make_shared<Item>(destroyed, 11);
    auto shared_handle = objects.share(shared);
    CHECK(!objects.take_unique<Item>(shared_handle));
    shared_handle = {}; shared.reset(); objects.collect();
    CHECK(destroyed == 4);
    const auto factory = CFunction::bind<&create>(types);
    const auto nothing = CFunction::bind<&empty>(types);
    const auto method = CMethod::bind<&Factory::create_item>(types);
    const std::array<BoundaryValue, 1> argument{Number{std::int64_t{23}, {}}};
    CHECK(factory.invoke(argument).error == InvocationError::missing_object_registry);
    CHECK(!factory.invoke(objects, std::array<BoundaryValue, 1>{Null{}}));
    CHECK(factory_destroyed == 0);
    auto returned = result_handle(factory.invoke(objects, argument));
    CHECK(returned && returned.ownership() == ObjectOwnership::exclusive && returned.get<Item>()->value == 23);
    auto extracted = objects.take_unique<Item>(returned);
    CHECK(extracted && !returned && factory_destroyed == 0);
    extracted.reset();
    CHECK(factory_destroyed == 1);
    auto null_result = nothing.invoke(objects, {});
    CHECK(null_result && null_result.value && std::holds_alternative<Null>(*null_result.value));
    auto instance = objects.make<Factory>();
    auto member_result = result_handle(method.invoke(objects, instance, argument));
    CHECK(member_result && member_result.ownership() == ObjectOwnership::exclusive);
    member_result = {}; objects.collect();
    CHECK(factory_destroyed == 2);
    return 0;
}
