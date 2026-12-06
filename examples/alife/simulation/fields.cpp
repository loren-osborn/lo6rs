/** @file
 * @brief Pheromone diffusion, response, deposition and metabolic cost.
 */
#include "simulation/rules.hpp"

namespace alife {
// Integer convolution with edge renormalization; no floating point feedback
// in the field evolution. The palette is visual, not a concentration scale.
void diffuse_image(CImage& image, const DiffusionKernel& kernel, int decay, const CLevel& level) {
    auto& bytes = image.m_pixels.m_bytes;
    auto next = bytes;
    for (int y = 0; y < level.m_height; ++y)
        for (int x = 0; x < level.m_width; ++x) {
            int sum = 0, weight = 0;
            for (int ky = 0; ky < 3; ++ky)
                for (int kx = 0; kx < 3; ++kx) {
                    const int nx = x + kx - 1, ny = y + ky - 1;
                    if (!inside(level, nx, ny))
                        continue;
                    const int w = kernel[ky][kx];
                    sum += w * bytes[cell(level, nx, ny)];
                    weight += w;
                }
            const int p = cell(level, x, y);
            next[p] = static_cast<std::uint8_t>(
                std::max(0, (weight ? sum / weight : int(bytes[p])) - decay));
        }
    bytes.swap(next);
}
void diffuse(CTrailGame& game, const CLevel& level) {
    diffuse_image(game.m_trails, game.m_kernel, game.m_decay, level);
}
int trail_bias(const CTrailGame& game, const CCreature& creature, int from, int to) {
    const auto& bytes = game.m_trails.m_pixels.m_bytes;
    const int gain = static_cast<int>(game.m_sensitivity * 16.0);
    const auto policy = hunter(creature) ? TrailPolicy::FOLLOW : game.m_policy;
    const int bias = (int(bytes[to]) - int(bytes[from])) * gain / 16;
    // Acquired preferences are intentional instance properties in the
    // opt-in dynamic title mode, not part of the class or the inherited genome.
    for (const auto& entry : creature.dynamicProperties())
        if (entry.m_key == "Trail response" && entry.m_tag == "trail-response")
            return bias * entry.m_value.get<int>();
    if (auto evolving_ptr = dynamic_cast<const CEvolvingTrailCreature*>(&creature))
        return bias * evolving_ptr->m_trailResponse / 3;
    if (policy == TrailPolicy::IGNORE)
        return 0;
    return policy == TrailPolicy::AVOID ? -bias : bias;
}
void record_trails(CTrailGame& game, const CLevel& level) {
    auto& bytes = game.m_trails.m_pixels.m_bytes;
    for (const auto& c : game.m_creatures)
        if (!hunter(*c)) {
            auto& v = bytes[cell(level, c->m_x, c->m_y)];
            auto evolving_ptr = dynamic_cast<const CEvolvingTrailCreature*>(c.get());
            const int deposit =
                evolving_ptr ? game.m_deposit * evolving_ptr->m_emission / 3 : game.m_deposit;
            v = static_cast<std::uint8_t>(std::min(255, int(v) + deposit));
        }
    auto& history = game.m_history.m_bytes;
    if (history.size() == 256)
        history.erase(history.begin());
    history.push_back(*std::max_element(bytes.begin(), bytes.end()));
}
// Strong sensory processing and secretion have energetic costs.
int trail_cost(const CCreature& creature) {
    auto evolving_ptr = dynamic_cast<const CEvolvingTrailCreature*>(&creature);
    if (!evolving_ptr)
        return 0;
    return (std::abs(evolving_ptr->m_trailResponse) == 3) +
           (!hunter(creature) && evolving_ptr->m_emission == 3);
}
// Reflect a one-step mutation at its boundary so it always changes the trait.
int mutate_trail_trait(int value, int low, int high, std::uint32_t& rng) {
    int next = value + (random(rng, 2) ? 1 : -1);
    if (next < low || next > high)
        next = 2 * value - next;
    return next;
}
int mating_bias(const CReproductiveGame& game, const CCreature& c, int from, int to) {
    if (hunter(c)) {
        int sum = 0;
        for (const auto& field : game.m_matingFields)
            sum += int(field.m_pixels.m_bytes[to]) - int(field.m_pixels.m_bytes[from]);
        return sum / 8; // predators eavesdrop on both mating channels
    }
    const auto* individual_ptr = dynamic_cast<const CReproductiveCreature*>(&c);
    if (!individual_ptr || !mating_ready(*individual_ptr))
        return 0;
    const auto& bytes =
        game.m_matingFields[1 - mating_index(individual_ptr->m_matingType)].m_pixels.m_bytes;
    return (int(bytes[to]) - int(bytes[from])) * expression(individual_ptr->m_matingResponse) / 8;
}
void record_mating_fields(CReproductiveGame& game, const CLevel& level) {
    for (const auto& c : game.m_creatures) {
        auto individual_ptr = dynamic_cast<const CReproductiveCreature*>(c.get());
        if (!individual_ptr || !mating_ready(*individual_ptr))
            continue;
        auto& v = game.m_matingFields[mating_index(individual_ptr->m_matingType)]
                      .m_pixels.m_bytes[cell(level, c->m_x, c->m_y)];
        v = static_cast<std::uint8_t>(
            std::min(255, int(v) + 32 * expression(individual_ptr->m_matingEmission)));
    }
}
} // namespace alife
