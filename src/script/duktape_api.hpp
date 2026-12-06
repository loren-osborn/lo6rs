/** @file
 * @brief Duktape ABI, provider-backed heap and stack primitives.
 */
#pragma once
#include <lo6rs/memory.hpp>
#include <algorithm>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#ifdef LO6RS_DUKTAPE_DEBIAN_ABI
// Narrow public C API declarations for Debian's Duktape 2.7 Linux ABI only.
// See https://duktape.org/api.html and https://wiki.duktape.org/apictypes.
// Normal builds use the upstream development header instead.
extern "C" {
struct duk_hthread;
using duk_context = duk_hthread;
using duk_ret_t = int;
using duk_idx_t = int;
using duk_c_function = duk_ret_t (*)(duk_context*);
using duk_alloc_function = void* (*)(void*, std::size_t);
using duk_realloc_function = void* (*)(void*, void*, std::size_t);
using duk_free_function = void (*)(void*, void*);
using duk_fatal_function = void (*)(void*, const char*);
duk_context* duk_create_heap(duk_alloc_function, duk_realloc_function, duk_free_function, void*,
                             duk_fatal_function);
void duk_destroy_heap(duk_context*);
int duk_get_global_string(duk_context*, const char*);
int duk_put_global_string(duk_context*, const char*);
int duk_push_c_function(duk_context*, duk_c_function, int);
int duk_pcall(duk_context*, int);
void duk_push_number(duk_context*, double);
void duk_push_boolean(duk_context*, int);
void duk_push_null(duk_context*);
const char* duk_push_lstring(duk_context*, const char*, std::size_t);
int duk_push_array(duk_context*);
int duk_put_prop_index(duk_context*, int, unsigned int);
int duk_is_array(duk_context*, int);
std::size_t duk_get_length(duk_context*, int);
int duk_get_prop_index(duk_context*, int, unsigned int);
int duk_check_stack(duk_context*, int);
int duk_get_top(duk_context*);
void duk_set_top(duk_context*, int);
void duk_pop(duk_context*);
int duk_is_number(duk_context*, int);
int duk_is_boolean(duk_context*, int);
int duk_is_string(duk_context*, int);
int duk_is_null(duk_context*, int);
int duk_is_undefined(duk_context*, int);
double duk_get_number(duk_context*, int);
int duk_get_boolean(duk_context*, int);
const char* duk_get_lstring(duk_context*, int, std::size_t*);
const char* duk_safe_to_lstring(duk_context*, int, std::size_t*);
}
#else
#include <duktape.h>
#endif
namespace lo6rs::scripting::detail::duktape_api {
// Duktape's C callbacks do not report allocation sizes when freeing. Keep
// the size in an aligned prefix; never let a C++ exception cross the C ABI.
struct alignas(std::max_align_t) CHeapHeader {
    std::size_t m_size;
};
inline void* heap_allocate(void*, std::size_t n) noexcept {
    if (!n || n > std::numeric_limits<std::size_t>::max() - sizeof(CHeapHeader))
        return nullptr;
    try {
        auto raw_ptr = static_cast<std::byte*>(
            memory::allocate(n + sizeof(CHeapHeader), alignof(CHeapHeader)));
        std::memcpy(raw_ptr, &n, sizeof(n));
        return raw_ptr + sizeof(CHeapHeader);
    } catch (...) {
        return nullptr;
    }
}
inline void heap_free(void*, void* p_ptr) noexcept {
    if (!p_ptr)
        return;
    auto raw_ptr = static_cast<std::byte*>(p_ptr) - sizeof(CHeapHeader);
    std::size_t n;
    std::memcpy(&n, raw_ptr, sizeof(n));
    memory::deallocate(raw_ptr, n + sizeof(CHeapHeader), alignof(CHeapHeader));
}
inline void* heap_reallocate(void* user_ptr, void* p_ptr, std::size_t n) noexcept {
    if (!p_ptr)
        return heap_allocate(user_ptr, n);
    if (!n) {
        heap_free(user_ptr, p_ptr);
        return nullptr;
    }
    std::size_t old;
    std::memcpy(&old, static_cast<std::byte*>(p_ptr) - sizeof(CHeapHeader), sizeof(old));
    if (n == old)
        return p_ptr;
    auto next_ptr = heap_allocate(user_ptr, n);
    if (!next_ptr)
        return nullptr;
    std::memcpy(next_ptr, p_ptr, std::min(n, old));
    heap_free(user_ptr, p_ptr);
    return next_ptr;
}

inline void push_string(duk_context* c_ptr, std::string_view s) {
    duk_push_lstring(c_ptr, s.data(), s.size());
}
inline std::string get_string(duk_context* c_ptr, int i) {
    if (!duk_is_string(c_ptr, i))
        throw std::invalid_argument("expected string");
    std::size_t n{};
    auto p_ptr = duk_get_lstring(c_ptr, i, &n);
    return {p_ptr, n};
}
inline void push_pair(duk_context* c_ptr, std::string_view tag, std::string_view text) {
    auto a = duk_push_array(c_ptr);
    push_string(c_ptr, tag);
    duk_put_prop_index(c_ptr, a, 0);
    push_string(c_ptr, text);
    duk_put_prop_index(c_ptr, a, 1);
}
struct CStackRestore {
    duk_context* m_pC;
    int m_top;
    ~CStackRestore() {
        duk_set_top(m_pC, m_top);
    }
};
inline void check_call(duk_context* c_ptr, int n) {
    if (duk_pcall(c_ptr, n)) {
        std::size_t len{};
        auto p_ptr = duk_safe_to_lstring(c_ptr, -1, &len);
        throw std::runtime_error(std::string(p_ptr, len));
    }
}
} // namespace lo6rs::scripting::detail::duktape_api
