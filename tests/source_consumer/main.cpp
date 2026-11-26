#include <lorrs/lorrs.hpp>
#ifdef USE_DUKTAPE
#include <lorrs/duktape.hpp>
#endif
#ifdef USE_NCURSES
#include <lorrs/backends/ncurses.hpp>
#endif
#include <atomic>
#include <cstdlib>
#include <iostream>
#include <new>

// Illustrate application-owned replacements for ordinary global C++ allocation.
// No exact allocation counts, layout or allocator implementation are assumed.
namespace {
std::atomic<unsigned long long> allocations{0}, deallocations{0};
void* allocate(std::size_t n) {
    for (;;) {
        if (auto p=std::malloc(n ? n : 1)) { ++allocations; return p; }
        auto handler=std::get_new_handler();
        if (!handler) throw std::bad_alloc();
        handler();
    }
}
void release(void* p) noexcept { if (p) { ++deallocations; std::free(p); } }
}
void* operator new(std::size_t n) { return allocate(n); }
void* operator new[](std::size_t n) { return allocate(n); }
void operator delete(void* p) noexcept { release(p); }
void operator delete[](void* p) noexcept { release(p); }
void operator delete(void* p, std::size_t) noexcept { release(p); }
void operator delete[](void* p, std::size_t) noexcept { release(p); }

using namespace lorrs;
struct Item:CObject { int value=7; LORRS_DECLARE_CLASS(Item,CObject); };
LORRS_BEGIN_CLASS(Item,"Item") LORRS_PROPERTY(value,"Value",integer_type<int>(0,10)); LORRS_END_CLASS()
int main() {
    try {
#ifdef CUSTOM_CONFIG
        if (serialization::formats().size()!=1 || serialization::formats().front()->id!="binary") return 1;
#else
        if (serialization::formats().size()!=3) return 2;
#endif
        auto a=allocations.load(), d=deallocations.load();
        {
            Item item;
            auto& format=*serialization::formats().front();
            std::stringstream stream;
            serialization::write_object(stream,item,format);
            Item copy; copy.value=0;
            serialization::read_object(stream,copy,format);
            if (copy.value!=7) return 3;
#ifdef USE_DUKTAPE
            auto before_a=allocations.load(), before_d=deallocations.load();
            {
                scripting::DuktapeEngine js;
                js.bind("item",item);
                if (std::get<double>(js.evaluate("item.value=9; item.value"))!=9 || item.value!=9) return 4;
            }
            if (allocations.load()<=before_a || deallocations.load()<=before_d) return 5;
#endif
#ifdef USE_NCURSES
            editor::NcursesBackend backend;
            // No terminal is needed to construct an injected backend.
            if (backend.prompt(item.class_info().property("value"),"7")) return 6;
#endif
        }
        if (allocations.load()<=a || deallocations.load()<=d) return 7;
        return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 8; }
}
