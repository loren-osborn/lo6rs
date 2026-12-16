#include <lo6rs/reflection.hpp>
#include <cstdlib>
using namespace lo6rs;
namespace {
void check(bool value) {
    if (!value)
        std::abort();
}
struct CBase : CObject {
    int get() const {
        return 3;
    }
    int get(int v) const {
        return v;
    }
    int required() const {
        return 4;
    }
    LO6RS_DECLARE_CLASS(CBase, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CBase, "RegistrationBase", "Registration Base")
LO6RS_METHOD_NAMED("get", "Get", static_cast<int (CBase::*)() const>(&CBase::get),
                   integer_type<int>());
LO6RS_METHOD_NAMED("get", "Get", static_cast<int (CBase::*)(int) const>(&CBase::get),
                   integer_type<int>(), integer_type<int>());
LO6RS_METHOD(required, "Required", integer_type<int>());
LO6RS_END_CLASS()
struct CBridge : CBase {
    const CClassInfo& m_descriptor;
    explicit CBridge(const CClassInfo& descriptor) : m_descriptor(descriptor) {}
    const CClassInfo& GetClassInfo() const override {
        return m_descriptor;
    }
};
struct CTrackedDefinition : CClassInfo {
    int& m_destroyed;
    CTrackedDefinition(CName name, const CClassInfo* parent, int& destroyed)
        : CClassInfo(std::move(name), parent), m_destroyed(destroyed) {}
    ~CTrackedDefinition() override {
        ++m_destroyed;
    }
};
} // namespace
int main() {
    const auto& cls = CBase::GetStaticClassInfo();
    CCallStackDebugContext ctx;
    auto required = cls.methodImpl("required", ctx);
    check(required.hasValue() && required.value() == &cls.method("required"));
    auto absent = cls.methodImpl("missing", ctx);
    check(absent.encounteredError() && absent.getError()->code() == ErrorCode::UNKNOWN_METHOD &&
          absent.context() && absent.context()->m_fieldName == "missing");
    auto ambiguous = cls.methodImpl("get", ctx);
    check(ambiguous.encounteredError() &&
          ambiguous.getError()->code() == ErrorCode::AMBIGUOUS_METHOD &&
          cls.methodOverloads("get").size() == 2);
    // An explicitly assembled published base with a required method exercises
    // runtime definition validation without generating an automatic bridge.
    static CClassInfo base(CName{"ManualRegistrationBase"}, &cls);
    base.addMethod(CName{"required"}, &CBase::required, integer_type<int>());
    base.markRuntimeExtensible("required", RuntimeOverride::REQUIRED);
    detail::register_class(base);
    const auto count = class_registry().size();
    auto pending = std::make_unique<CRuntimeDefinedClass>(CName{"PendingRegistration"}, &base);
    bool rejected = false;
    try {
        (void)register_runtime_class(std::move(pending),
                                     [](const CClassInfo&) { return std::make_unique<CBase>(); });
    } catch (const std::invalid_argument& error) {
        rejected = std::string_view(error.what()).find("missing required runtime method") !=
                   std::string_view::npos;
    }
    check(rejected && class_registry().size() == count);
    auto factory = [](const CClassInfo& descriptor) {
        return std::make_unique<CBridge>(descriptor);
    };
    int destroyed = 0;
    auto rejected_parent = try_register_runtime_class(
        std::make_unique<CTrackedDefinition>(CName{"BadParent"}, nullptr, destroyed), factory);
    check(rejected_parent.encounteredError() &&
          rejected_parent.getError()->code() == ErrorCode::INVALID_RUNTIME_DEFINITION);
    check(destroyed == 1 && class_registry().size() == count);
    auto rejected_factory = try_register_runtime_class(
        std::make_unique<CTrackedDefinition>(CName{"BadFactory"}, &cls, destroyed), {});
    check(rejected_factory.encounteredError() && destroyed == 2 &&
          class_registry().size() == count);
    auto missing_required = try_register_runtime_class(
        std::make_unique<CRuntimeDefinedClass>(CName{"MissingRequired"}, &base), factory);
    check(missing_required.encounteredError() &&
          missing_required.getError()->code() == ErrorCode::INVALID_RUNTIME_DEFINITION);
    check(class_registry().size() == count);
    auto duplicate = try_register_runtime_class(
        std::make_unique<CTrackedDefinition>(cls.name(), &cls, destroyed), factory);
    check(duplicate.encounteredError() &&
          duplicate.getError()->code() == ErrorCode::DUPLICATE_CLASS_NAME);
    check(destroyed == 3 && class_registry().size() == count);
    auto next = std::make_unique<CClassInfo>(CName{"SuccessfulRegistration"}, &cls);
    auto* next_ptr = next.get();
    auto published = try_register_runtime_class(std::move(next), factory);
    check(published.hasValue() && published.value() == next_ptr && next_ptr->isPublished());
    check(class_registry().size() == count + 1);
    auto instance = next_ptr->create();
    check(instance && &instance->GetClassInfo() == next_ptr);
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)cls.methodImpl("missing", throwing);
    } catch (const CException& error) {
        caught = error.error().code() == ErrorCode::UNKNOWN_METHOD;
    }
    check(caught);
#endif
}
