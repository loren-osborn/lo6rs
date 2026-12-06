/** @file
 * @brief Validate non-owning references while the reconstructed population is alive.
 */
#include "world.hpp"

namespace alife {
// Called while ObjectGraph still owns all reconstructed nodes. Raw edges must
// not be the sole reason a creature survives reconstruction.
void validate_companions(const CGame& game) {
    for (const auto& member : game.m_creatures) {
        if (auto reproductive_ptr = dynamic_cast<const CReproductiveCreature*>(member.get())) {
            const auto& ids = reproductive_ptr->m_parentIds;
            if (ids[0] < 0 || ids[1] < 0 || ids[0] >= member->m_id || ids[1] >= member->m_id ||
                (ids[1] != 0 && (ids[0] == 0 || ids[0] == ids[1])))
                throw std::runtime_error("invalid historical parent IDs");
            for (std::size_t i = 0; i < ids.size(); ++i)
                if (auto parent_ptr = reproductive_ptr->m_parents[i].lock();
                    parent_ptr && (parent_ptr->m_id != ids[i] ||
                                   std::find(game.m_creatures.begin(), game.m_creatures.end(),
                                             parent_ptr) == game.m_creatures.end()))
                    throw std::runtime_error(
                        "parent must belong to the same world and match its ID");
        }
        auto ecological_ptr = dynamic_cast<const CEcologicalCreature*>(member.get());
        if (!ecological_ptr || !ecological_ptr->m_pCompanion)
            continue;
        const auto target_ptr = ecological_ptr->m_pCompanion;
        if (target_ptr == member.get() ||
            std::none_of(game.m_creatures.begin(), game.m_creatures.end(),
                         [&](const auto& other) { return other.get() == target_ptr; }))
            throw std::runtime_error("companion must belong to the same world");
    }
}
} // namespace alife
