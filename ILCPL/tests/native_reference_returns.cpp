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
struct Value {
    int n = 7;
};
struct Container {
    Value member;
    int* destroyed;
    explicit Container(int& count) : destroyed(&count) {}
    ~Container() {
        ++*destroyed;
    }
    Value& field() {
        return member;
    }
    const Value& view() const {
        return member;
    }
    Container& self() {
        return *this;
    }
    Value* absent() {
        return nullptr;
    }
};
static Value& identity(Value& value) {
    return value;
}
static const Value* const_pointer(const Value* value) {
    return value;
}
static Value& external() {
    static Value value;
    return value;
}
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
    const auto field = CMethod::bind<&Container::field, ReturnLifetime::receiver>(types);
    const auto view = CMethod::bind<&Container::view, ReturnLifetime::receiver>(types);
    const auto self = CMethod::bind<&Container::self, ReturnLifetime::receiver>(types);
    const auto absent = CMethod::bind<&Container::absent, ReturnLifetime::receiver>(types);
    const auto same = CFunction::bind<&identity, ReturnLifetime::registered_object>(types);
    const auto ptr = CFunction::bind<&const_pointer, ReturnLifetime::registered_object>(types);
    const auto other = CFunction::bind<&external, ReturnLifetime::registered_object>(types);
    CHECK(field.signature().return_type->id() == type_id<Value&>());
    auto owner = objects.make<Container>(destroyed);
    auto member = result_handle(field.invoke(objects, owner, {}));
    auto read_only = result_handle(view.invoke(objects, owner.as_const(), {}));
    CHECK(member && read_only && member.id() == read_only.id());
    CHECK(member.ownership() == ObjectOwnership::dependent &&
          member.get<Value>() == &owner.get<Container>()->member);
    CHECK(!read_only.get<Value>() && read_only.get<const Value>()->n == 7);
    CHECK(!field.invoke(objects, owner.as_const(), {}));
    CHECK(result_handle(self.invoke(objects, owner, {})).id() == owner.id());
    // A dependent result must not silently merge with a separately owned or borrowed entry.
    auto separately_registered = objects.make<Container>(destroyed);
    auto separate_field = objects.borrow(separately_registered.get<Container>()->member);
    CHECK(field.invoke(objects, separately_registered, {}).error ==
          InvocationError::invalid_return_lifetime);
    CHECK(objects.invalidate(separate_field));
    const auto nil = absent.invoke(objects, owner, {});
    CHECK(nil && nil.value && std::holds_alternative<Null>(*nil.value));
    CHECK(result_handle(same.invoke(objects, std::array<BoundaryValue, 1>{member})).id() ==
          member.id());
    auto const_result = result_handle(ptr.invoke(objects, std::array<BoundaryValue, 1>{member}));
    CHECK(const_result && const_result.is_const() && const_result.id() == member.id());
    CHECK(ptr.invoke(objects, std::array<BoundaryValue, 1>{Null{}}).value &&
          std::holds_alternative<Null>(
              *ptr.invoke(objects, std::array<BoundaryValue, 1>{Null{}}).value));
    CHECK(other.invoke(objects, {}).error == InvocationError::invalid_return_lifetime);
    auto external_handle = objects.borrow(external());
    CHECK(result_handle(other.invoke(objects, {})).id() == external_handle.id());
    CHECK(objects.invalidate(external_handle));
    CHECK(other.invoke(objects, {}).error == InvocationError::invalid_return_lifetime);
    owner = {};
    objects.collect();
    CHECK(destroyed == 0 && member.get<Value>()->n == 7);
    member.get<Value>()->n = 19;
    CHECK(read_only.get<const Value>()->n == 19);
    member = {};
    read_only = {};
    const_result = {};
    objects.collect();
    CHECK(destroyed == 1);
    separately_registered = {};
    objects.collect();
    CHECK(destroyed == 2);
    {
        Container borrowed(destroyed);
        auto parent = objects.borrow(borrowed);
        auto child = result_handle(field.invoke(objects, parent, {}));
        CHECK(child && !objects.invalidate(child));
        CHECK(objects.invalidate(parent) && !child && !child.get<Value>());
        auto new_parent = objects.borrow(borrowed);
        auto new_child = result_handle(field.invoke(objects, new_parent, {}));
        CHECK(new_child && new_child.id() != child.id());
        CHECK(objects.invalidate(new_parent));
    }
    ObjectHandle retained;
    {
        ObjectRegistry temporary;
        auto temporary_owner = temporary.make<Container>(destroyed);
        retained = result_handle(field.invoke(temporary, temporary_owner, {}));
    }
    CHECK(retained && retained.get<Value>()->n == 7);
    retained = {};
    {
        Container local(destroyed);
        {
            ObjectRegistry temporary;
            auto local_parent = temporary.borrow(local);
            retained = result_handle(field.invoke(temporary, local_parent, {}));
        }
        CHECK(!retained);
    }
    ObjectRegistry foreign;
    auto foreign_owner = foreign.make<Container>(destroyed);
    CHECK(field.invoke(objects, foreign_owner, {}).error ==
          InvocationError::invalid_return_lifetime);
    // A const-only registration cannot be used to grant mutable access.
    auto const_external = objects.borrow(std::as_const(external()));
    CHECK(other.invoke(objects, {}).error == InvocationError::invalid_return_lifetime);
    CHECK(objects.invalidate(const_external));
    return 0;
}
