#pragma once
#include <cstdint>
#include <ostream>

namespace alife::allocation_profile {
struct CSnapshot {
    std::uint64_t m_allocations, m_deallocations, m_allocatedBytes, m_freedBytes, m_liveBytes,
        m_peakBytes;
};
// Process-wide provider counters. Take snapshots at quiescent points; these
// counters are not a coherent transaction during concurrent allocation.
CSnapshot snapshot() noexcept;
void write(std::ostream&, const CSnapshot&);
} // namespace alife::allocation_profile
