#include <lo6rs/memory.hpp>
static std::pmr::string g_startup(256, 'p', lo6rs::memory::resource());
int main() {
    if (g_startup.size() != 256 ||
        g_startup.get_allocator().resource() != lo6rs::memory::resource())
        return 1;
    auto ptr = lo6rs::memory::allocate(13, alignof(int));
    lo6rs::memory::deallocate(ptr, 13, alignof(int));
}
