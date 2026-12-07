#include <ilcpl/ilcpl.hpp>
#include <array>
#include <cstdio>
#include <memory>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif
#define ILCPL_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__)) {                                                                      \
            std::fprintf(stderr, "native ownership check failed at %d: %s\n", __LINE__,            \
                         #__VA_ARGS__);                                                            \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)
using namespace ilcpl;
struct CItem {
    int* m_pDestroyed;
    int m_value;
    CItem(int& count, int n) : m_pDestroyed(&count), m_value(n) {}
    CItem(const CItem&) = delete;
    CItem(CItem&&) = delete;
    ~CItem() {
        ++*m_pDestroyed;
    }
    int& cell() {
        return m_value;
    }
};
static int g_factoryDestroyed = 0;
static std::unique_ptr<CItem> create(int n) {
    return std::make_unique<CItem>(g_factoryDestroyed, n);
}
static std::unique_ptr<CItem> empty() {
    return {};
}
static std::shared_ptr<CItem> create_shared(int n) {
    return std::make_shared<CItem>(g_factoryDestroyed, n);
}
static std::shared_ptr<CItem> empty_shared() {
    return {};
}
static std::shared_ptr<CItem> g_pSharedSource;
static std::shared_ptr<const CItem> get_const_shared() {
    return g_pSharedSource;
}
static std::shared_ptr<CItem> get_shared() {
    return g_pSharedSource;
}
struct CSharedBase {
    int m_value = 8;
};
struct CSharedPrefix {
    int m_prefix = 1;
};
struct CSharedDerived : CSharedPrefix, CSharedBase {};
static std::shared_ptr<CSharedBase> g_pSavedBase;
static int g_sharedCalls = 0;
static int retain_shared(std::shared_ptr<CSharedBase> object_ptr) {
    ++g_sharedCalls;
    g_pSavedBase = std::move(object_ptr);
    return g_pSavedBase ? g_pSavedBase->m_value : -1;
}
static int read_const_shared(std::shared_ptr<const CSharedBase> object_ptr) {
    ++g_sharedCalls;
    return object_ptr ? object_ptr->m_value : -1;
}
static int read_exact_shared(std::shared_ptr<CSharedDerived> object_ptr) {
    ++g_sharedCalls;
    return object_ptr ? object_ptr->m_value + 1 : -1;
}
static std::shared_ptr<CSharedDerived> echo_shared(std::shared_ptr<CSharedDerived> object_ptr) {
    return object_ptr;
}
struct CSharedConsumer {
    std::shared_ptr<CSharedBase> m_pValue;
    explicit CSharedConsumer(std::shared_ptr<CSharedBase> object_ptr)
        : m_pValue(std::move(object_ptr)) {}
    int read(std::shared_ptr<const CSharedBase> object_ptr) const {
        return object_ptr ? object_ptr->m_value : -1;
    }
};
struct CFactory {
    std::unique_ptr<CItem> createItem(int n) const {
        return create(n);
    }
    std::shared_ptr<CItem> createSharedItem(int n) const {
        return create_shared(n);
    }
};
static CObjectHandle result_handle(const CInvocationResult& result) {
    if (result && result.m_value)
        if (const auto* handle_ptr = std::get_if<CObjectHandle>(&*result.m_value))
            return *handle_ptr;
    return {};
}
int main() {
    int destroyed = 0;
    CObjectRegistry objects;
    CTypeCatalog types;
    std::unique_ptr<CItem> source_ptr = std::make_unique<CItem>(destroyed, 7);
    auto* address_ptr = source_ptr.get();
    auto handle = objects.adopt(source_ptr);
    ILCPL_TEST_CHECK(handle && !source_ptr && handle.get<CItem>() == address_ptr &&
                     handle.ownership() == ObjectOwnership::EXCLUSIVE);
    auto view = handle.asConst();
    const auto cell = CMethod::bind<&CItem::cell, ReturnLifetime::RECEIVER>(types);
    auto alias = result_handle(cell.invoke(objects, handle, {}));
    ILCPL_TEST_CHECK(alias && *alias.get<int>() == 7);
    ILCPL_TEST_CHECK(!objects.takeUnique<CItem>(view));
    ILCPL_TEST_CHECK(!objects.takeUnique<int>(handle));
    ILCPL_TEST_CHECK(!objects.takeUnique<int>(alias));
    CObjectRegistry separate;
    ILCPL_TEST_CHECK(!separate.takeUnique<CItem>(handle));
    {
        auto execution = objects.execution();
        ILCPL_TEST_CHECK(!objects.takeUnique<CItem>(handle));
        ILCPL_TEST_CHECK(handle && alias);
    }
    auto result_ptr = objects.takeUnique<CItem>(handle);
    ILCPL_TEST_CHECK(result_ptr.get() == address_ptr && !handle && !view && !alias &&
                     destroyed == 0);
    ILCPL_TEST_CHECK(!objects.takeUnique<CItem>(handle));
    auto moved_back = objects.adopt(result_ptr);
    ILCPL_TEST_CHECK(moved_back && moved_back.id() != handle.id() && !result_ptr);
    ILCPL_TEST_CHECK(!handle && !alias);
    moved_back = {};
    objects.collect();
    ILCPL_TEST_CHECK(destroyed == 1);
    ILCPL_TEST_CHECK(!objects.adopt(result_ptr));
    {
        auto unique_ptr = std::make_unique<CItem>(destroyed, 9);
        auto borrowed = objects.borrow(*unique_ptr);
        ILCPL_TEST_CHECK(!objects.adopt(unique_ptr) && unique_ptr && borrowed);
        ILCPL_TEST_CHECK(objects.invalidate(borrowed));
        ILCPL_TEST_CHECK(!objects.takeUnique<CItem>(borrowed));
    }
    ILCPL_TEST_CHECK(destroyed == 2);
    auto ordinary = objects.make<CItem>(destroyed, 10);
    ILCPL_TEST_CHECK(!objects.takeUnique<CItem>(ordinary));
    ordinary = {};
    objects.collect();
    ILCPL_TEST_CHECK(destroyed == 3);
    auto shared_ptr = std::make_shared<CItem>(destroyed, 11);
    auto shared_handle = objects.share(shared_ptr);
    ILCPL_TEST_CHECK(!objects.takeUnique<CItem>(shared_handle));
    shared_handle = {};
    shared_ptr.reset();
    objects.collect();
    ILCPL_TEST_CHECK(destroyed == 4);
    const auto factory = CFunction::bind<&create>(types);
    const auto nothing = CFunction::bind<&empty>(types);
    const auto method = CMethod::bind<&CFactory::createItem>(types);
    const std::array<BoundaryValue, 1> argument{CNumber{std::int64_t{23}, {}}};
    ILCPL_TEST_CHECK(factory.invoke(argument).m_error == InvocationError::MISSING_OBJECT_REGISTRY);
    ILCPL_TEST_CHECK(!factory.invoke(objects, std::array<BoundaryValue, 1>{CNull{}}));
    ILCPL_TEST_CHECK(g_factoryDestroyed == 0);
    auto returned = result_handle(factory.invoke(objects, argument));
    ILCPL_TEST_CHECK(returned && returned.ownership() == ObjectOwnership::EXCLUSIVE &&
                     returned.get<CItem>()->m_value == 23);
    auto extracted_ptr = objects.takeUnique<CItem>(returned);
    ILCPL_TEST_CHECK(extracted_ptr && !returned && g_factoryDestroyed == 0);
    extracted_ptr.reset();
    ILCPL_TEST_CHECK(g_factoryDestroyed == 1);
    auto null_result = nothing.invoke(objects, {});
    ILCPL_TEST_CHECK(null_result && null_result.m_value &&
                     std::holds_alternative<CNull>(*null_result.m_value));
    auto instance = objects.make<CFactory>();
    auto member_result = result_handle(method.invoke(objects, instance, argument));
    ILCPL_TEST_CHECK(member_result && member_result.ownership() == ObjectOwnership::EXCLUSIVE);
    member_result = {};
    objects.collect();
    ILCPL_TEST_CHECK(g_factoryDestroyed == 2);

    const auto shared_factory = CFunction::bind<&create_shared>(types);
    const auto shared_nothing = CFunction::bind<&empty_shared>(types);
    const auto const_factory = CFunction::bind<&get_const_shared>(types);
    const auto existing_factory = CFunction::bind<&get_shared>(types);
    const auto shared_method = CMethod::bind<&CFactory::createSharedItem>(types);
    ILCPL_TEST_CHECK(shared_factory.invoke(argument).m_error ==
                     InvocationError::MISSING_OBJECT_REGISTRY);
    auto fresh = result_handle(shared_factory.invoke(objects, argument));
    ILCPL_TEST_CHECK(fresh && fresh.ownership() == ObjectOwnership::SHARED &&
                     fresh.get<CItem>()->m_value == 23);
    ILCPL_TEST_CHECK(!objects.takeUnique<CItem>(fresh));
    fresh = {};
    objects.collect();
    ILCPL_TEST_CHECK(g_factoryDestroyed == 3);
    auto shared_null = shared_nothing.invoke(objects, {});
    ILCPL_TEST_CHECK(shared_null && shared_null.m_value &&
                     std::holds_alternative<CNull>(*shared_null.m_value));
    g_pSharedSource = create_shared(42);
    auto original_shared = objects.share(g_pSharedSource);
    auto same = result_handle(existing_factory.invoke(objects, {}));
    auto readonly = result_handle(const_factory.invoke(objects, {}));
    ILCPL_TEST_CHECK(same && same.id() == original_shared.id());
    ILCPL_TEST_CHECK(readonly && readonly.id() == same.id() && readonly.isConst());
    ILCPL_TEST_CHECK(!readonly.get<CItem>() && readonly.get<const CItem>()->m_value == 42);
    g_pSharedSource.reset();
    same = {};
    original_shared = {};
    objects.collect();
    ILCPL_TEST_CHECK(g_factoryDestroyed == 3);
    readonly = {};
    objects.collect();
    ILCPL_TEST_CHECK(g_factoryDestroyed == 4);
    auto shared_member = result_handle(shared_method.invoke(objects, instance, argument));
    ILCPL_TEST_CHECK(shared_member && shared_member.ownership() == ObjectOwnership::SHARED);
    shared_member = {};
    objects.collect();
    ILCPL_TEST_CHECK(g_factoryDestroyed == 5);

    g_pSharedSource = create_shared(9);
    auto borrowed_conflict = objects.borrow(*g_pSharedSource);
    ILCPL_TEST_CHECK(existing_factory.invoke(objects, {}).m_error ==
                     InvocationError::INVALID_RETURN_LIFETIME);
    ILCPL_TEST_CHECK(borrowed_conflict && objects.invalidate(borrowed_conflict));
    g_pSharedSource.reset();
    ILCPL_TEST_CHECK(g_factoryDestroyed == 6);
    // An alias of an empty shared_ptr has an address but does not own it.
    CItem unmanaged(g_factoryDestroyed, 10);
    g_pSharedSource = std::shared_ptr<CItem>(std::shared_ptr<CItem>{}, &unmanaged);
    ILCPL_TEST_CHECK(existing_factory.invoke(objects, {}).m_error ==
                     InvocationError::INVALID_RETURN_LIFETIME);
    g_pSharedSource.reset();
    const auto retain = CFunction::bind<&retain_shared>(types);
    const auto read = CFunction::bind<&read_const_shared>(types);
    const auto exact = CFunction::bind<&read_exact_shared>(types);
    const auto echo = CFunction::bind<&echo_shared>(types);
    const auto construct = CConstructor::bind<CSharedConsumer, std::shared_ptr<CSharedBase>>(types);
    const auto read_method = CMethod::bind<&CSharedConsumer::read>(types);
    auto native_shared_ptr = std::make_shared<CSharedDerived>();
    std::weak_ptr<CSharedDerived> weak_ptr = native_shared_ptr;
    auto shared_derived = objects.share(native_shared_ptr);
    std::array<BoundaryValue, 1> shared_arg{shared_derived};
    ILCPL_TEST_CHECK(!retain.invoke(objects, shared_arg) && g_sharedCalls == 0);
    objects.registerBase<CSharedDerived, CSharedBase>();
    ILCPL_TEST_CHECK(retain.invoke(shared_arg).m_error == InvocationError::MISSING_OBJECT_REGISTRY);
    ILCPL_TEST_CHECK(retain.invoke(objects, shared_arg) && g_sharedCalls == 1);
    ILCPL_TEST_CHECK(g_pSavedBase.get() == static_cast<CSharedBase*>(native_shared_ptr.get()));
    ILCPL_TEST_CHECK(!g_pSavedBase.owner_before(native_shared_ptr) &&
                     !native_shared_ptr.owner_before(g_pSavedBase));
    ILCPL_TEST_CHECK(result_handle(echo.invoke(objects, shared_arg)).id() == shared_derived.id());
    ILCPL_TEST_CHECK(read.invoke(objects, std::array<BoundaryValue, 1>{shared_derived.asConst()}));
    ILCPL_TEST_CHECK(
        !retain.invoke(objects, std::array<BoundaryValue, 1>{shared_derived.asConst()}));
    const std::array<COverloadCandidate, 2> shared_overloads{{{retain}, {exact}}};
    const auto selected = invoke_overload(objects, shared_overloads, shared_arg).m_invocation;
    ILCPL_TEST_CHECK(selected && selected.m_value &&
                     std::get<std::int64_t>(std::get<CNumber>(*selected.m_value).m_storage) == 9);
    const std::array<COverloadCandidate, 2> qualified_overloads{{{retain}, {read}}};
    const auto qualified = invoke_overload(objects, qualified_overloads, shared_arg).m_invocation;
    ILCPL_TEST_CHECK(qualified && qualified.m_value &&
                     std::get<std::int64_t>(std::get<CNumber>(*qualified.m_value).m_storage) == 8);
    auto constructed = result_handle(construct.invoke(objects, shared_arg));
    ILCPL_TEST_CHECK(constructed && constructed.get<CSharedConsumer>()->m_pValue == g_pSavedBase);
    ILCPL_TEST_CHECK(read_method.invoke(objects, constructed, shared_arg));
    auto owned = objects.make<CSharedDerived>();
    CSharedDerived external;
    auto borrowed = objects.borrow(external);
    auto unique_ptr = std::make_unique<CSharedDerived>();
    auto exclusive = objects.adopt(unique_ptr);
    auto dependent = objects.alias(shared_derived, native_shared_ptr->m_prefix);
    const auto before = g_sharedCalls;
    for (auto bad : {owned, borrowed, exclusive, dependent, CObjectHandle{}})
        ILCPL_TEST_CHECK(!retain.invoke(objects, std::array<BoundaryValue, 1>{bad}));
    ILCPL_TEST_CHECK(g_sharedCalls == before);
    ILCPL_TEST_CHECK(objects.invalidate(borrowed));
    ILCPL_TEST_CHECK(!retain.invoke(objects, shared_arg, CConversionPolicy{-1}));
    native_shared_ptr.reset();
    shared_arg[0] = CNull{};
    shared_derived = {};
    dependent = {};
    constructed = {};
    objects.collect();
    ILCPL_TEST_CHECK(!weak_ptr.expired() && g_pSavedBase);
    ILCPL_TEST_CHECK(retain.invoke(objects, std::array<BoundaryValue, 1>{CNull{}}) &&
                     !g_pSavedBase);
    ILCPL_TEST_CHECK(weak_ptr.expired());
    return 0;
}
