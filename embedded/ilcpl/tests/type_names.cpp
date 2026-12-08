#include <ilcpl/type_names.hpp>

#include <cstdio>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif

#define ILCPL_TEST_CHECK(condition)                                                                \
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
    ILCPL_TEST_CHECK(names.canonicalName(left).empty());
    ILCPL_TEST_CHECK(names.bind<world::CEnemy>("world::Enemy"));
    ILCPL_TEST_CHECK(names.bind<world::CEnemy>(" ::world :: Enemy "));
    ILCPL_TEST_CHECK(!names.bind<world::CEnemy>("other::Enemy"));
    ILCPL_TEST_CHECK(!names.bind<game::CEnemy>("world::Enemy"));
    ILCPL_TEST_CHECK(!names.bind<game::CEnemy>("int"));
    ILCPL_TEST_CHECK(!names.bind<game::CEnemy>("const X"));
    ILCPL_TEST_CHECK(!names.bind<game::CEnemy>("game:::Enemy"));
    ILCPL_TEST_CHECK(names.bind<game::CEnemy>("game::Enemy"));
    ILCPL_TEST_CHECK(names.find("Enemy") == nullptr);
    ILCPL_TEST_CHECK(names.find("game::Enemy")->id() == type_id<game::CEnemy>());
    ILCPL_TEST_CHECK(names.find(" const ::world :: Enemy * ") == &left);
    ILCPL_TEST_CHECK(names.find("world::Enemy const*") == &left);
    ILCPL_TEST_CHECK(names.find("world::Enemy * const") == &right);
    ILCPL_TEST_CHECK(names.find("world::Enemy * &") == &reference);
    ILCPL_TEST_CHECK(names.canonicalName(left) == "world::Enemy const*");
    ILCPL_TEST_CHECK(names.canonicalName(right) == "world::Enemy* const");
    ILCPL_TEST_CHECK(names.find("world::Enemy&&") == nullptr);
    ILCPL_TEST_CHECK(names.find("world::Enemy & *") == nullptr);
    ILCPL_TEST_CHECK(names.find("world::Enemy const const*") == nullptr);
    ILCPL_TEST_CHECK(names.find("world::Enemy garbage") == nullptr);
    ILCPL_TEST_CHECK(names.find("") == nullptr);
    const auto& number = catalog.registerType<unsigned long long>();
    ILCPL_TEST_CHECK(names.find("long unsigned long int") == &number);
    ILCPL_TEST_CHECK(names.canonicalName(number) == "unsigned long long");
    const auto& integer = catalog.registerType<int>();
    ILCPL_TEST_CHECK(names.find("signed") == &integer);
    ILCPL_TEST_CHECK(names.find("int signed") == &integer);
    ILCPL_TEST_CHECK(names.find("unsigned unsigned int") == nullptr);
    const auto& cv = catalog.registerType<volatile const int* volatile&>();
    ILCPL_TEST_CHECK(names.find("volatile int const * volatile &") == &cv);
    ILCPL_TEST_CHECK(names.canonicalName(cv) == "int const volatile* volatile&");
    ILCPL_TEST_CHECK(names.find("double") == nullptr);
    ILCPL_TEST_CHECK(!names.bind<int>("Integer"));
    ILCPL_TEST_CHECK(!names.bind<world::CEnemy*>("Pointer"));
    const auto& rvalue = catalog.registerType<world::CEnemy&&>();
    ILCPL_TEST_CHECK(names.find("world::Enemy &&") == &rvalue);
    ILCPL_TEST_CHECK(names.canonicalName(rvalue) == "world::Enemy&&");
    // Invalid syntax must not resolve to the same registered native type.
    for (const auto* spelling : {"world::Enemy[]", "world::", "::", "const const int",
                                 "int* const const", "int* volatile volatile", "int @"})
        ILCPL_TEST_CHECK(names.find(spelling) == nullptr);
    return 0;
}
