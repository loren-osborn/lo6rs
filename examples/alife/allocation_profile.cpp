#include "allocation_profile.hpp"
#include <lo6rs/memory.hpp>
#include <atomic>

namespace {
// Constant initialization and trivial teardown allow use by static registries.
constinit std::atomic<std::uint64_t> allocations{0}, deallocations{0};
constinit std::atomic<std::uint64_t> allocated_bytes{0}, freed_bytes{0};
constinit std::atomic<std::uint64_t> live_bytes{0}, peak_bytes{0};
} // namespace
namespace lo6rs::memory {
void* allocate(std::size_t bytes, std::size_t alignment, std::source_location) {
    auto* p = default_allocate(bytes, alignment); // failed requests are not counted
    allocations.fetch_add(1, std::memory_order_relaxed);
    allocated_bytes.fetch_add(bytes, std::memory_order_relaxed);
    const auto live = live_bytes.fetch_add(bytes, std::memory_order_relaxed) + bytes;
    auto peak = peak_bytes.load(std::memory_order_relaxed);
    while (peak < live &&
           !peak_bytes.compare_exchange_weak(peak, live, std::memory_order_relaxed)) {
    }
    return p;
}
void deallocate(void* p, std::size_t bytes, std::size_t alignment) noexcept {
    if (!p)
        return;
    deallocations.fetch_add(1, std::memory_order_relaxed);
    freed_bytes.fetch_add(bytes, std::memory_order_relaxed);
    live_bytes.fetch_sub(bytes, std::memory_order_relaxed);
    default_deallocate(p, bytes, alignment);
}
} // namespace lo6rs::memory
namespace alife::allocation_profile {
CSnapshot snapshot() noexcept {
    return {allocations.load(std::memory_order_relaxed),
            deallocations.load(std::memory_order_relaxed),
            allocated_bytes.load(std::memory_order_relaxed),
            freed_bytes.load(std::memory_order_relaxed),
            live_bytes.load(std::memory_order_relaxed),
            peak_bytes.load(std::memory_order_relaxed)};
}
void write(std::ostream& out, const CSnapshot& s) {
    out << "ALife provider allocations=" << s.m_allocations << " deallocations=" << s.m_deallocations
        << " allocated_bytes=" << s.m_allocatedBytes << " freed_bytes=" << s.m_freedBytes
        << " live_bytes=" << s.m_liveBytes << " peak_bytes=" << s.m_peakBytes << '\n';
}
} // namespace alife::allocation_profile
