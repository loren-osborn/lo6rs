#include "type_identity_shared.hpp"

#include <cstdio>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif

namespace {
struct Local {};
struct Distinct {};
} // namespace

using ilcpl::type_id;
using namespace identity_test;

namespace another {
struct Object {};
} // namespace another

static_assert(type_id<Object>() == type_id<Alias>());
static_assert(type_id<Object>() != type_id<Distinct>());
static_assert(type_id<Object>() != type_id<another::Object>());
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
static_assert(type_id<Member>() != type_id<int Distinct::*>());
static_assert(type_id<void>() != type_id<Incomplete>());

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::fprintf(stderr, "type identity check failed: %s\n", #condition);                  \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)

int main() {
    CHECK(type_id<Object>() == other_object());
    CHECK(type_id<const Object*&>() == other_reference());
    CHECK(type_id<Incomplete>() == other_incomplete());
    CHECK(type_id<Function>() == other_function());
    CHECK(type_id<Local>() != other_private_type());
    CHECK(type_id<Object>() != other_reference());
    auto id = type_id<Object>();
    CHECK(id == type_id<Alias>());
    id = type_id<Distinct>();
    CHECK(id != other_object());
    return 0;
}
