#include <lo6rs/memory.hpp>
#include <cstdlib>
#include <limits>
#include <string_view>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()

namespace {
struct alignas(64) CAligned : lo6rs::memory::CAllocated {
    int m_value = 42;
};
void overflow(std::string_view kind) {
    if (kind == "array") {
        lo6rs::memory::CAllocator<CAligned> allocator;
        (void)allocator.allocate(std::numeric_limits<std::size_t>::max() / sizeof(CAligned) + 1);
    } else if (kind == "aligned") {
        (void)CAligned::operator new(std::numeric_limits<std::size_t>::max(), std::align_val_t{64});
    }
}
} // namespace
int main(int argc, char** argv) {
    if (argc == 2) {
        const std::string_view kind(argv[1]);
        if (kind != "array" && kind != "aligned")
            return EXIT_FAILURE;
#if LO6RS_HAS_EXCEPTIONS
        try {
            overflow(kind);
        } catch (const std::bad_array_new_length&) {
            return kind == "array" ? EXIT_SUCCESS : EXIT_FAILURE;
        } catch (const std::bad_alloc&) {
            return kind == "aligned" ? EXIT_SUCCESS : EXIT_FAILURE;
        }
#else
        std::set_terminate([] { std::exit(EXIT_SUCCESS); });
        overflow(kind);
#endif
        return EXIT_FAILURE;
    }
    auto ptr = std::make_unique<CAligned>();
    lo6rs::memory::Vector<int> values{1, 2, 3};
    return ptr->m_value == 42 && values[2] == 3 ? EXIT_SUCCESS : EXIT_FAILURE;
}
