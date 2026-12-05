#include "noninteractive_errors.hpp"
#ifdef _MSC_VER
// Run after CRT initialization, before ordinary application initializers.
// Only linked into the startup-failure test executable.
#pragma warning(push)
#pragma warning(disable : 4073)
#pragma init_seg(lib)
#pragma warning(pop)
namespace {
struct CNoninteractiveStartup {
    CNoninteractiveStartup() {
        configure_noninteractive_test_errors();
    }
};
CNoninteractiveStartup noninteractive_startup;
} // namespace
#endif
