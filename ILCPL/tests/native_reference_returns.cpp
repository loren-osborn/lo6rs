#include <ilcpl/ilcpl.hpp>
#include <array>
#include <cstdio>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif
#define ILCPL_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__)) {                                                                      \
            std::fprintf(stderr, "reference return check failed at %d: %s\n", __LINE__,            \
                         #__VA_ARGS__);                                                            \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)
using namespace ilcpl;
struct CValue {
    int m_n = 7;
};
struct CContainer {
    CValue m_member;
    int* m_pDestroyed;
    explicit CContainer(int& count) : m_pDestroyed(&count) {}
    ~CContainer() {
        ++*m_pDestroyed;
    }
    CValue& field() {
        return m_member;
    }
    const CValue& view() const {
        return m_member;
    }
    CContainer& self() {
        return *this;
    }
    CValue* absent() {
        return nullptr;
    }
};
static CValue& identity(CValue& value) {
    return value;
}
static const CValue* const_pointer(const CValue* value_ptr) {
    return value_ptr;
}
static CValue& external() {
    static CValue value;
    return value;
}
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
    const auto field = CMethod::bind<&CContainer::field, ReturnLifetime::RECEIVER>(types);
    const auto view = CMethod::bind<&CContainer::view, ReturnLifetime::RECEIVER>(types);
    const auto self = CMethod::bind<&CContainer::self, ReturnLifetime::RECEIVER>(types);
    const auto absent = CMethod::bind<&CContainer::absent, ReturnLifetime::RECEIVER>(types);
    const auto same = CFunction::bind<&identity, ReturnLifetime::REGISTERED_OBJECT>(types);
    const auto ptr = CFunction::bind<&const_pointer, ReturnLifetime::REGISTERED_OBJECT>(types);
    const auto other = CFunction::bind<&external, ReturnLifetime::REGISTERED_OBJECT>(types);
    ILCPL_TEST_CHECK(field.signature().m_pReturnType->id() == type_id<CValue&>());
    auto owner = objects.make<CContainer>(destroyed);
    auto member = result_handle(field.invoke(objects, owner, {}));
    auto read_only = result_handle(view.invoke(objects, owner.asConst(), {}));
    ILCPL_TEST_CHECK(member && read_only && member.id() == read_only.id());
    ILCPL_TEST_CHECK(member.ownership() == ObjectOwnership::DEPENDENT &&
                     member.get<CValue>() == &owner.get<CContainer>()->m_member);
    ILCPL_TEST_CHECK(!read_only.get<CValue>() && read_only.get<const CValue>()->m_n == 7);
    ILCPL_TEST_CHECK(!field.invoke(objects, owner.asConst(), {}));
    ILCPL_TEST_CHECK(result_handle(self.invoke(objects, owner, {})).id() == owner.id());
    // A dependent result must not silently merge with a separately owned or borrowed entry.
    auto separately_registered = objects.make<CContainer>(destroyed);
    auto separate_field = objects.borrow(separately_registered.get<CContainer>()->m_member);
    ILCPL_TEST_CHECK(field.invoke(objects, separately_registered, {}).m_error ==
                     InvocationError::INVALID_RETURN_LIFETIME);
    ILCPL_TEST_CHECK(objects.invalidate(separate_field));
    const auto nil = absent.invoke(objects, owner, {});
    ILCPL_TEST_CHECK(nil && nil.m_value && std::holds_alternative<CNull>(*nil.m_value));
    ILCPL_TEST_CHECK(
        result_handle(same.invoke(objects, std::array<BoundaryValue, 1>{member})).id() ==
        member.id());
    auto const_result = result_handle(ptr.invoke(objects, std::array<BoundaryValue, 1>{member}));
    ILCPL_TEST_CHECK(const_result && const_result.isConst() && const_result.id() == member.id());
    ILCPL_TEST_CHECK(ptr.invoke(objects, std::array<BoundaryValue, 1>{CNull{}}).m_value &&
                     std::holds_alternative<CNull>(
                         *ptr.invoke(objects, std::array<BoundaryValue, 1>{CNull{}}).m_value));
    ILCPL_TEST_CHECK(other.invoke(objects, {}).m_error == InvocationError::INVALID_RETURN_LIFETIME);
    auto external_handle = objects.borrow(external());
    ILCPL_TEST_CHECK(result_handle(other.invoke(objects, {})).id() == external_handle.id());
    ILCPL_TEST_CHECK(objects.invalidate(external_handle));
    ILCPL_TEST_CHECK(other.invoke(objects, {}).m_error == InvocationError::INVALID_RETURN_LIFETIME);
    owner = {};
    objects.collect();
    ILCPL_TEST_CHECK(destroyed == 0 && member.get<CValue>()->m_n == 7);
    member.get<CValue>()->m_n = 19;
    ILCPL_TEST_CHECK(read_only.get<const CValue>()->m_n == 19);
    member = {};
    read_only = {};
    const_result = {};
    objects.collect();
    ILCPL_TEST_CHECK(destroyed == 1);
    separately_registered = {};
    objects.collect();
    ILCPL_TEST_CHECK(destroyed == 2);
    {
        CContainer borrowed(destroyed);
        auto parent = objects.borrow(borrowed);
        auto child = result_handle(field.invoke(objects, parent, {}));
        ILCPL_TEST_CHECK(child && !objects.invalidate(child));
        ILCPL_TEST_CHECK(objects.invalidate(parent) && !child && !child.get<CValue>());
        auto new_parent = objects.borrow(borrowed);
        auto new_child = result_handle(field.invoke(objects, new_parent, {}));
        ILCPL_TEST_CHECK(new_child && new_child.id() != child.id());
        ILCPL_TEST_CHECK(objects.invalidate(new_parent));
    }
    CObjectHandle retained;
    {
        CObjectRegistry temporary;
        auto temporary_owner = temporary.make<CContainer>(destroyed);
        retained = result_handle(field.invoke(temporary, temporary_owner, {}));
    }
    ILCPL_TEST_CHECK(retained && retained.get<CValue>()->m_n == 7);
    retained = {};
    {
        CContainer local(destroyed);
        {
            CObjectRegistry temporary;
            auto local_parent = temporary.borrow(local);
            retained = result_handle(field.invoke(temporary, local_parent, {}));
        }
        ILCPL_TEST_CHECK(!retained);
    }
    CObjectRegistry foreign;
    auto foreign_owner = foreign.make<CContainer>(destroyed);
    ILCPL_TEST_CHECK(field.invoke(objects, foreign_owner, {}).m_error ==
                     InvocationError::INVALID_RETURN_LIFETIME);
    // A const-only registration cannot be used to grant mutable access.
    auto const_external = objects.borrow(std::as_const(external()));
    ILCPL_TEST_CHECK(other.invoke(objects, {}).m_error == InvocationError::INVALID_RETURN_LIFETIME);
    ILCPL_TEST_CHECK(objects.invalidate(const_external));
    return 0;
}
