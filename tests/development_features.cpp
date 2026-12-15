#include <lo6rs/config.hpp>
#include <memory>
#include <string>

static_assert(LO6RS_HAS_RTTI == EXPECT_RTTI);
static_assert(LO6RS_HAS_EXCEPTIONS == EXPECT_EXCEPTIONS);
static_assert(LO6RS_ENABLE_EXCEPTIONS == EXPECT_WRAPPERS);

int main() {
    const auto value = std::make_unique<std::string>("development mode");
    return value->empty() ? 1 : 0;
}
