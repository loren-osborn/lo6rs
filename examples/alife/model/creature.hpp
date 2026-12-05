/** @file
 * @brief Creature hierarchy, semantic packed status and ecological traits.
 */
#pragma once
#include "terrain.hpp"
#include <lo6rs/bitfield.hpp>
#include <array>
#include <map>
#include <optional>

namespace alife {
enum class Behavior : unsigned { normal = 1, rest = 2, wander = 3 };
inline constexpr unsigned enabled_bit = 0, behavior_bit = 1, modifier_bit = 3, drive_bit = 6;
TypedType<std::uint16_t> creature_status_type();
struct Creature : CObject {
    int id = 0, x = 0, y = 0, energy = 20, age = 0;
    int thrift = 0; // Heritable trait: lowers metabolism by one when positive.
    LivingRef living_type;
    // Intentions refer to existing world objects; collections own them.
    std::weak_ptr<Creature> creature_target;
    std::weak_ptr<Food> food_target;
    std::uint16_t status =
        lo6rs::memory::any_cast<std::uint16_t>(creature_status_type()->default_value());
    Creature() = default;
    Creature(const Creature&) = default;
    Creature& operator=(const Creature& other) {
        if (this != &other) {
            set_type(other.living_type.index());
            CObject::operator=(other);
            id = other.id;
            x = other.x;
            y = other.y;
            energy = other.energy;
            age = other.age;
            thrift = other.thrift;
            creature_target = other.creature_target;
            food_target = other.food_target;
            status = other.status;
        }
        return *this;
    }
    virtual bool permits_movement() const {
        return true;
    }
    bool movement_enabled() const {
        return (status >> enabled_bit) & 1;
    }
    Behavior behavior() const {
        return static_cast<Behavior>((status >> behavior_bit) & 3);
    }
    int modifier() const {
        int v = (status >> modifier_bit) & 7;
        return v >= 4 ? v - 8 : v;
    }
    int drive() const {
        return (status >> drive_bit) & 3;
    }
    int heal(int amount) {
        energy = std::min(100, energy + amount);
        return energy;
    }
    void set_type(int index) {
        LO6RS_SET_RESOURCE(living_type, index);
    }
    char glyph() const {
        return living_type->predator                                              ? 'H'
               : living_type.index() == living_types().find_canonical_id("scout") ? 's'
                                                                                  : 'g';
    }
    LO6RS_DECLARE_CLASS(Creature, CObject);
};
// Opt-in native subtype: social connections observe, never own, world members.
struct CooperativeCreature : Creature {
    std::map<int, std::weak_ptr<Creature>> allies;
    int reserve = 12;
    LO6RS_DECLARE_CLASS(CooperativeCreature, Creature);
};
inline constexpr unsigned color_bit = 0, waypoint_bit = 1, companion_bit = 2;
TypedType<std::uint8_t> ecology_senses_type();
struct EcologicalCreature : Creature {
    CRgba8 color;
    CRgba8 preferred_color;
    std::optional<CPoint2<int>> waypoint;
    // Borrowed alias, deliberately not a weak_ptr: the owning Game validates
    // membership before detaching the ObjectGraph, and clears it before removal.
    Creature* companion = nullptr;
    std::uint8_t senses =
        lo6rs::memory::any_cast<std::uint8_t>(ecology_senses_type()->default_value());
    bool senses_enabled(unsigned bit) const {
        return (senses >> bit) & 1;
    }
    LO6RS_DECLARE_CLASS(EcologicalCreature, Creature);
};
// Positive response follows scent; negative response avoids it.
struct EvolvingTrailCreature : EcologicalCreature {
    int trail_response = 0; // -3..3
    int emission = 1;       // 0..3, grazers only deposit
    LO6RS_DECLARE_CLASS(EvolvingTrailCreature, EcologicalCreature);
};
// Facultative reproduction lets a lone mutant retain a viable clonal lineage.
// Mating types are symmetric, not biological sexes.
enum class ReproductionMode { clonal, facultative, sexual };
enum class MatingType { a, b };
using MatingAlleles = std::array<int, 2>;
struct ReproductiveCreature : EvolvingTrailCreature {
    ReproductionMode reproduction_mode = ReproductionMode::clonal;
    MatingType mating_type = MatingType::a;
    MatingAlleles mating_emission{2, 2}, mating_response{2, 2};
    int cooldown = 0;
    std::array<int, 2> parent_ids{};
    std::array<std::weak_ptr<Creature>, 2> parents;
    LO6RS_DECLARE_CLASS(ReproductiveCreature, EvolvingTrailCreature);
};
} // namespace alife

// Creature is now a native base as well as a runtime-defined base.
#define ALIFE_CREATURE_METHODS(X)                                                                  \
    X(                                                                                             \
        required, bool, permits_movement, "permits_movement", (), const, (), "Permits movement",   \
        { throw std::logic_error("unresolved creature cannot simulate movement"); },               \
        ::lo6rs::boolean_type())
LO6RS_DECLARE_INHERITABLE_METHODS(alife::Creature, ALIFE_CREATURE_METHODS)
#undef ALIFE_CREATURE_METHODS
