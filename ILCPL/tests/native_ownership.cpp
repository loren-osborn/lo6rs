#include <ilcpl/ilcpl.hpp>
#include <array>
#include <cstdio>
#include <memory>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__)) {                                                                      \
            std::fprintf(stderr, "native ownership check failed at %d: %s\n", __LINE__,            \
                         #__VA_ARGS__);                                                            \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)
using namespace ilcpl;
struct Item {
    int* destroyed;
    int value;
    Item(int& count, int n) : destroyed(&count), value(n) {}
    Item(const Item&) = delete;
    Item(Item&&) = delete;
    ~Item() {
        ++*destroyed;
    }
    int& cell() {
        return value;
    }
};
static int factory_destroyed = 0;
static std::unique_ptr<Item> create(int n) {
    return std::make_unique<Item>(factory_destroyed, n);
}
static std::unique_ptr<Item> empty() {
    return {};
}
static std::shared_ptr<Item> create_shared(int n) {
    return std::make_shared<Item>(factory_destroyed, n);
}
static std::shared_ptr<Item> empty_shared() {
    return {};
}
static std::shared_ptr<Item> shared_source;
static std::shared_ptr<const Item> get_const_shared() {
    return shared_source;
}
static std::shared_ptr<Item> get_shared() {
    return shared_source;
}
struct SharedBase {
    int value = 8;
};
struct SharedPrefix {
    int prefix = 1;
};
struct SharedDerived : SharedPrefix, SharedBase {};
static std::shared_ptr<SharedBase> saved_base;
static int shared_calls = 0;
static int retain_shared(std::shared_ptr<SharedBase> object) {
    ++shared_calls;
    saved_base = std::move(object);
    return saved_base ? saved_base->value : -1;
}
static int read_const_shared(std::shared_ptr<const SharedBase> object) {
    ++shared_calls;
    return object ? object->value : -1;
}
static int read_exact_shared(std::shared_ptr<SharedDerived> object) {
    ++shared_calls;
    return object ? object->value + 1 : -1;
}
static std::shared_ptr<SharedDerived> echo_shared(std::shared_ptr<SharedDerived> object) {
    return object;
}
struct SharedConsumer {
    std::shared_ptr<SharedBase> value;
    explicit SharedConsumer(std::shared_ptr<SharedBase> object) : value(std::move(object)) {}
    int read(std::shared_ptr<const SharedBase> object) const {
        return object ? object->value : -1;
    }
};
struct Factory {
    std::unique_ptr<Item> create_item(int n) const {
        return create(n);
    }
    std::shared_ptr<Item> create_shared_item(int n) const {
        return create_shared(n);
    }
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
    CTypeCatalog types;
    std::unique_ptr<Item> source = std::make_unique<Item>(destroyed, 7);
    auto* address = source.get();
    auto handle = objects.adopt(source);
    CHECK(handle && !source && handle.get<Item>() == address &&
          handle.ownership() == ObjectOwnership::exclusive);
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
    moved_back = {};
    objects.collect();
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
    ordinary = {};
    objects.collect();
    CHECK(destroyed == 3);
    auto shared = std::make_shared<Item>(destroyed, 11);
    auto shared_handle = objects.share(shared);
    CHECK(!objects.take_unique<Item>(shared_handle));
    shared_handle = {};
    shared.reset();
    objects.collect();
    CHECK(destroyed == 4);
    const auto factory = CFunction::bind<&create>(types);
    const auto nothing = CFunction::bind<&empty>(types);
    const auto method = CMethod::bind<&Factory::create_item>(types);
    const std::array<BoundaryValue, 1> argument{Number{std::int64_t{23}, {}}};
    CHECK(factory.invoke(argument).error == InvocationError::missing_object_registry);
    CHECK(!factory.invoke(objects, std::array<BoundaryValue, 1>{Null{}}));
    CHECK(factory_destroyed == 0);
    auto returned = result_handle(factory.invoke(objects, argument));
    CHECK(returned && returned.ownership() == ObjectOwnership::exclusive &&
          returned.get<Item>()->value == 23);
    auto extracted = objects.take_unique<Item>(returned);
    CHECK(extracted && !returned && factory_destroyed == 0);
    extracted.reset();
    CHECK(factory_destroyed == 1);
    auto null_result = nothing.invoke(objects, {});
    CHECK(null_result && null_result.value && std::holds_alternative<Null>(*null_result.value));
    auto instance = objects.make<Factory>();
    auto member_result = result_handle(method.invoke(objects, instance, argument));
    CHECK(member_result && member_result.ownership() == ObjectOwnership::exclusive);
    member_result = {};
    objects.collect();
    CHECK(factory_destroyed == 2);

    const auto shared_factory = CFunction::bind<&create_shared>(types);
    const auto shared_nothing = CFunction::bind<&empty_shared>(types);
    const auto const_factory = CFunction::bind<&get_const_shared>(types);
    const auto existing_factory = CFunction::bind<&get_shared>(types);
    const auto shared_method = CMethod::bind<&Factory::create_shared_item>(types);
    CHECK(shared_factory.invoke(argument).error == InvocationError::missing_object_registry);
    auto fresh = result_handle(shared_factory.invoke(objects, argument));
    CHECK(fresh && fresh.ownership() == ObjectOwnership::shared && fresh.get<Item>()->value == 23);
    CHECK(!objects.take_unique<Item>(fresh));
    fresh = {};
    objects.collect();
    CHECK(factory_destroyed == 3);
    auto shared_null = shared_nothing.invoke(objects, {});
    CHECK(shared_null && shared_null.value && std::holds_alternative<Null>(*shared_null.value));
    shared_source = create_shared(42);
    auto original_shared = objects.share(shared_source);
    auto same = result_handle(existing_factory.invoke(objects, {}));
    auto readonly = result_handle(const_factory.invoke(objects, {}));
    CHECK(same && same.id() == original_shared.id());
    CHECK(readonly && readonly.id() == same.id() && readonly.is_const());
    CHECK(!readonly.get<Item>() && readonly.get<const Item>()->value == 42);
    shared_source.reset();
    same = {};
    original_shared = {};
    objects.collect();
    CHECK(factory_destroyed == 3);
    readonly = {};
    objects.collect();
    CHECK(factory_destroyed == 4);
    auto shared_member = result_handle(shared_method.invoke(objects, instance, argument));
    CHECK(shared_member && shared_member.ownership() == ObjectOwnership::shared);
    shared_member = {};
    objects.collect();
    CHECK(factory_destroyed == 5);

    shared_source = create_shared(9);
    auto borrowed_conflict = objects.borrow(*shared_source);
    CHECK(existing_factory.invoke(objects, {}).error == InvocationError::invalid_return_lifetime);
    CHECK(borrowed_conflict && objects.invalidate(borrowed_conflict));
    shared_source.reset();
    CHECK(factory_destroyed == 6);
    // An alias of an empty shared_ptr has an address but does not own it.
    Item unmanaged(factory_destroyed, 10);
    shared_source = std::shared_ptr<Item>(std::shared_ptr<Item>{}, &unmanaged);
    CHECK(existing_factory.invoke(objects, {}).error == InvocationError::invalid_return_lifetime);
    shared_source.reset();
    const auto retain = CFunction::bind<&retain_shared>(types);
    const auto read = CFunction::bind<&read_const_shared>(types);
    const auto exact = CFunction::bind<&read_exact_shared>(types);
    const auto echo = CFunction::bind<&echo_shared>(types);
    const auto construct = CConstructor::bind<SharedConsumer, std::shared_ptr<SharedBase>>(types);
    const auto read_method = CMethod::bind<&SharedConsumer::read>(types);
    auto native_shared = std::make_shared<SharedDerived>();
    std::weak_ptr<SharedDerived> weak = native_shared;
    auto shared_derived = objects.share(native_shared);
    std::array<BoundaryValue, 1> shared_arg{shared_derived};
    CHECK(!retain.invoke(objects, shared_arg) && shared_calls == 0);
    objects.register_base<SharedDerived, SharedBase>();
    CHECK(retain.invoke(shared_arg).error == InvocationError::missing_object_registry);
    CHECK(retain.invoke(objects, shared_arg) && shared_calls == 1);
    CHECK(saved_base.get() == static_cast<SharedBase*>(native_shared.get()));
    CHECK(!saved_base.owner_before(native_shared) && !native_shared.owner_before(saved_base));
    CHECK(result_handle(echo.invoke(objects, shared_arg)).id() == shared_derived.id());
    CHECK(read.invoke(objects, std::array<BoundaryValue, 1>{shared_derived.as_const()}));
    CHECK(!retain.invoke(objects, std::array<BoundaryValue, 1>{shared_derived.as_const()}));
    const std::array<OverloadCandidate, 2> shared_overloads{{{retain}, {exact}}};
    const auto selected = invoke_overload(objects, shared_overloads, shared_arg).invocation;
    CHECK(selected && selected.value &&
          std::get<std::int64_t>(std::get<Number>(*selected.value).storage) == 9);
    const std::array<OverloadCandidate, 2> qualified_overloads{{{retain}, {read}}};
    const auto qualified = invoke_overload(objects, qualified_overloads, shared_arg).invocation;
    CHECK(qualified && qualified.value &&
          std::get<std::int64_t>(std::get<Number>(*qualified.value).storage) == 8);
    auto constructed = result_handle(construct.invoke(objects, shared_arg));
    CHECK(constructed && constructed.get<SharedConsumer>()->value == saved_base);
    CHECK(read_method.invoke(objects, constructed, shared_arg));
    auto owned = objects.make<SharedDerived>();
    SharedDerived external;
    auto borrowed = objects.borrow(external);
    auto unique = std::make_unique<SharedDerived>();
    auto exclusive = objects.adopt(unique);
    auto dependent = objects.alias(shared_derived, native_shared->prefix);
    const auto before = shared_calls;
    for (auto bad : {owned, borrowed, exclusive, dependent, ObjectHandle{}})
        CHECK(!retain.invoke(objects, std::array<BoundaryValue, 1>{bad}));
    CHECK(shared_calls == before);
    CHECK(objects.invalidate(borrowed));
    CHECK(!retain.invoke(objects, shared_arg, ConversionPolicy{-1}));
    native_shared.reset();
    shared_arg[0] = Null{};
    shared_derived = {};
    dependent = {};
    constructed = {};
    objects.collect();
    CHECK(!weak.expired() && saved_base);
    CHECK(retain.invoke(objects, std::array<BoundaryValue, 1>{Null{}}) && !saved_base);
    CHECK(weak.expired());
    return 0;
}
