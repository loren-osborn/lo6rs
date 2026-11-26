#include <lorrs/memory.hpp>
static std::pmr::string startup(256,'p',lorrs::memory::resource());
int main(){if(startup.size()!=256||startup.get_allocator().resource()!=lorrs::memory::resource())return 1;auto p=lorrs::memory::allocate(13,alignof(int));lorrs::memory::deallocate(p,13,alignof(int));}
