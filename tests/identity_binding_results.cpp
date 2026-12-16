#include <lo6rs/formats/identity_bindings.hpp>
#include <lo6rs/reflection/object_base.hpp>
#include <cstdlib>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
struct CBindingObject : CObject {
    const CClassInfo& GetClassInfo() const override {
        std::abort();
    }
};
void check(bool condition) {
    if (!condition)
        std::abort();
}
template <class T>
concept HasThrowingBind = requires(T& bindings, CObject& object) { bindings.bind("a", object); };
static_assert(HasThrowingBind<CSerializationBindings> == bool(LO6RS_ENABLE_EXCEPTIONS));
} // namespace
int main() {
    CBindingObject first, second, third;
    CSerializationBindings bindings;
    check(bindings.empty());
    check(bindings.tryBind("first", first).hasValue());
    check(bindings.tryBind("second", std::as_const(second)).hasValue());
    check(bindings.m_objects.at("first") == &first &&
          bindings.m_constObjects.at("second") == &second && bindings.m_objectIds.size() == 2);
    auto rejects = [](const CResult<std::monostate>& failure) {
        check(failure.encounteredError() &&
              failure.getError()->code() == ErrorCode::INVALID_OBJECT_IDENTITY);
        check(failure.context()->m_operation == "bind object identity");
    };
    rejects(bindings.tryBind("", third));
    rejects(bindings.tryBind("first", third));
    rejects(bindings.tryBind("second", third));
    rejects(bindings.tryBind("other", first));
    rejects(bindings.tryBind("other", std::as_const(second)));
    check(bindings.m_objects.size() == 1 && bindings.m_constObjects.size() == 1 &&
          bindings.m_objectIds.size() == 2);
#if LO6RS_ENABLE_EXCEPTIONS
    bool caught = false;
    auto expected = bindings.tryBind("first", third);
    try {
        bindings.bind("first", third);
    } catch (const CSpecificException<CError>& e) {
        caught = e.describe() == expected.describeError();
    }
    check(caught);
#endif
    check(bindings.tryBind("third", third).hasValue());
    check(bindings.m_objectIds.at(&third) == "third");
}
