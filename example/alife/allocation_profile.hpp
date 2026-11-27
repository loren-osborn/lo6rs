#pragma once
#include <cstdint>
#include <ostream>

namespace alife::allocation_profile {
struct Snapshot {
    std::uint64_t allocations, deallocations, allocated_bytes, freed_bytes, live_bytes, peak_bytes;
};
// Process-wide provider counters. Take snapshots at quiescent points; these
// counters are not a coherent transaction during concurrent allocation.
Snapshot snapshot() noexcept;
void write(std::ostream&, const Snapshot&);
} // namespace alife::allocation_profile
