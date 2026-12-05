/** @file
 * @brief Nested genomes, branches and resource retention.
 */
#include "tests/contract_support.hpp"

namespace alife {
// Independent branches exercise nested reflected values, retention and history.
void test_genome_branches() {
    const auto grazer = living_types().findCanonicalId("grazer");
    const auto scout = living_types().findCanonicalId("scout");
    const auto grazer_count = living_types().count(grazer);
    const auto scout_count = living_types().count(scout);
    {
        auto game = genome_demo();
        auto parent = std::dynamic_pointer_cast<CGeneticCreature>(game->m_creatures.front());
        require(parent && parent->m_genome.m_loci.at("thrift") == Alleles{0, 0},
                "missing founder genome");
        {
            const auto retained = living_types().count(scout);
            const auto old_retained = living_types().count(grazer);
            CGenome destination;
            destination.m_preferences["old"].emplace_back(grazer);
            destination = parent->m_genome;
            require(destination.m_loci == parent->m_genome.m_loci &&
                        !destination.m_preferences.contains("old") &&
                        destination.m_preferences.at("affinity").front().index() == scout &&
                        living_types().count(scout) == retained + 1 &&
                        living_types().count(grazer) == old_retained,
                    "genome copy assignment failed to replace retained resources");
            const auto& same = destination;
            destination = same;
            require(living_types().count(scout) == retained + 1,
                    "genome self-assignment leaked retention");
        }
        const auto initial = encode(*game, format<CBinary>(), false, true);
        for (auto f : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
            std::istringstream in(encode(*game, *f, false));
            auto branch = decode<CGame>(in, *f, false);
            auto founder = std::dynamic_pointer_cast<CGeneticCreature>(branch->m_creatures.front());
            require(founder && founder.get() != parent.get(), "branch lost native class");
            require(founder->m_genome.m_loci == parent->m_genome.m_loci &&
                        founder->m_genome.m_preferences.at("affinity").front().index() == scout,
                    "nested genome values lost");
            {
                editor::CSession edit;
                edit.select(*founder);
                edit.follow("genome");
                edit.setMapEntry("loci", std::string("thrift"), Alleles{1, 1});
                require(founder->m_genome.m_loci.at("thrift") == Alleles{1, 1}, "nested editor failed");
                bool rejected = false;
                try {
                    edit.setMapEntry("loci", std::string("thrift"), Alleles{2, 1});
                } catch (const std::exception&) {
                    rejected = true;
                }
                require(rejected && founder->m_genome.m_loci.at("thrift") == Alleles{1, 1},
                        "invalid allele changed genome");
                require(edit.undo() && founder->m_genome.m_loci == parent->m_genome.m_loci,
                        "nested genome undo failed");
                edit.eraseMapEntry("preferences", std::string("affinity"));
                require(founder->m_genome.m_preferences.empty() && edit.undo() &&
                            founder->m_genome.m_preferences.at("affinity").front().index() == scout,
                        "nested resource map undo failed");
            }
            branch->m_pLevel->m_mutationRate = 0;
            advance(*branch, 1);
            require(branch->m_creatures.size() == 2, "genetic founder failed to reproduce");
            auto child = std::dynamic_pointer_cast<CGeneticCreature>(branch->m_creatures.back());
            require(child && child->m_genome.m_loci == founder->m_genome.m_loci &&
                        child->m_genome.m_preferences.at("affinity").front().index() == scout,
                    "offspring lost inherited genome");
            child->m_genome.m_loci.at("thrift")[0] = 1;
            require(founder->m_genome.m_loci.at("thrift") == Alleles{0, 0},
                    "child aliases parent genome");
            require(encode(*game, format<CBinary>(), false, true) == initial,
                    "branch mutation changed original world");
            for (auto next_format : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
                std::istringstream next(encode(*branch, *next_format, false));
                auto restored = decode<CGame>(next, *next_format, false);
                auto restored_child =
                    std::dynamic_pointer_cast<CGeneticCreature>(restored->m_creatures.back());
                require(restored_child && restored_child->m_genome.m_loci.at("thrift") == Alleles{1, 0},
                        "edited genotype failed cross-format reconstruction");
                advance(*restored, 4);
                std::istringstream control_input(encode(*branch, format<CBinary>(), false));
                auto control = decode<CGame>(control_input, format<CBinary>(), false);
                advance(*control, 4);
                require(encode(*restored, format<CBinary>(), false, true) ==
                            encode(*control, format<CBinary>(), false, true),
                        "genome replay diverged");
            }
        }
    }
    require(living_types().count(grazer) == grazer_count &&
                living_types().count(scout) == scout_count,
            "genome branches leaked prototype retention");
    std::cout << "ALife genome branches PASS\n";
}
} // namespace alife
