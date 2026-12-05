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
    for (int y = 0; y < level.height; ++y)
        for (int x = 0; x < level.width; ++x) {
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
    diffuse_image(game.trails, game.kernel, game.decay, level);
}
int trail_bias(const CTrailGame& game, const CCreature& creature, int from, int to) {
    const auto& bytes = game.trails.m_pixels.m_bytes;
    const int gain = static_cast<int>(game.sensitivity * 16.0);
    const auto policy = hunter(creature) ? TrailPolicy::FOLLOW : game.policy;
    const int bias = (int(bytes[to]) - int(bytes[from])) * gain / 16;
    // Acquired preferences are intentional instance properties in the
    // opt-in dynamic title mode, not part of the class or the inherited genome.
    for (const auto& entry : creature.dynamicProperties())
        if (entry.m_key == "Trail response" && entry.m_tag == "trail-response")
            return bias * entry.m_value.get<int>();
    if (auto evolving = dynamic_cast<const CEvolvingTrailCreature*>(&creature))
        return bias * evolving->trail_response / 3;
    if (policy == TrailPolicy::IGNORE)
        return 0;
    return policy == TrailPolicy::AVOID ? -bias : bias;
}
void record_trails(CTrailGame& game, const CLevel& level) {
    auto& bytes = game.trails.m_pixels.m_bytes;
    for (const auto& c : game.creatures)
        if (!hunter(*c)) {
            auto& v = bytes[cell(level, c->x, c->y)];
            auto evolving = dynamic_cast<const CEvolvingTrailCreature*>(c.get());
            const int deposit = evolving ? game.deposit * evolving->emission / 3 : game.deposit;
            v = static_cast<std::uint8_t>(std::min(255, int(v) + deposit));
        }
    auto& history = game.history.m_bytes;
    if (history.size() == 256)
        history.erase(history.begin());
    history.push_back(*std::max_element(bytes.begin(), bytes.end()));
}
// Strong sensory processing and secretion have energetic costs.
int trail_cost(const CCreature& creature) {
    auto evolving = dynamic_cast<const CEvolvingTrailCreature*>(&creature);
    if (!evolving)
        return 0;
    return (std::abs(evolving->trail_response) == 3) +
           (!hunter(creature) && evolving->emission == 3);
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
        for (const auto& field : game.mating_fields)
            sum += int(field.m_pixels.m_bytes[to]) - int(field.m_pixels.m_bytes[from]);
        return sum / 8; // predators eavesdrop on both mating channels
    }
    const auto* individual = dynamic_cast<const CReproductiveCreature*>(&c);
    if (!individual || !mating_ready(*individual))
        return 0;
    const auto& bytes = game.mating_fields[1 - mating_index(individual->mating_type)].m_pixels.m_bytes;
    return (int(bytes[to]) - int(bytes[from])) * expression(individual->mating_response) / 8;
}
void record_mating_fields(CReproductiveGame& game, const CLevel& level) {
    for (const auto& c : game.creatures) {
        auto individual = dynamic_cast<const CReproductiveCreature*>(c.get());
        if (!individual || !mating_ready(*individual))
            continue;
        auto& v = game.mating_fields[mating_index(individual->mating_type)]
                      .m_pixels.m_bytes[cell(level, c->x, c->y)];
        v = static_cast<std::uint8_t>(
            std::min(255, int(v) + 32 * expression(individual->mating_emission)));
    }
}
} // namespace alife
