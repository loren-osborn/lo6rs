#include <ilcpl/type_catalog.hpp>

#include <cstdio>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::fprintf(stderr, "catalog check failed: %s\n", #condition);                        \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)

struct CEnemy;
enum class Mode : unsigned { IDLE };

int main() {
    using namespace ilcpl;
    CTypeCatalog catalog;
    CHECK(catalog.size() == 0);
    CHECK(catalog.find(type_id<CEnemy>()) == nullptr);
    const auto& reference = catalog.registerType<CEnemy*&>();
    CHECK(catalog.size() == 3);
    CHECK(reference.id() == type_id<CEnemy*&>());
    CHECK(reference.kind() == TypeKind::LVALUE_REFERENCE);
    const auto* pointer_ptr = reference.component();
    CHECK(pointer_ptr && pointer_ptr->kind() == TypeKind::POINTER);
    CHECK(pointer_ptr->id() == type_id<CEnemy*>());
    CHECK(pointer_ptr->component()->kind() == TypeKind::CLASS_TYPE);
    CHECK(pointer_ptr->component()->id() == type_id<CEnemy>());
    CHECK(pointer_ptr->component()->component() == nullptr);
    CHECK(catalog.find(type_id<CEnemy*>()) == pointer_ptr);
    CHECK(&catalog.registerType<CEnemy*&>() == &reference);
    CHECK(catalog.size() == 3);
    const auto& qualified = catalog.registerType<const volatile CEnemy* const&&>();
    CHECK(qualified.kind() == TypeKind::RVALUE_REFERENCE);
    const auto* const_pointer_ptr = qualified.component();
    CHECK(const_pointer_ptr->kind() == TypeKind::QUALIFIED);
    CHECK(const_pointer_ptr->isConst() && !const_pointer_ptr->isVolatile());
    const auto* pointee_ptr = const_pointer_ptr->component()->component();
    CHECK(pointee_ptr->kind() == TypeKind::QUALIFIED);
    CHECK(pointee_ptr->isConst() && pointee_ptr->isVolatile());
    CHECK(pointee_ptr->component() == pointer_ptr->component());
    CHECK(catalog.registerType<Mode>().kind() == TypeKind::ENUMERATION);
    CHECK(catalog.registerType<void>().kind() == TypeKind::VOID_TYPE);
    CHECK(catalog.registerType<int>().kind() == TypeKind::FUNDAMENTAL);
    CHECK(catalog.find(type_id<CEnemy*&>()) == &reference);
    CTypeCatalog independent;
    CHECK(independent.size() == 0);
    CHECK(&independent.registerType<CEnemy>() == pointer_ptr->component());
    return 0;
}
