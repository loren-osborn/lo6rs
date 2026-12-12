#include <lo6rs/config.hpp>
#include <lo6rs/config.hpp>

static_assert(LO6RS_HAS_RTTI == EXPECT_RTTI);
static_assert(LO6RS_HAS_EXCEPTIONS == EXPECT_EXCEPTIONS);
static_assert(LO6RS_ENABLE_EXCEPTIONS == EXPECT_WRAPPERS);
static_assert(LO6RS_VERIFY_NATIVE_CASTS == 0);
int main() {}
