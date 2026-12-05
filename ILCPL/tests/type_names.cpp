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
            std::fprintf(stderr, "type name check failed: %s\n", #condition);                       \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)

namespace world {
struct Enemy;
}
namespace game {
struct Enemy;
}

int main() {
    using namespace ilcpl;
    TypeCatalog catalog;
    TypeNames names(catalog);
    const auto& left = catalog.register_type<const world::Enemy*>();
    const auto& right = catalog.register_type<world::Enemy* const>();
    const auto& reference = catalog.register_type<world::Enemy*&>();
    CHECK(names.canonical_name(left).empty());
    CHECK(names.bind<world::Enemy>("world::Enemy"));
    CHECK(names.bind<world::Enemy>(" ::world :: Enemy "));
    CHECK(!names.bind<world::Enemy>("other::Enemy"));
    CHECK(!names.bind<game::Enemy>("world::Enemy"));
    CHECK(!names.bind<game::Enemy>("int"));
    CHECK(!names.bind<game::Enemy>("const X"));
    CHECK(!names.bind<game::Enemy>("game:::Enemy"));
    CHECK(names.bind<game::Enemy>("game::Enemy"));
    CHECK(names.find("Enemy") == nullptr);
    CHECK(names.find("game::Enemy")->id() == type_id<game::Enemy>());
    CHECK(names.find(" const ::world :: Enemy * ") == &left);
    CHECK(names.find("world::Enemy const*") == &left);
    CHECK(names.find("world::Enemy * const") == &right);
    CHECK(names.find("world::Enemy * &") == &reference);
    CHECK(names.canonical_name(left) == "world::Enemy const*");
    CHECK(names.canonical_name(right) == "world::Enemy* const");
    CHECK(names.find("world::Enemy&&") == nullptr);
    CHECK(names.find("world::Enemy & *") == nullptr);
    CHECK(names.find("world::Enemy const const*") == nullptr);
    CHECK(names.find("world::Enemy garbage") == nullptr);
    CHECK(names.find("") == nullptr);
    const auto& number = catalog.register_type<unsigned long long>();
    CHECK(names.find("long unsigned long int") == &number);
    CHECK(names.canonical_name(number) == "unsigned long long");
    const auto& integer = catalog.register_type<int>();
    CHECK(names.find("signed") == &integer);
    CHECK(names.find("int signed") == &integer);
    CHECK(names.find("unsigned unsigned int") == nullptr);
    const auto& cv = catalog.register_type<volatile const int* volatile&>();
    CHECK(names.find("volatile int const * volatile &") == &cv);
    CHECK(names.canonical_name(cv) == "int const volatile* volatile&");
    CHECK(names.find("double") == nullptr);
    CHECK(!names.bind<int>("Integer"));
    CHECK(!names.bind<world::Enemy*>("Pointer"));
    return 0;
}
