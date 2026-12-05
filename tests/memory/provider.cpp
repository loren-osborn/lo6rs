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
    void* p{};
    std::size_t bytes{}, alignment{};
};
constexpr auto no_failure = std::numeric_limits<std::size_t>::max();
constinit std::size_t initializations{};
// A real first-use provider, with no allocation through itself during
// initialization. Trivial destruction keeps the bookkeeping available during
// static teardown; no dependency on another TU's dynamic initializer.
struct CState {
    std::array<CRecord, 16384> records{};
    std::size_t allocations{}, live{}, remaining = no_failure;
    unsigned line{};
    const char* file = "";
    CState() {
        ++initializations;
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
    return state().allocations;
}
std::size_t outstanding() {
    return state().live;
}
bool owns(const void* p) {
    auto address = reinterpret_cast<std::uintptr_t>(p);
    for (auto& r : state().records)
        if (r.p) {
            auto base = reinterpret_cast<std::uintptr_t>(r.p);
            if (address >= base && address - base < r.bytes)
                return true;
        }
    return false;
}
std::size_t initialization_count() {
    return initializations;
}
void fail() {
    state().remaining = 0;
}
void fail_after(std::size_t n) {
    state().remaining = n;
}
void cancel_failure() {
    state().remaining = no_failure;
}
unsigned line() {
    return state().line;
}
const char* file() {
    return state().file;
}
} // namespace probe
namespace lo6rs::memory {
void* allocate(std::size_t bytes, std::size_t alignment, std::source_location location) {
    auto& s = state();
    if (s.remaining != no_failure) {
        if (!s.remaining) {
            s.remaining = no_failure;
            throw std::bad_alloc();
        }
        --s.remaining;
    }
    auto p = default_allocate(bytes, alignment);
    for (auto& r : s.records)
        if (!r.p) {
            r = {p, bytes, alignment};
            ++s.allocations;
            ++s.live;
            s.line = location.line();
            s.file = location.file_name();
            return p;
        }
    std::abort();
}
void deallocate(void* p, std::size_t bytes, std::size_t alignment) noexcept {
    if (!p)
        return;
    auto& s = state();
    for (auto& r : s.records)
        if (r.p == p) {
            if (r.bytes != bytes || r.alignment != alignment) {
                std::fprintf(stderr,
                             "provider deallocation mismatch: expected %zu/%zu, got %zu/%zu\n",
                             r.bytes, r.alignment, bytes, alignment);
                std::fflush(stderr);
                std::abort();
            }
            r = {};
            --s.live;
            default_deallocate(p, bytes, alignment);
            return;
        }
    std::fprintf(stderr, "provider deallocation: unknown pointer %p\n", p);
    std::fflush(stderr);
    std::abort();
}
} // namespace lo6rs::memory
