#include <lo6rs/reflection.hpp>
#include <lo6rs/detail/property_snapshot.hpp>
#include <cstdlib>
using namespace lo6rs;
namespace {
void check(bool value) {
    if (!value)
        std::abort();
}
struct CBase : CObject {
    LO6RS_DECLARE_CLASS(CBase, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CBase, "RuntimePropertyBase", "Runtime Property Base")
LO6RS_END_CLASS()
const CClassInfo& define(std::string_view name) {
    auto info = std::make_unique<CRuntimeDefinedClass>(CName{name}, &CBase::GetStaticClassInfo());
    info->addRuntimeProperty(CName{"value"}, integer_type<int>(1, 9, 4));
    return register_runtime_class(std::move(info), [](const CClassInfo& descriptor) {
        return std::make_unique<CRuntimeDefined<CBase>>(descriptor);
    });
}
} // namespace
int main() {
    const auto& one = define("RuntimePropertyOne");
    const auto& two = define("RuntimePropertyTwo");
    auto object = one.create();
    auto other = two.create();
    auto native = CBase::GetStaticClassInfo().create();
    const auto& prop = one.property("value");
    CCallStackDebugContext ctx;
    check(prop.supportsResultOperations());
    const auto address = prop.addressImpl(*object, ctx);
    const auto const_address = prop.addressImpl(std::as_const(*object), ctx);
    const auto copied = prop.copyImpl(*object, ctx);
    check(address.hasValue() && address.value() == prop.address(*object));
    check(const_address.hasValue() && const_address.value() == prop.address(*object));
    check(copied.hasValue() && memory::any_cast<int>(copied.value()) == 4);
    const auto snapshot = lo6rs::detail::CPropertySnapshot::captureImpl(prop, *object, ctx);
    check(snapshot.hasValue());
    check(prop.assignImpl(*object, 8, ctx).hasValue());
    check(prop.get<int>(*object) == 8);
    check(prop.assignImpl(*object, 10, ctx).encounteredError());
    check(prop.assignImpl(*object, std::string("bad"), ctx).encounteredError());
    check(prop.get<int>(*object) == 8);
    check(snapshot.value().restoreImpl(*object, ctx).hasValue());
    check(prop.get<int>(*object) == 4);
    for (auto* bad : {other.get(), native.get()}) {
        auto failure = prop.copyImpl(*bad, ctx);
        check(failure.encounteredError() &&
              failure.getError()->code() == ErrorCode::INVALID_PROPERTY_STORAGE);
        check(prop.assignImpl(*bad, 6, ctx).encounteredError());
        const auto rejected = lo6rs::detail::CPropertySnapshot::captureImpl(prop, *bad, ctx);
        check(rejected.encounteredError() &&
              rejected.getError()->code() == ErrorCode::INVALID_PROPERTY_STORAGE);
        const auto restore = snapshot.value().restoreImpl(*bad, ctx);
        check(restore.encounteredError() &&
              restore.getError()->code() == ErrorCode::INVALID_PROPERTY_STORAGE);
        bool caught = false;
        try {
            (void)prop.address(*bad);
        } catch (const std::invalid_argument&) {
            caught = true;
        }
        check(caught);
    }
    check(two.property("value").get<int>(*other) == 4);
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)prop.assignImpl(*other, 5, throwing);
    } catch (const CException& error) {
        caught = error.error().code() == ErrorCode::INVALID_PROPERTY_STORAGE;
    }
    check(caught);
#endif
}
