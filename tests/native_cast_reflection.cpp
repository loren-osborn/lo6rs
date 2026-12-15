#include <lo6rs/lo6rs.hpp>
#include <lo6rs/self_reflection.hpp>
#include <cstdlib>
#include <sstream>
using namespace lo6rs;
namespace {
void check(bool ok) {
    if (!ok)
        std::abort();
}
struct CBase : CObject {
    int m_value = 4;
    int value() const {
        return m_value;
    }
    LO6RS_DECLARE_CLASS(CBase, CObject);
};
LO6RS_BEGIN_CLASS(CBase, "Cast Base")
LO6RS_PROPERTY(m_value, "Value", ([] {
                   const auto& info = CBase::GetStaticClassInfo();
                   check(info.name().m_programmatic == "CBase");
                   return integer_type<int>();
               })());
LO6RS_METHOD(value, "Value Method", integer_type<int>());
LO6RS_END_CLASS()
struct CLeading {
    virtual ~CLeading() = default;
    int m_pad = 9;
};
struct CDerived : CLeading, CBase {
    LO6RS_DECLARE_CLASS(CDerived, CBase);
};
LO6RS_BEGIN_CLASS(CDerived, "Cast Derived")
LO6RS_END_CLASS()
// A logical class label cannot confer access to an unrelated native member.
struct CImpostor : CObject {
    const CClassInfo& GetClassInfo() const override {
        return CDerived::GetStaticClassInfo();
    }
    LO6RS_DECLARE_NATIVE_CAST(CImpostor, CObject);
};
struct CManual : CBase {
    int m_extra = 8;
    const CClassInfo& m_descriptor;
    explicit CManual(const CClassInfo& descriptor) : m_descriptor(descriptor) {}
    const CClassInfo& GetClassInfo() const override {
        return m_descriptor;
    }
    LO6RS_DECLARE_NATIVE_CAST(CManual, CBase);
};
static_assert(detail::DeclaredNativeCast<CBase>);
struct CUndeclared : CBase {};
static_assert(!detail::DeclaredNativeCast<CUndeclared>);
} // namespace
int main() {
    CDerived derived;
    CObject& object = derived;
    check(object_cast<CDerived>(&object) == &derived);
    check(detail::has_exact_native_class<CDerived>(derived));
    check(!detail::has_exact_native_class<CBase>(derived));
    CBase native_base;
    auto inline_type = object_type<CBase>();
    inline_type->validate(&native_base);
    try {
        inline_type->validate(static_cast<CBase*>(&derived));
        std::abort();
    } catch (const std::invalid_argument&) {
    }
    std::ostringstream output;
    try {
        serialization::CCodec<CBase, serialization::CBinary>::write(output, derived, {});
        std::abort();
    } catch (const serialization::CLegacyException&) {
        check(output.str().empty());
    }
    auto unknown_ptr = CBase::lo6rsMakeUnknown();
    check(object_cast<CBase>(unknown_ptr.get()) &&
          !detail::has_exact_native_class<CBase>(*unknown_ptr));
    const auto& property = CBase::GetStaticClassInfo().property("m_value");
    check(property.get<int>(object) == 4);
    check(property.address(object) == &derived.m_value);
    property.assign(object, 7);
    check(derived.m_value == 7 && derived.m_pad == 9);
    CImpostor impostor;
    check(impostor.GetClassInfo().isA(CBase::GetStaticClassInfo()));
    check(!object_cast<CBase>(&impostor));
    check(!detail::CObjectCastAccess::runtimeProperties(impostor));
    try {
        (void)property.get<int>(impostor);
        std::abort();
    } catch (const std::bad_cast&) {
    }
    // A runtime layout retains its native base. The runtime descriptor object
    // is a different actual native type from the instance it describes.
    auto definition_ptr = std::make_unique<CRuntimeDefinedClass>(
        CName{"NativeCastRuntime", "Native Cast Runtime"}, &CBase::GetStaticClassInfo());
    definition_ptr->addRuntimeProperty({"extra", "Extra"}, integer_type<int>());
    const auto* registered_ptr = &register_runtime_class(std::move(definition_ptr));
    const auto& definition = *registered_ptr;
    auto instance_ptr = definition.create();
    check(object_cast<CBase>(instance_ptr.get()) != nullptr);
    check(detail::CObjectCastAccess::runtimeProperties(*instance_ptr) != nullptr);
    check(!detail::has_exact_native_class<CBase>(*instance_ptr));
    const CObject& const_instance = *instance_ptr;
    check(detail::CObjectCastAccess::runtimeProperties(const_instance) != nullptr);
    check(object_cast<CDerived>(instance_ptr.get()) == nullptr);
    check(object_cast<const CRuntimeDefinedClass>(&instance_ptr->GetClassInfo()) != nullptr);
    definition.property("extra").assign(*instance_ptr, 11);
    check(definition.property("extra").get<int>(const_instance) == 11);
    try {
        (void)definition.property("extra").address(impostor);
        std::abort();
    } catch (const std::invalid_argument&) {
    }
    // A hand-built native bridge can expose a member on its own subobject.
    CClassInfo manual_info({"ManualCast", "Manual Cast"}, &CBase::GetStaticClassInfo());
    manual_info.addProperty({"extra", "Extra"}, &CManual::m_extra, integer_type<int>());
    CManual manual(manual_info);
    check(manual_info.property("extra").get<int>(manual) == 8);
    check(object_cast<CManual>(&manual) == &manual);
    // Concrete CType identity does not require self-reflection publication.
    auto int_ptr = integer_type<int>(0, 10);
    auto other_ptr = integer_type<int>(1, 9);
    check(object_cast<const CIntegerType<int>>(int_ptr.get()) != nullptr);
    check(object_cast<const CFloatType<double>>(int_ptr.get()) == nullptr);
    check(!int_ptr->equals(*other_ptr));
    check(int_ptr->equals(*integer_type<int>(0, 10)));
}
