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
    const auto* pPointer = reference.component();
    CHECK(pPointer && pPointer->kind() == TypeKind::POINTER);
    CHECK(pPointer->id() == type_id<CEnemy*>());
    CHECK(pPointer->component()->kind() == TypeKind::CLASS_TYPE);
    CHECK(pPointer->component()->id() == type_id<CEnemy>());
    CHECK(pPointer->component()->component() == nullptr);
    CHECK(catalog.find(type_id<CEnemy*>()) == pPointer);
    CHECK(&catalog.registerType<CEnemy*&>() == &reference);
    CHECK(catalog.size() == 3);
    const auto& qualified = catalog.registerType<const volatile CEnemy* const&&>();
    CHECK(qualified.kind() == TypeKind::RVALUE_REFERENCE);
    const auto* pConstPointer = qualified.component();
    CHECK(pConstPointer->kind() == TypeKind::QUALIFIED);
    CHECK(pConstPointer->isConst() && !pConstPointer->isVolatile());
    const auto* pPointee = pConstPointer->component()->component();
    CHECK(pPointee->kind() == TypeKind::QUALIFIED);
    CHECK(pPointee->isConst() && pPointee->isVolatile());
    CHECK(pPointee->component() == pPointer->component());
    CHECK(catalog.registerType<Mode>().kind() == TypeKind::ENUMERATION);
    CHECK(catalog.registerType<void>().kind() == TypeKind::VOID_TYPE);
    CHECK(catalog.registerType<int>().kind() == TypeKind::FUNDAMENTAL);
    CHECK(catalog.find(type_id<CEnemy*&>()) == &reference);
    CTypeCatalog independent;
    CHECK(independent.size() == 0);
    CHECK(&independent.registerType<CEnemy>() == pPointer->component());
    return 0;
}
