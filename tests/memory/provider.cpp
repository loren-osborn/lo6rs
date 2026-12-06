#include <lo6rs/memory.hpp>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <type_traits>

#if defined(LO6RS_TEST_MSVC_FAILURE_SWEEP)
static_assert(_ITERATOR_DEBUG_LEVEL == 0, "MSVC failure sweeps require proxy-free iterators");
#endif

namespace {
struct CRecord {
    void* m_pP{};
    std::size_t m_bytes{}, m_alignment{};
};
constexpr auto NO_FAILURE = std::numeric_limits<std::size_t>::max();
constinit std::size_t g_initializations{};
// A real first-use provider, with no allocation through itself during
// initialization. Trivial destruction keeps the bookkeeping available during
// static teardown; no dependency on another TU's dynamic initializer.
struct CState {
    std::array<CRecord, 16384> m_records{};
    std::size_t m_allocations{}, m_live{}, m_remaining = NO_FAILURE;
    unsigned m_line{};
    const char* m_pFile = "";
    CState() {
        ++g_initializations;
    }
};
static_assert(std::is_trivially_destructible_v<CState>);
CState& state() {
    static CState value;
    return value;
}
} // namespace
namespace probe {
std::size_t count() {
    return state().m_allocations;
}
std::size_t outstanding() {
    return state().m_live;
}
bool owns(const void* p_ptr) {
    auto address = reinterpret_cast<std::uintptr_t>(p_ptr);
    for (auto& r : state().m_records)
        if (r.m_pP) {
            auto base = reinterpret_cast<std::uintptr_t>(r.m_pP);
            if (address >= base && address - base < r.m_bytes)
                return true;
        }
    return false;
}
std::size_t initialization_count() {
    return g_initializations;
}
void fail() {
    state().m_remaining = 0;
}
void fail_after(std::size_t n) {
    state().m_remaining = n;
}
void cancel_failure() {
    state().m_remaining = NO_FAILURE;
}
unsigned line() {
    return state().m_line;
}
const char* file() {
    return state().m_pFile;
}
} // namespace probe
namespace lo6rs::memory {
void* allocate(std::size_t bytes, std::size_t alignment, std::source_location location) {
    auto& s = state();
    if (s.m_remaining != NO_FAILURE) {
        if (!s.m_remaining) {
            s.m_remaining = NO_FAILURE;
            throw std::bad_alloc();
        }
        --s.m_remaining;
    }
    auto p_ptr = default_allocate(bytes, alignment);
    for (auto& r : s.m_records)
        if (!r.m_pP) {
            r = {p_ptr, bytes, alignment};
            ++s.m_allocations;
            ++s.m_live;
            s.m_line = location.line();
            s.m_pFile = location.file_name();
            return p_ptr;
        }
    std::abort();
}
void deallocate(void* p_ptr, std::size_t bytes, std::size_t alignment) noexcept {
    if (!p_ptr)
        return;
    auto& s = state();
    for (auto& r : s.m_records)
        if (r.m_pP == p_ptr) {
            if (r.m_bytes != bytes || r.m_alignment != alignment) {
                std::fprintf(stderr,
                             "provider deallocation mismatch: expected %zu/%zu, got %zu/%zu\n",
                             r.m_bytes, r.m_alignment, bytes, alignment);
                std::fflush(stderr);
                std::abort();
            }
            r = {};
            --s.m_live;
            default_deallocate(p_ptr, bytes, alignment);
            return;
        }
    std::fprintf(stderr, "provider deallocation: unknown pointer %p\n", p_ptr);
    std::fflush(stderr);
    std::abort();
}
} // namespace lo6rs::memory
