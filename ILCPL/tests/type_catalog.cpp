#include <ilcpl/function_signature.hpp>

#include <cstdio>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif

#define ILCPL_TEST_CHECK(condition)                                                                           \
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
    ILCPL_TEST_CHECK(catalog.size() == 0);
    ILCPL_TEST_CHECK(catalog.find(type_id<CEnemy>()) == nullptr);
    const auto& reference = catalog.registerType<CEnemy*&>();
    ILCPL_TEST_CHECK(catalog.size() == 3);
    ILCPL_TEST_CHECK(reference.id() == type_id<CEnemy*&>());
    ILCPL_TEST_CHECK(reference.kind() == TypeKind::LVALUE_REFERENCE);
    const auto* pointer_ptr = reference.component();
    ILCPL_TEST_CHECK(pointer_ptr && pointer_ptr->kind() == TypeKind::POINTER);
    ILCPL_TEST_CHECK(pointer_ptr->id() == type_id<CEnemy*>());
    ILCPL_TEST_CHECK(pointer_ptr->component()->kind() == TypeKind::CLASS_TYPE);
    ILCPL_TEST_CHECK(pointer_ptr->component()->id() == type_id<CEnemy>());
    ILCPL_TEST_CHECK(pointer_ptr->component()->component() == nullptr);
    ILCPL_TEST_CHECK(catalog.find(type_id<CEnemy*>()) == pointer_ptr);
    ILCPL_TEST_CHECK(&catalog.registerType<CEnemy*&>() == &reference);
    ILCPL_TEST_CHECK(catalog.size() == 3);
    const auto& qualified = catalog.registerType<const volatile CEnemy* const&&>();
    ILCPL_TEST_CHECK(qualified.kind() == TypeKind::RVALUE_REFERENCE);
    const auto* const_pointer_ptr = qualified.component();
    ILCPL_TEST_CHECK(const_pointer_ptr->kind() == TypeKind::QUALIFIED);
    ILCPL_TEST_CHECK(const_pointer_ptr->isConst() && !const_pointer_ptr->isVolatile());
    const auto* pointee_ptr = const_pointer_ptr->component()->component();
    ILCPL_TEST_CHECK(pointee_ptr->kind() == TypeKind::QUALIFIED);
    ILCPL_TEST_CHECK(pointee_ptr->isConst() && pointee_ptr->isVolatile());
    ILCPL_TEST_CHECK(pointee_ptr->component() == pointer_ptr->component());
    ILCPL_TEST_CHECK(catalog.registerType<Mode>().kind() == TypeKind::ENUMERATION);
    ILCPL_TEST_CHECK(catalog.registerType<void>().kind() == TypeKind::VOID_TYPE);
    ILCPL_TEST_CHECK(catalog.registerType<int>().kind() == TypeKind::FUNDAMENTAL);
    ILCPL_TEST_CHECK(catalog.find(type_id<CEnemy*&>()) == &reference);
    CTypeCatalog independent;
    ILCPL_TEST_CHECK(independent.size() == 0);
    ILCPL_TEST_CHECK(&independent.registerType<CEnemy>() == pointer_ptr->component());
    // Describing a signature must not instantiate the invocation machinery.
    const auto& signature = function_signature<const CEnemy&, true, CEnemy*&, const int&>();
    register_signature(independent, signature);
    ILCPL_TEST_CHECK(signature.m_bIsNoexcept);
    ILCPL_TEST_CHECK(signature.m_pReturnType->id() == type_id<const CEnemy&>());
    ILCPL_TEST_CHECK(signature.m_parameters.size() == 2);
    ILCPL_TEST_CHECK(signature.m_parameters[0].m_pType->id() == type_id<CEnemy*&>());
    ILCPL_TEST_CHECK(signature.m_parameters[1].m_pType->id() == type_id<const int&>());
    ILCPL_TEST_CHECK(independent.find(type_id<const CEnemy>()));
    ILCPL_TEST_CHECK(independent.find(type_id<int>()));
    const auto before = independent.size();
    register_signature(independent, signature);
    ILCPL_TEST_CHECK(independent.size() == before);
    return 0;
}
