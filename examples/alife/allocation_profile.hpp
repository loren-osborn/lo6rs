#pragma once
#include <cstdint>
#include <ostream>

namespace alife::allocation_profile {
struct CSnapshot {
    std::uint64_t allocations, deallocations, allocated_bytes, freed_bytes, live_bytes, peak_bytes;
};
// Process-wide provider counters. Take snapshots at quiescent points; these
// counters are not a coherent transaction during concurrent allocation.
CSnapshot snapshot() noexcept;
void write(std::ostream&, const CSnapshot&);
} // namespace alife::allocation_profile
