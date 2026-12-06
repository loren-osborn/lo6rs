#include "allocation_profile.hpp"
#include <lo6rs/memory.hpp>
#include <atomic>

namespace {
// Constant initialization and trivial teardown allow use by static registries.
constinit std::atomic<std::uint64_t> g_allocations{0}, g_deallocations{0};
constinit std::atomic<std::uint64_t> g_allocatedBytes{0}, g_freedBytes{0};
constinit std::atomic<std::uint64_t> g_liveBytes{0}, g_peakBytes{0};
} // namespace
namespace lo6rs::memory {
void* allocate(std::size_t bytes, std::size_t alignment, std::source_location) {
    auto* p_ptr = default_allocate(bytes, alignment); // failed requests are not counted
    g_allocations.fetch_add(1, std::memory_order_relaxed);
    g_allocatedBytes.fetch_add(bytes, std::memory_order_relaxed);
    const auto live = g_liveBytes.fetch_add(bytes, std::memory_order_relaxed) + bytes;
    auto peak = g_peakBytes.load(std::memory_order_relaxed);
    while (peak < live &&
           !g_peakBytes.compare_exchange_weak(peak, live, std::memory_order_relaxed)) {
    }
    return p_ptr;
}
void deallocate(void* p_ptr, std::size_t bytes, std::size_t alignment) noexcept {
    if (!p_ptr)
        return;
    g_deallocations.fetch_add(1, std::memory_order_relaxed);
    g_freedBytes.fetch_add(bytes, std::memory_order_relaxed);
    g_liveBytes.fetch_sub(bytes, std::memory_order_relaxed);
    default_deallocate(p_ptr, bytes, alignment);
}
} // namespace lo6rs::memory
namespace alife::allocation_profile {
CSnapshot snapshot() noexcept {
    return {g_allocations.load(std::memory_order_relaxed),
            g_deallocations.load(std::memory_order_relaxed),
            g_allocatedBytes.load(std::memory_order_relaxed),
            g_freedBytes.load(std::memory_order_relaxed),
            g_liveBytes.load(std::memory_order_relaxed),
            g_peakBytes.load(std::memory_order_relaxed)};
}
void write(std::ostream& out, const CSnapshot& s) {
    out << "ALife provider allocations=" << s.m_allocations
        << " deallocations=" << s.m_deallocations << " allocated_bytes=" << s.m_allocatedBytes
        << " freed_bytes=" << s.m_freedBytes << " live_bytes=" << s.m_liveBytes
        << " peak_bytes=" << s.m_peakBytes << '\n';
}
} // namespace alife::allocation_profile
