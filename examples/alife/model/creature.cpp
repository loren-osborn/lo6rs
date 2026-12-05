/** @file
 * @brief Shared semantic bitfield descriptors for creature defaults and reflection.
 */
#include "creature.hpp"

namespace alife {
TypedType<std::uint16_t> creature_status_type() {
    static const auto type_ptr = bitfield_type<std::uint16_t>(
        {{{"enabled", "Movement enabled"}, enabled_bit, 1, boolean_type(true)},
         {{"behavior", "Behavior"},
          behavior_bit,
          2,
          enum_type<Behavior>({{Behavior::NORMAL, {"normal", "Normal"}},
                               {Behavior::REST, {"rest", "Rest"}},
                               {Behavior::WANDER, {"wander", "Wander"}}},
                              Behavior::NORMAL)},
         {{"modifier", "Metabolic modifier"}, modifier_bit, 3, integer_type<int>(-2, 2, 0)},
         {{"drive", "Target drive"}, drive_bit, 2, integer_type<unsigned>(0, 3, 2)}});
    return type_ptr;
}
TypedType<std::uint8_t> ecology_senses_type() {
    static const auto type_ptr = bitfield_type<std::uint8_t>(
        {{{"color", "Color-sensitive hunting"}, color_bit, 1, boolean_type(true)},
         {{"waypoint", "Seek waypoint"}, waypoint_bit, 1, boolean_type(true)},
         {{"companion", "Follow companion"}, companion_bit, 1, boolean_type(true)}});
    return type_ptr;
}
} // namespace alife
