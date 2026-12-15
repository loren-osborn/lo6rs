#include <lo6rs/self_reflection.hpp>
#include <lo6rs/reflection/error_classes.hpp>
#include <cstdlib>

// Deliberately links the memory provider but no application metadata schema.
// Fundamental metadata must not depend on the application vocabulary that
// may itself contain semantic descriptors.
using namespace lo6rs;
namespace {
void check(bool condition) {
    if (!condition)
        std::abort();
}
}
int main() {
    const auto startup_count = class_registry().size();
    check(startup_count == 19); // root, five base, ten numeric, three diagnostic classes
    const auto& root = CObject::GetStaticClassInfo();
    const auto& meta = CClassInfo::GetStaticClassInfo();
    const auto& types = CType::GetStaticClassInfo();
    check(root.isPublished() && !root.parent());
    check(meta.isPublished() && meta.parent() == &root && &meta.GetClassInfo() == &meta);
    auto type = integer_type<std::int32_t>();
    check(type->GetClassInfo().isA(types));
    check(type->GetClassInfo().isPublished());
    CError error("failure");
    check(error.GetClassInfo().isPublished());
    check(error.GetClassInfo().property("cause").type().referencedClass() == &error.GetClassInfo());
    check(CProperty::GetStaticClassInfo().isPublished());
    check(CMethod::GetStaticClassInfo().isPublished());
    check(CParameter::GetStaticClassInfo().isPublished());

    // The empty built-in vocabulary is not a path for bypassing validation.
    const auto count = class_registry().size();
    check(count == startup_count);
    CClassInfo invalid(CName{"UnapprovedMetadata"}, &root);
    invalid.addMetadata("unexpected", 1);
    CCallStackDebugContext ctx;
    const auto rejected = detail::register_builtin_class_impl(invalid, ctx);
    check(rejected.encounteredError() &&
          rejected.getError()->code() == ErrorCode::INVALID_METADATA_DEFINITION);
    check(!invalid.isPublished() && class_registry().size() == count);
}
