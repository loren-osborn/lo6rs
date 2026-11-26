#include <lorrs/memory.hpp>
int main(){auto p=lorrs::memory::allocate(13,alignof(int));lorrs::memory::deallocate(p,13,alignof(int));}
