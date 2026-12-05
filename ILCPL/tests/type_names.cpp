#include <ilcpl/type_names.hpp>

#include <cstdio>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::fprintf(stderr, "type name check failed: %s\n", #condition);                      \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)

namespace world {
struct CEnemy;
}
namespace game {
struct CEnemy;
}

int main() {
    using namespace ilcpl;
    CTypeCatalog catalog;
    CTypeNames names(catalog);
    const auto& left = catalog.registerType<const world::CEnemy*>();
    const auto& right = catalog.registerType<world::CEnemy* const>();
    const auto& reference = catalog.registerType<world::CEnemy*&>();
    CHECK(names.canonicalName(left).empty());
    CHECK(names.bind<world::CEnemy>("world::Enemy"));
    CHECK(names.bind<world::CEnemy>(" ::world :: Enemy "));
    CHECK(!names.bind<world::CEnemy>("other::Enemy"));
    CHECK(!names.bind<game::CEnemy>("world::Enemy"));
    CHECK(!names.bind<game::CEnemy>("int"));
    CHECK(!names.bind<game::CEnemy>("const X"));
    CHECK(!names.bind<game::CEnemy>("game:::Enemy"));
    CHECK(names.bind<game::CEnemy>("game::Enemy"));
    CHECK(names.find("Enemy") == nullptr);
    CHECK(names.find("game::Enemy")->id() == type_id<game::CEnemy>());
    CHECK(names.find(" const ::world :: Enemy * ") == &left);
    CHECK(names.find("world::Enemy const*") == &left);
    CHECK(names.find("world::Enemy * const") == &right);
    CHECK(names.find("world::Enemy * &") == &reference);
    CHECK(names.canonicalName(left) == "world::Enemy const*");
    CHECK(names.canonicalName(right) == "world::Enemy* const");
    CHECK(names.find("world::Enemy&&") == nullptr);
    CHECK(names.find("world::Enemy & *") == nullptr);
    CHECK(names.find("world::Enemy const const*") == nullptr);
    CHECK(names.find("world::Enemy garbage") == nullptr);
    CHECK(names.find("") == nullptr);
    const auto& number = catalog.registerType<unsigned long long>();
    CHECK(names.find("long unsigned long int") == &number);
    CHECK(names.canonicalName(number) == "unsigned long long");
    const auto& integer = catalog.registerType<int>();
    CHECK(names.find("signed") == &integer);
    CHECK(names.find("int signed") == &integer);
    CHECK(names.find("unsigned unsigned int") == nullptr);
    const auto& cv = catalog.registerType<volatile const int* volatile&>();
    CHECK(names.find("volatile int const * volatile &") == &cv);
    CHECK(names.canonicalName(cv) == "int const volatile* volatile&");
    CHECK(names.find("double") == nullptr);
    CHECK(!names.bind<int>("Integer"));
    CHECK(!names.bind<world::CEnemy*>("Pointer"));
    return 0;
}
