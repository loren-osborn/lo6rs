/** @file
 * @brief Creature hierarchy, semantic packed status and ecological traits.
 */
#pragma once
#include "terrain.hpp"
#include <lo6rs/color.hpp>
#include <lo6rs/point.hpp>
#include <lo6rs/bitfield.hpp>
#include <array>
#include <map>
#include <optional>

namespace alife {
enum class Behavior : unsigned { NORMAL = 1, REST = 2, WANDER = 3 };
inline constexpr unsigned ENABLED_BIT = 0, BEHAVIOR_BIT = 1, MODIFIER_BIT = 3, DRIVE_BIT = 6;
TypedType<std::uint16_t> creature_status_type();
struct CCreature : CObject {
    int m_id = 0, m_x = 0, m_y = 0, m_energy = 20, m_age = 0;
    int m_thrift = 0; // Heritable trait: lowers metabolism by one when positive.
    LivingRef m_livingType;
    // Intentions refer to existing world objects; collections own them.
    std::weak_ptr<CCreature> m_pCreatureTarget;
    std::weak_ptr<CFood> m_pFoodTarget;
    std::uint16_t m_status =
        lo6rs::memory::any_cast<std::uint16_t>(creature_status_type()->defaultValue());
    CCreature() = default;
    CCreature(const CCreature&) = default;
    CCreature& operator=(const CCreature& other) {
        if (this != &other) {
            setType(other.m_livingType.index());
            CObject::operator=(other);
            m_id = other.m_id;
            m_x = other.m_x;
            m_y = other.m_y;
            m_energy = other.m_energy;
            m_age = other.m_age;
            m_thrift = other.m_thrift;
            m_pCreatureTarget = other.m_pCreatureTarget;
            m_pFoodTarget = other.m_pFoodTarget;
            m_status = other.m_status;
        }
        return *this;
    }
    virtual bool permitsMovement() const {
        return true;
    }
    bool movementEnabled() const {
        return (m_status >> ENABLED_BIT) & 1;
    }
    Behavior behavior() const {
        return static_cast<Behavior>((m_status >> BEHAVIOR_BIT) & 3);
    }
    int modifier() const {
        int v = (m_status >> MODIFIER_BIT) & 7;
        return v >= 4 ? v - 8 : v;
    }
    int drive() const {
        return (m_status >> DRIVE_BIT) & 3;
    }
    int heal(int amount) {
        m_energy = std::min(100, m_energy + amount);
        return m_energy;
    }
    void setType(int index) {
        LO6RS_SET_RESOURCE(m_livingType, index);
    }
    char glyph() const {
        return m_livingType->m_bPredator                                         ? 'H'
               : m_livingType.index() == living_types().findCanonicalId("scout") ? 's'
                                                                                 : 'g';
    }
    LO6RS_DECLARE_CLASS(CCreature, CObject);
};
// Opt-in native subtype: social connections observe, never own, world members.
struct CCooperativeCreature : CCreature {
    std::map<int, std::weak_ptr<CCreature>> m_allies;
    int m_reserve = 12;
    LO6RS_DECLARE_CLASS(CCooperativeCreature, CCreature);
};
inline constexpr unsigned COLOR_BIT = 0, WAYPOINT_BIT = 1, COMPANION_BIT = 2;
TypedType<std::uint8_t> ecology_senses_type();
struct CEcologicalCreature : CCreature {
    CColor m_color;
    CColor m_preferredColor;
    std::optional<CPoint<int>> m_waypoint;
    // Borrowed alias, deliberately not a weak_ptr: the owning Game validates
    // membership before detaching the ObjectGraph, and clears it before removal.
    CCreature* m_pCompanion = nullptr;
    std::uint8_t m_senses =
        lo6rs::memory::any_cast<std::uint8_t>(ecology_senses_type()->defaultValue());
    bool sensesEnabled(unsigned bit) const {
        return (m_senses >> bit) & 1;
    }
    LO6RS_DECLARE_CLASS(CEcologicalCreature, CCreature);
};
// Positive response follows scent; negative response avoids it.
struct CEvolvingTrailCreature : CEcologicalCreature {
    int m_trailResponse = 0; // -3..3
    int m_emission = 1;      // 0..3, grazers only deposit
    LO6RS_DECLARE_CLASS(CEvolvingTrailCreature, CEcologicalCreature);
};
// Facultative reproduction lets a lone mutant retain a viable clonal lineage.
// Mating types are symmetric, not biological sexes.
enum class ReproductionMode { CLONAL, FACULTATIVE, SEXUAL };
enum class MatingType { A, B };
using MatingAlleles = std::array<int, 2>;
struct CReproductiveCreature : CEvolvingTrailCreature {
    ReproductionMode m_reproductionMode = ReproductionMode::CLONAL;
    MatingType m_matingType = MatingType::A;
    MatingAlleles m_matingEmission{2, 2}, m_matingResponse{2, 2};
    int m_cooldown = 0;
    std::array<int, 2> m_parentIds{};
    std::array<std::weak_ptr<CCreature>, 2> m_parents;
    LO6RS_DECLARE_CLASS(CReproductiveCreature, CEvolvingTrailCreature);
};
} // namespace alife

// Creature is now a native base as well as a runtime-defined base.
#define ALIFE_CREATURE_METHODS(X)                                                                  \
    X(                                                                                             \
        required, bool, permitsMovement, "permits_movement", (), const, (), "Permits movement",    \
        { throw std::logic_error("unresolved creature cannot simulate movement"); },               \
        ::lo6rs::boolean_type())
LO6RS_DECLARE_INHERITABLE_METHODS(alife::CCreature, ALIFE_CREATURE_METHODS)
#undef ALIFE_CREATURE_METHODS
