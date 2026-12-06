/** @file
 * @brief Acquired preference and sensing acceptance.
 */
#include "tests/contract_support.hpp"

namespace alife {
void test_learned_trails() {
    configure_dynamic_properties({{"trail-response", integer_type<int>(-2, 2)}});
    auto game_ptr = trail_demo();
    auto& founder = *game_ptr->m_creatures.front();
    founder.addDynamicProperty("Trail response", "trail-response", 0);
    founder.m_status &= static_cast<std::uint16_t>(~(1u << ENABLED_BIT));
    founder.m_energy = 40; // fertile stationary founder can reproduce
    const auto original = encode(*game_ptr, format<CBinary>(), false, true);
    for (auto f_ptr : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
        std::istringstream input(encode(*game_ptr, *f_ptr, false));
        auto branch_ptr = decode<CTrailGame>(input, *f_ptr, false);
        auto& learner = *branch_ptr->m_creatures.front();
        require(!learner.genericData() &&
                    learner.dynamicProperty("Trail response").m_value.get<int>() == 0,
                "dynamic learned trait reconstructed as unknown data");
        const int p = cell(*branch_ptr->m_pLevel, learner.m_x, learner.m_y);
        const int q = p + 1;
        branch_ptr->m_trails.m_pixels.m_bytes[q] = 80;
        {
            editor::CSession edit;
            edit.select(learner);
            edit.edit("Trail response", -2);
            require(trail_bias(*branch_ptr, learner, p, q) == -80, "learned avoidance ignored");
            edit.reset("Trail response");
            require(trail_bias(*branch_ptr, learner, p, q) == 0 && edit.undo() &&
                        trail_bias(*branch_ptr, learner, p, q) == -80,
                    "learned trait reset/undo failed");
            require(edit.undo() && trail_bias(*branch_ptr, learner, p, q) == 0,
                    "learned trait undo failed");
            bool rejected_bool = false;
            try {
                edit.edit("Trail response", 3);
            } catch (const std::exception&) {
                rejected_bool = true;
            }
            require(rejected_bool &&
                        learner.dynamicProperty("Trail response").m_value.get<int>() == 0,
                    "invalid learned response accepted");
        }
        alife::advance(*branch_ptr, 1);
        require(learner.dynamicProperty("Trail response").m_value.get<int>() == 1,
                "fertile habitat did not teach the creature");
        require(branch_ptr->m_creatures.size() > game_ptr->m_creatures.size() &&
                    branch_ptr->m_creatures.back()->dynamicProperties().empty(),
                "acquired preference unexpectedly inherited");
        std::istringstream checkpoint(encode(*branch_ptr, *f_ptr, false));
        auto resumed_ptr = decode<CTrailGame>(checkpoint, *f_ptr, false);
        alife::advance(*branch_ptr, 10);
        alife::advance(*resumed_ptr, 10);
        require(encode(*branch_ptr, format<CBinary>(), false, true) ==
                    encode(*resumed_ptr, format<CBinary>(), false, true),
                "learned behavior replay diverged");
    }
    require(encode(*game_ptr, format<CBinary>(), false, true) == original,
            "learning changed founder checkpoint");
    std::cout << "ALife dynamic learned trails PASS\n";
}

} // namespace alife
