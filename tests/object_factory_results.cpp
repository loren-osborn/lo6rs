#include <lo6rs/reflection.hpp>
#include <lo6rs/self_reflection.hpp>
#include <cstdlib>
using namespace lo6rs;
namespace {
void check(bool condition) {
    if (!condition)
        std::abort();
}
struct CBase : CObject {
    static inline int alive = 0;
    CBase() {
        ++alive;
    }
    ~CBase() override {
        --alive;
    }
    LO6RS_DECLARE_CLASS(CBase, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CBase, "FactoryResultBase", "Factory Result Base")
LO6RS_END_CLASS()
struct CIncorrectBridge : CBase {
    const CClassInfo& m_descriptor;
    explicit CIncorrectBridge(const CClassInfo& info) : m_descriptor(info) {}
    const CClassInfo& GetClassInfo() const override {
        return m_descriptor;
    }
};
const CClassInfo& define(std::string_view name, RuntimeClassFactory factory) {
    auto info = std::make_unique<CRuntimeDefinedClass>(CName{name}, &CBase::GetStaticClassInfo());
    info->addRuntimeProperty(CName{"value"}, integer_type<int>(1, 9, 4));
    return register_runtime_class(std::move(info), std::move(factory));
}
} // namespace
int main() {
    const auto& good = define("FactoryResultGood", [](const CClassInfo& cls) {
        return std::make_unique<CRuntimeDefined<CBase>>(cls);
    });
    const auto& null = define("FactoryResultNull",
                              [](const CClassInfo&) -> std::unique_ptr<CObject> { return {}; });
    const auto& wrong =
        define("FactoryResultWrong", [](const CClassInfo&) { return std::make_unique<CBase>(); });
    const auto& missing = define("FactoryResultMissing", [](const CClassInfo& cls) {
        return std::make_unique<CIncorrectBridge>(cls);
    });
    CCallStackDebugContext ctx;
    {
        const auto success = good.createImpl(ctx);
        check(success.hasValue() && &success.value()->GetClassInfo() == &good);
        check(good.property("value").get<int>(*success.value()) == 4);
        check(CBase::alive == 1);
    }
    check(CBase::alive == 0);
    for (auto* cls : {&null, &wrong, &missing, &CClassInfo::GetStaticClassInfo()}) {
        const auto failure = cls->tryCreate();
        check(failure.encounteredError() &&
              failure.getError()->code() == ErrorCode::INVALID_OBJECT_FACTORY_RESULT);
        check(failure.context() && CBase::alive == 0);
        bool caught = false;
        try {
            (void)cls->create();
        } catch (const std::logic_error&) {
            caught = true;
        }
        check(caught && CBase::alive == 0);
    }
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)missing.createImpl(throwing);
    } catch (const CException& error) {
        caught = error.error().code() == ErrorCode::INVALID_OBJECT_FACTORY_RESULT;
    }
    check(caught && CBase::alive == 0);
#endif
}
