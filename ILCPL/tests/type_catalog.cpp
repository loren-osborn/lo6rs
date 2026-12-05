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
            std::fprintf(stderr, "catalog check failed: %s\n", #condition);                         \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)

struct Enemy;
enum class Mode : unsigned { idle };

int main() {
    using namespace ilcpl;
    TypeCatalog catalog;
    CHECK(catalog.size() == 0);
    CHECK(catalog.find(type_id<Enemy>()) == nullptr);
    const auto& reference = catalog.register_type<Enemy*&>();
    CHECK(catalog.size() == 3);
    CHECK(reference.id() == type_id<Enemy*&>());
    CHECK(reference.kind() == TypeKind::lvalue_reference);
    const auto* pointer = reference.component();
    CHECK(pointer && pointer->kind() == TypeKind::pointer);
    CHECK(pointer->id() == type_id<Enemy*>());
    CHECK(pointer->component()->kind() == TypeKind::class_type);
    CHECK(pointer->component()->id() == type_id<Enemy>());
    CHECK(pointer->component()->component() == nullptr);
    CHECK(catalog.find(type_id<Enemy*>()) == pointer);
    CHECK(&catalog.register_type<Enemy*&>() == &reference);
    CHECK(catalog.size() == 3);
    const auto& qualified = catalog.register_type<const volatile Enemy* const&&>();
    CHECK(qualified.kind() == TypeKind::rvalue_reference);
    const auto* const_pointer = qualified.component();
    CHECK(const_pointer->kind() == TypeKind::qualified);
    CHECK(const_pointer->is_const() && !const_pointer->is_volatile());
    const auto* pointee = const_pointer->component()->component();
    CHECK(pointee->kind() == TypeKind::qualified);
    CHECK(pointee->is_const() && pointee->is_volatile());
    CHECK(pointee->component() == pointer->component());
    CHECK(catalog.register_type<Mode>().kind() == TypeKind::enumeration);
    CHECK(catalog.register_type<void>().kind() == TypeKind::void_type);
    CHECK(catalog.register_type<int>().kind() == TypeKind::fundamental);
    CHECK(catalog.find(type_id<Enemy*&>()) == &reference);
    TypeCatalog independent;
    CHECK(independent.size() == 0);
    CHECK(&independent.register_type<Enemy>() == pointer->component());
    return 0;
}
