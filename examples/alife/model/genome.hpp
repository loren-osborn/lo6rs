/** @file
 * @brief Embedded genome values and genetic creatures.
 */
#pragma once
#include "creature.hpp"

namespace alife {
// Genome is an embedded value, never a shared identity. Preferences retain
// prototype names independently of the population and of editor snapshots.
using Alleles = std::array<int, 2>;
using Preferences = std::map<std::string, std::vector<LivingRef>>;
struct Genome : CObject {
    std::map<std::string, Alleles> loci{{"thrift", {0, 0}}};
    Preferences preferences;
    Genome() = default;
    Genome(const Genome&) = default;
    Genome& operator=(const Genome& other) {
        if (this != &other) {
            // Copy construction retains resource indices; assignment of the
            // nested vector elements is deliberately unavailable.
            auto next_loci = other.loci;
            auto next_preferences = other.preferences;
            CObject::operator=(other);
            loci.swap(next_loci);
            preferences.swap(next_preferences);
        }
        return *this;
    }
    LO6RS_DECLARE_CLASS(Genome, CObject);
};
struct GeneticCreature : Creature {
    Genome genome;
    void express_genome() {
        const auto& alleles = genome.loci.at("thrift");
        const int sum = alleles[0] + alleles[1];
        thrift = (sum > 0) - (sum < 0);
    }
    LO6RS_DECLARE_CLASS(GeneticCreature, Creature);
};
} // namespace alife
