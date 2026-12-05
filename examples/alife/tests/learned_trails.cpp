/** @file
 * @brief Acquired preference and sensing acceptance.
 */
#include "tests/contract_support.hpp"

namespace alife {
void test_learned_trails() {
    configure_dynamic_properties({{"trail-response", integer_type<int>(-2, 2)}});
    auto game = trail_demo();
    auto& founder = *game->m_creatures.front();
    founder.addDynamicProperty("Trail response", "trail-response", 0);
    founder.m_status &= static_cast<std::uint16_t>(~(1u << enabled_bit));
    founder.m_energy = 40; // fertile stationary founder can reproduce
    const auto original = encode(*game, format<CBinary>(), false, true);
    for (auto f : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
        std::istringstream input(encode(*game, *f, false));
        auto branch = decode<CTrailGame>(input, *f, false);
        auto& learner = *branch->m_creatures.front();
        require(!learner.genericData() &&
                    learner.dynamicProperty("Trail response").m_value.get<int>() == 0,
                "dynamic learned trait reconstructed as unknown data");
        const int p = cell(*branch->m_pLevel, learner.m_x, learner.m_y);
        const int q = p + 1;
        branch->m_trails.m_pixels.m_bytes[q] = 80;
        {
            editor::CSession edit;
            edit.select(learner);
            edit.edit("Trail response", -2);
            require(trail_bias(*branch, learner, p, q) == -80, "learned avoidance ignored");
            edit.reset("Trail response");
            require(trail_bias(*branch, learner, p, q) == 0 && edit.undo() &&
                        trail_bias(*branch, learner, p, q) == -80,
                    "learned trait reset/undo failed");
            require(edit.undo() && trail_bias(*branch, learner, p, q) == 0,
                    "learned trait undo failed");
            bool rejected = false;
            try {
                edit.edit("Trail response", 3);
            } catch (const std::exception&) {
                rejected = true;
            }
            require(rejected && learner.dynamicProperty("Trail response").m_value.get<int>() == 0,
                    "invalid learned response accepted");
        }
        alife::advance(*branch, 1);
        require(learner.dynamicProperty("Trail response").m_value.get<int>() == 1,
                "fertile habitat did not teach the creature");
        require(branch->m_creatures.size() > game->m_creatures.size() &&
                    branch->m_creatures.back()->dynamicProperties().empty(),
                "acquired preference unexpectedly inherited");
        std::istringstream checkpoint(encode(*branch, *f, false));
        auto resumed = decode<CTrailGame>(checkpoint, *f, false);
        alife::advance(*branch, 10);
        alife::advance(*resumed, 10);
        require(encode(*branch, format<CBinary>(), false, true) ==
                    encode(*resumed, format<CBinary>(), false, true),
                "learned behavior replay diverged");
    }
    require(encode(*game, format<CBinary>(), false, true) == original,
            "learning changed founder checkpoint");
    std::cout << "ALife dynamic learned trails PASS\n";
}

} // namespace alife
