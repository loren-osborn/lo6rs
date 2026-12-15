#include <lo6rs/reflection.hpp>
#include <cstdlib>
using namespace lo6rs;
namespace {
void check(bool value) { if (!value) std::abort(); }
struct CBase : CObject {
    int get() const { return 3; }
    int get(int v) const { return v; }
    int required() const { return 4; }
    LO6RS_DECLARE_CLASS(CBase, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CBase, "RegistrationBase", "Registration Base")
LO6RS_METHOD_NAMED("get", "Get", static_cast<int (CBase::*)() const>(&CBase::get), integer_type<int>());
LO6RS_METHOD_NAMED("get", "Get", static_cast<int (CBase::*)(int) const>(&CBase::get), integer_type<int>(), integer_type<int>());
LO6RS_METHOD(required, "Required", integer_type<int>());
LO6RS_END_CLASS()
}
int main() {
    const auto& cls = CBase::staticClassInfo();
    CCallStackDebugContext ctx;
    auto required = cls.methodImpl("required", ctx);
    check(required.hasValue() && required.value() == &cls.method("required"));
    auto absent = cls.methodImpl("missing", ctx);
    check(absent.encounteredError() && absent.getError()->code() == ErrorCode::UNKNOWN_METHOD && absent.context() && absent.context()->m_fieldName == "missing");
    auto ambiguous = cls.methodImpl("get", ctx);
    check(ambiguous.encounteredError() && ambiguous.getError()->code() == ErrorCode::AMBIGUOUS_METHOD && cls.methodOverloads("get").size() == 2);
    // An explicitly assembled published base with a required method exercises
    // runtime definition validation without generating an automatic bridge.
    static CClassInfo base(CName{"ManualRegistrationBase"}, &cls);
    base.addMethod(CName{"required"}, &CBase::required, integer_type<int>());
    base.markRuntimeExtensible("required", RuntimeOverride::REQUIRED);
    detail::register_class(base);
    const auto count = class_registry().size();
    auto pending = std::make_unique<CRuntimeDefinedClass>(CName{"PendingRegistration"}, &base);
    bool rejected = false;
    try { (void)register_runtime_class(std::move(pending), [](const CClassInfo&) { return std::make_unique<CBase>(); }); }
    catch (const std::invalid_argument& error) { rejected = std::string_view(error.what()).find("missing required runtime method") != std::string_view::npos; }
    check(rejected && class_registry().size() == count);
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try { (void)cls.methodImpl("missing", throwing); }
    catch (const CException& error) { caught = error.error().code() == ErrorCode::UNKNOWN_METHOD; }
    check(caught);
#endif
}
