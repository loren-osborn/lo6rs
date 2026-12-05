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
struct CGenome : CObject {
    std::map<std::string, Alleles> m_loci{{"thrift", {0, 0}}};
    Preferences m_preferences;
    CGenome() = default;
    CGenome(const CGenome&) = default;
    CGenome& operator=(const CGenome& other) {
        if (this != &other) {
            // Copy construction retains resource indices; assignment of the
            // nested vector elements is deliberately unavailable.
            auto next_loci = other.m_loci;
            auto next_preferences = other.m_preferences;
            CObject::operator=(other);
            m_loci.swap(next_loci);
            m_preferences.swap(next_preferences);
        }
        return *this;
    }
    LO6RS_DECLARE_CLASS(CGenome, CObject);
};
struct CGeneticCreature : CCreature {
    CGenome m_genome;
    void express_genome() {
        const auto& alleles = m_genome.m_loci.at("thrift");
        const int sum = alleles[0] + alleles[1];
        m_thrift = (sum > 0) - (sum < 0);
    }
    LO6RS_DECLARE_CLASS(CGeneticCreature, CCreature);
};
} // namespace alife
