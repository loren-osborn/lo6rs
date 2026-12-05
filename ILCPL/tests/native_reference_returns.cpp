#include <ilcpl/ilcpl.hpp>
#include <array>
#include <cstdio>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif
#define CHECK(...)                                                                                 \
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
    CHECK(field.signature().m_pReturnType->id() == type_id<CValue&>());
    auto owner = objects.make<CContainer>(destroyed);
    auto member = result_handle(field.invoke(objects, owner, {}));
    auto read_only = result_handle(view.invoke(objects, owner.asConst(), {}));
    CHECK(member && read_only && member.id() == read_only.id());
    CHECK(member.ownership() == ObjectOwnership::DEPENDENT &&
          member.get<CValue>() == &owner.get<CContainer>()->m_member);
    CHECK(!read_only.get<CValue>() && read_only.get<const CValue>()->m_n == 7);
    CHECK(!field.invoke(objects, owner.asConst(), {}));
    CHECK(result_handle(self.invoke(objects, owner, {})).id() == owner.id());
    // A dependent result must not silently merge with a separately owned or borrowed entry.
    auto separately_registered = objects.make<CContainer>(destroyed);
    auto separate_field = objects.borrow(separately_registered.get<CContainer>()->m_member);
    CHECK(field.invoke(objects, separately_registered, {}).m_error ==
          InvocationError::INVALID_RETURN_LIFETIME);
    CHECK(objects.invalidate(separate_field));
    const auto nil = absent.invoke(objects, owner, {});
    CHECK(nil && nil.m_value && std::holds_alternative<CNull>(*nil.m_value));
    CHECK(result_handle(same.invoke(objects, std::array<BoundaryValue, 1>{member})).id() ==
          member.id());
    auto const_result = result_handle(ptr.invoke(objects, std::array<BoundaryValue, 1>{member}));
    CHECK(const_result && const_result.isConst() && const_result.id() == member.id());
    CHECK(ptr.invoke(objects, std::array<BoundaryValue, 1>{CNull{}}).m_value &&
          std::holds_alternative<CNull>(
              *ptr.invoke(objects, std::array<BoundaryValue, 1>{CNull{}}).m_value));
    CHECK(other.invoke(objects, {}).m_error == InvocationError::INVALID_RETURN_LIFETIME);
    auto external_handle = objects.borrow(external());
    CHECK(result_handle(other.invoke(objects, {})).id() == external_handle.id());
    CHECK(objects.invalidate(external_handle));
    CHECK(other.invoke(objects, {}).m_error == InvocationError::INVALID_RETURN_LIFETIME);
    owner = {};
    objects.collect();
    CHECK(destroyed == 0 && member.get<CValue>()->m_n == 7);
    member.get<CValue>()->m_n = 19;
    CHECK(read_only.get<const CValue>()->m_n == 19);
    member = {};
    read_only = {};
    const_result = {};
    objects.collect();
    CHECK(destroyed == 1);
    separately_registered = {};
    objects.collect();
    CHECK(destroyed == 2);
    {
        CContainer borrowed(destroyed);
        auto parent = objects.borrow(borrowed);
        auto child = result_handle(field.invoke(objects, parent, {}));
        CHECK(child && !objects.invalidate(child));
        CHECK(objects.invalidate(parent) && !child && !child.get<CValue>());
        auto new_parent = objects.borrow(borrowed);
        auto new_child = result_handle(field.invoke(objects, new_parent, {}));
        CHECK(new_child && new_child.id() != child.id());
        CHECK(objects.invalidate(new_parent));
    }
    CObjectHandle retained;
    {
        CObjectRegistry temporary;
        auto temporary_owner = temporary.make<CContainer>(destroyed);
        retained = result_handle(field.invoke(temporary, temporary_owner, {}));
    }
    CHECK(retained && retained.get<CValue>()->m_n == 7);
    retained = {};
    {
        CContainer local(destroyed);
        {
            CObjectRegistry temporary;
            auto local_parent = temporary.borrow(local);
            retained = result_handle(field.invoke(temporary, local_parent, {}));
        }
        CHECK(!retained);
    }
    CObjectRegistry foreign;
    auto foreign_owner = foreign.make<CContainer>(destroyed);
    CHECK(field.invoke(objects, foreign_owner, {}).m_error ==
          InvocationError::INVALID_RETURN_LIFETIME);
    // A const-only registration cannot be used to grant mutable access.
    auto const_external = objects.borrow(std::as_const(external()));
    CHECK(other.invoke(objects, {}).m_error == InvocationError::INVALID_RETURN_LIFETIME);
    CHECK(objects.invalidate(const_external));
    return 0;
}
