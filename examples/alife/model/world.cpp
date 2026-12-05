/** @file
 * @brief Validate non-owning references while the reconstructed population is alive.
 */
#include "world.hpp"

namespace alife {
// Called while ObjectGraph still owns all reconstructed nodes. Raw edges must
// not be the sole reason a creature survives reconstruction.
void validate_companions(const CGame& game) {
    for (const auto& member : game.creatures) {
        if (auto reproductive = dynamic_cast<const CReproductiveCreature*>(member.get())) {
            const auto& ids = reproductive->parent_ids;
            if (ids[0] < 0 || ids[1] < 0 || ids[0] >= member->id || ids[1] >= member->id ||
                (ids[1] != 0 && (ids[0] == 0 || ids[0] == ids[1])))
                throw std::runtime_error("invalid historical parent IDs");
            for (std::size_t i = 0; i < ids.size(); ++i)
                if (auto parent = reproductive->parents[i].lock();
                    parent &&
                    (parent->id != ids[i] || std::find(game.creatures.begin(), game.creatures.end(),
                                                       parent) == game.creatures.end()))
                    throw std::runtime_error(
                        "parent must belong to the same world and match its ID");
        }
        auto ecological = dynamic_cast<const CEcologicalCreature*>(member.get());
        if (!ecological || !ecological->companion)
            continue;
        const auto target = ecological->companion;
        if (target == member.get() ||
            std::none_of(game.creatures.begin(), game.creatures.end(),
                         [&](const auto& other) { return other.get() == target; }))
            throw std::runtime_error("companion must belong to the same world");
    }
}
} // namespace alife
