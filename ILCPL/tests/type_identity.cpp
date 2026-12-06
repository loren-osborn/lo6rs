#include "type_identity_shared.hpp"

#include <cstdio>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif

namespace {
struct CLocal {};
struct CDistinct {};
} // namespace

using ilcpl::type_id;
using namespace identity_test;

namespace another {
struct CObject {};
} // namespace another

static_assert(type_id<CObject>() == type_id<Alias>());
static_assert(type_id<CObject>() != type_id<CDistinct>());
static_assert(type_id<CObject>() != type_id<another::CObject>());
static_assert(type_id<int>() != type_id<unsigned int>());
static_assert(type_id<int>() != type_id<const int>());
static_assert(type_id<int>() != type_id<volatile int>());
static_assert(type_id<int*>() != type_id<const int*>());
static_assert(type_id<int* const>() != type_id<const int*>());
static_assert(type_id<int&>() != type_id<int&&>());
static_assert(type_id<int>() != type_id<int&>());
static_assert(type_id<int[2]>() != type_id<int[3]>());
static_assert(type_id<int[]>() != type_id<int[2]>());
static_assert(type_id<Function>() != type_id<Function*>());
static_assert(type_id<Function>() != type_id<int(double) noexcept>());
static_assert(type_id<Member>() != type_id<int CDistinct::*>());
static_assert(type_id<void>() != type_id<CIncomplete>());

#define ILCPL_TEST_CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::fprintf(stderr, "type identity check failed: %s\n", #condition);                  \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)

int main() {
    ILCPL_TEST_CHECK(type_id<CObject>() == other_object());
    ILCPL_TEST_CHECK(type_id<const CObject*&>() == other_reference());
    ILCPL_TEST_CHECK(type_id<CIncomplete>() == other_incomplete());
    ILCPL_TEST_CHECK(type_id<Function>() == other_function());
    ILCPL_TEST_CHECK(type_id<CLocal>() != other_private_type());
    ILCPL_TEST_CHECK(type_id<CObject>() != other_reference());
    auto id = type_id<CObject>();
    ILCPL_TEST_CHECK(id == type_id<Alias>());
    id = type_id<CDistinct>();
    ILCPL_TEST_CHECK(id != other_object());
    return 0;
}
