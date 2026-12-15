#include <lo6rs/reflection/error_classes.hpp>
#include <lo6rs/self_reflection.hpp>
const lo6rs::CClassInfo& lo6rs::CErrorContext::GetStaticClassInfo() {
    return detail::CErrorReflectionBuilder::contextInfo();
}
const lo6rs::CClassInfo& lo6rs::serialization::CError::GetStaticClassInfo() {
    return lo6rs::detail::CErrorReflectionBuilder::errorInfo();
}
const lo6rs::CClassInfo& lo6rs::serialization::CInvalidBooleanError::GetStaticClassInfo() {
    return lo6rs::detail::CErrorReflectionBuilder::invalidBooleanInfo();
}
extern "C" bool check_foundation(const lo6rs::CError& error) {
    const auto& cls = error.GetClassInfo();
    return cls.isPublished() && cls.parent() == &lo6rs::CObject::GetStaticClassInfo() &&
        &cls == &lo6rs::CError::GetStaticClassInfo() && cls.property("cause").type().referencedClass() == &cls &&
        lo6rs::class_registry().size() == 19;
}
