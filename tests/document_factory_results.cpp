#include <lo6rs/detail/object_construction.hpp>
#include <lo6rs/detail/unknown_class_policy.hpp>
#include <lo6rs/serialization/read_options.hpp>
#include <lo6rs/reflection/macros.hpp>
#include <lo6rs/self_reflection.hpp>
#include <cstdlib>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool value) {
    if (!value)
        std::abort();
}
struct CParameterObject : CObject {
    static inline int alive = 0;
    int value = 0;
    CParameterObject() {
        ++alive;
    }
    ~CParameterObject() override {
        --alive;
    }
    LO6RS_DECLARE_CLASS(CParameterObject, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CParameterObject, "ParameterResultObject", "Parameter Result Object")
LO6RS_END_CLASS()
struct CUnregisteredRecovery : CObject {
    LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES(CUnregisteredRecovery, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CUnregisteredRecovery, "UnregisteredRecovery", "Unregistered Recovery")
LO6RS_END_CLASS()
std::unique_ptr<CObject> CUnregisteredRecovery::lo6rsMakeCustomUnknown() {
    std::abort(); // Validation must never construct a placeholder.
}
std::unique_ptr<CObject> read_parameter(std::istream& in, const CClassInfo&, const CContext&) {
    auto ptr = std::make_unique<CParameterObject>();
    in >> ptr->value;
    return ptr;
}
std::unique_ptr<CObject> null_factory(std::istream&, const CClassInfo&, const CContext&) {
    return {};
}
int recovery_mode = 0;
std::unique_ptr<CObject> recovery_factory() {
    if (recovery_mode == 0)
        return {};
    if (recovery_mode == 1)
        return std::make_unique<CUnknownObject>();
    return std::make_unique<CParameterObject>();
}
std::unique_ptr<CObject> wrong_factory(std::istream&, const CClassInfo&, const CContext&) {
    return std::make_unique<CUnknownObject>();
}
} // namespace
int main() {
    const auto& cls = CParameterObject::GetStaticClassInfo();
    CContext options;
    CCallStackDebugContext ctx;
    using lo6rs::serialization::detail::permissive_read_options_impl;
    const auto missing_factory =
        permissive_read_options_impl<CObject, CUnregisteredRecovery>(options, ctx);
    check(missing_factory.encounteredError() &&
          missing_factory.getError()->code() == ErrorCode::INVALID_OBJECT_FACTORY_RESULT);
    check(missing_factory.context() &&
          missing_factory.context()->m_className == "UnregisteredRecovery");
    check(options.policy().m_unknownClasses == UnknownClassPolicy::REJECT);
    check(permissive_read_options_impl<CObject>(options, ctx).hasValue());
    check(permissive_read_options_impl<>(options, ctx).hasValue());
    auto& custom_factories = lo6rs::detail::unknown_factories();
    custom_factories.emplace_back(&CUnregisteredRecovery::GetStaticClassInfo,
                                  &CUnregisteredRecovery::lo6rsMakeCustomUnknown);
    check(permissive_read_options_impl<CObject, CUnregisteredRecovery>(options, ctx).hasValue());
    custom_factories.pop_back();
    using lo6rs::serialization::detail::construct_document_object;
    using lo6rs::serialization::detail::construct_document_object_impl;
    {
        std::istringstream in("42");
        const auto result = construct_document_object_impl(in, cls, &read_parameter, options, ctx);
        check(result.hasValue() &&
              object_cast<CParameterObject>(result.value().get())->value == 42);
        check(CParameterObject::alive == 1);
    }
    check(CParameterObject::alive == 0);
    {
        std::istringstream in;
        const auto result = construct_document_object_impl(in, cls, nullptr, options, ctx);
        check(result.hasValue() && &result.value()->GetClassInfo() == &cls);
    }
    check(CParameterObject::alive == 0);
    for (auto factory : {&read_parameter, &null_factory, &wrong_factory}) {
        std::istringstream in("not-a-number");
        const auto result = construct_document_object_impl(in, cls, factory, options, ctx);
        check(result.encounteredError() &&
              result.getError()->code() == ErrorCode::INVALID_DOCUMENT_CONSTRUCTION);
        check(result.context() && CParameterObject::alive == 0);
        std::istringstream legacy_in("not-a-number");
        bool caught = false;
        try {
            (void)construct_document_object(legacy_in, cls, factory, options);
        } catch (const CLegacyException& error) {
            caught = error.code() == ErrorCode::INVALID_DOCUMENT_CONSTRUCTION;
        }
        check(caught && CParameterObject::alive == 0);
    }
    const CFormat format{ilcpl::type_id<int>(), "test", "test", false};
    using lo6rs::serialization::detail::construct_unknown_object_impl;
    using lo6rs::serialization::detail::narrow_unknown_base_impl;
    const CClassInfo* base_ptr = &CObject::GetStaticClassInfo();
    const auto refused =
        narrow_unknown_base_impl(base_ptr, true, cls, "constraint: ", "Missing", ctx);
    check(refused.encounteredError() &&
          refused.getError()->code() == ErrorCode::INVALID_UNKNOWN_CLASS_DEFINITION);
    check(base_ptr == &CObject::GetStaticClassInfo());
    const auto narrowed =
        narrow_unknown_base_impl(base_ptr, false, cls, "constraint: ", "Missing", ctx);
    check(narrowed.hasValue() && narrowed.value() && base_ptr == &cls);
    const auto unchanged = narrow_unknown_base_impl(base_ptr, false, CObject::GetStaticClassInfo(),
                                                    "constraint: ", "Missing", ctx);
    check(unchanged.hasValue() && !unchanged.value() && base_ptr == &cls);
    const auto incompatible = narrow_unknown_base_impl(
        base_ptr, false, CUnknownObject::GetStaticClassInfo(), "constraint: ", "Missing", ctx);
    check(incompatible.encounteredError() && base_ptr == &cls);
    const auto absent = construct_unknown_object_impl(
        "Missing", CUnknownObject::GetStaticClassInfo(), format, options, ctx);
    check(absent.encounteredError() &&
          absent.getError()->code() == ErrorCode::INVALID_OBJECT_FACTORY_RESULT);
    auto& factories = lo6rs::detail::unknown_factories();
    factories.emplace_back(&CParameterObject::GetStaticClassInfo, &recovery_factory);
    for (recovery_mode = 0; recovery_mode != 3; ++recovery_mode) {
        const auto result = construct_unknown_object_impl("Missing", cls, format, options, ctx);
        if (recovery_mode < 2) {
            check(result.encounteredError() &&
                  result.getError()->code() == ErrorCode::INVALID_OBJECT_FACTORY_RESULT);
            check(CParameterObject::alive == 0);
        } else {
            check(result.hasValue() && CParameterObject::alive == 1);
            const auto* data_ptr = result.value()->genericData();
            check(data_ptr && data_ptr->m_unknownClassName == "Missing" &&
                  data_ptr->m_unknownBase.get() == &cls);
            check(data_ptr->m_unknownBase.accessor() == &CParameterObject::GetStaticClassInfo);
            const auto copy = data_ptr->clone();
            check(copy->m_unknownBase.accessor() == data_ptr->m_unknownBase.accessor());
        }
    }
    factories.pop_back();
    check(CParameterObject::alive == 0);
    std::istringstream in;
    const auto rejected =
        construct_document_object_impl(in, CClassInfo::GetStaticClassInfo(), nullptr, options, ctx);
    check(rejected.encounteredError() &&
          rejected.getError()->code() == ErrorCode::INVALID_DOCUMENT_CONSTRUCTION);
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    std::istringstream bad("bad");
    bool caught = false;
    try {
        (void)construct_document_object_impl(bad, cls, &read_parameter, options, throwing);
    } catch (const CException& error) {
        caught = error.error().code() == ErrorCode::INVALID_DOCUMENT_CONSTRUCTION;
    }
    check(caught && CParameterObject::alive == 0);
#endif
}
