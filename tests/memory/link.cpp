#include <lo6rs/memory.hpp>
static std::pmr::string startup(256, 'p', lo6rs::memory::resource());
int main() {
    if (startup.size() != 256 || startup.get_allocator().resource() != lo6rs::memory::resource())
        return 1;
    auto p = lo6rs::memory::allocate(13, alignof(int));
    lo6rs::memory::deallocate(p, 13, alignof(int));
}
