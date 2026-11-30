/** @file
 * @brief Reproducible application random-number sequence.
 */
#include "simulation/random.hpp"
#include "support.hpp"

namespace alife {
// Explicit PRNG: no implementation-dependent standard distributions or hidden
// state. Unsigned arithmetic and modulo define the reproducible demo sequence.
int random(std::uint32_t& state, int limit) {
    require(state != 0 && limit > 0, "invalid random state or bound");
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return static_cast<int>(state % static_cast<std::uint32_t>(limit));
}
} // namespace alife
