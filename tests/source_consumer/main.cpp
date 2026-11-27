#include <lo6rs/lo6rs.hpp>
#ifdef USE_DUKTAPE
#include <lo6rs/duktape.hpp>
#endif
#ifdef USE_NCURSES
#include <lo6rs/backends/ncurses.hpp>
#endif
#include <atomic>
#include <cstdlib>
#include <iostream>
#include <new>
#ifndef CUSTOM_CONFIG
LO6RS_DEFINE_DEFAULT_ALLOCATOR()
#else
namespace {
constinit std::atomic<unsigned long long> provider_allocations{0}, provider_deallocations{0};
constinit std::atomic<unsigned long long> duktape_heap_allocations{0};
} // namespace
namespace lo6rs::memory {
void* allocate(std::size_t n, std::size_t alignment, std::source_location site) {
    auto p = default_allocate(n, alignment);
    ++provider_allocations;
    if (std::string_view(site.file_name()).ends_with("duktape.cpp"))
        ++duktape_heap_allocations;
    return p;
}
void deallocate(void* p, std::size_t n, std::size_t alignment) noexcept {
    if (p)
        ++provider_deallocations;
    default_deallocate(p, n, alignment);
}
} // namespace lo6rs::memory
#endif

// Illustrate application-owned replacements for ordinary global C++ allocation.
// No exact allocation counts, layout or allocator implementation are assumed.
namespace {
std::atomic<unsigned long long> allocations{0}, deallocations{0};
void* allocate(std::size_t n) {
    for (;;) {
        if (auto p = std::malloc(n ? n : 1)) {
            ++allocations;
            return p;
        }
        auto handler = std::get_new_handler();
        if (!handler)
            throw std::bad_alloc();
        handler();
    }
}
void release(void* p) noexcept {
    if (p) {
        ++deallocations;
        std::free(p);
    }
}
} // namespace
void* operator new(std::size_t n) {
    return allocate(n);
}
void* operator new[](std::size_t n) {
    return allocate(n);
}
void operator delete(void* p) noexcept {
    release(p);
}
void operator delete[](void* p) noexcept {
    release(p);
}
void operator delete(void* p, std::size_t) noexcept {
    release(p);
}
void operator delete[](void* p, std::size_t) noexcept {
    release(p);
}

using namespace lo6rs;
struct Item : CObject {
    int value = 7;
    LO6RS_DECLARE_CLASS(Item, CObject);
};
LO6RS_BEGIN_CLASS(Item, "Item") LO6RS_PROPERTY(value, "Value", integer_type<int>(0, 10));
LO6RS_END_CLASS()
int main() {
    try {
#ifdef CUSTOM_CONFIG
        if (serialization::formats().size() != 1 ||
            serialization::formats().front()->id != "binary" || provider_allocations.load() == 0)
            return 1;
#else
        if (serialization::formats().size() != 3)
            return 2;
#endif
        auto a = allocations.load(), d = deallocations.load();
        {
            Item item;
            auto& format = *serialization::formats().front();
            std::stringstream stream;
            serialization::write_object(stream, item, format);
            Item copy;
            copy.value = 0;
            serialization::read_object(stream, copy, format);
            if (copy.value != 7)
                return 3;
#ifdef USE_DUKTAPE
            auto before_a = allocations.load(), before_d = deallocations.load();
#ifdef CUSTOM_CONFIG
            auto before_heap = duktape_heap_allocations.load();
#endif
            {
                scripting::DuktapeEngine js;
                js.bind("item", item);
                if (std::get<double>(js.evaluate("item.value=9; item.value")) != 9 ||
                    item.value != 9)
                    return 4;
            }
            if (allocations.load() <= before_a || deallocations.load() <= before_d)
                return 5;
#ifdef CUSTOM_CONFIG
            if (duktape_heap_allocations.load() <= before_heap ||
                provider_deallocations.load() == 0)
                return 9;
#endif
#endif
#ifdef USE_NCURSES
            editor::NcursesBackend backend;
            // No terminal is needed to construct an injected backend.
            if (backend.prompt(item.class_info().property("value"), "7"))
                return 6;
#endif
        }
        if (allocations.load() <= a || deallocations.load() <= d)
            return 7;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 8;
    }
}
