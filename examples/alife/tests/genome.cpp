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
        auto game_ptr = genome_demo();
        auto parent_ptr =
            std::dynamic_pointer_cast<CGeneticCreature>(game_ptr->m_creatures.front());
        require(parent_ptr && parent_ptr->m_genome.m_loci.at("thrift") == Alleles{0, 0},
                "missing founder genome");
        {
            const auto retained = living_types().count(scout);
            const auto old_retained = living_types().count(grazer);
            CGenome destination;
            destination.m_preferences["old"].emplace_back(grazer);
            destination = parent_ptr->m_genome;
            require(destination.m_loci == parent_ptr->m_genome.m_loci &&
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
        const auto initial = encode(*game_ptr, format<CBinary>(), false, true);
        for (auto f_ptr : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
            std::istringstream in(encode(*game_ptr, *f_ptr, false));
            auto branch_ptr = decode<CGame>(in, *f_ptr, false);
            auto founder_ptr =
                std::dynamic_pointer_cast<CGeneticCreature>(branch_ptr->m_creatures.front());
            require(founder_ptr && founder_ptr.get() != parent_ptr.get(),
                    "branch lost native class");
            require(founder_ptr->m_genome.m_loci == parent_ptr->m_genome.m_loci &&
                        founder_ptr->m_genome.m_preferences.at("affinity").front().index() == scout,
                    "nested genome values lost");
            {
                editor::CSession edit;
                edit.select(*founder_ptr);
                edit.follow("genome");
                edit.setMapEntry("loci", std::string("thrift"), Alleles{1, 1});
                require(founder_ptr->m_genome.m_loci.at("thrift") == Alleles{1, 1},
                        "nested editor failed");
                bool rejected_bool = false;
                try {
                    edit.setMapEntry("loci", std::string("thrift"), Alleles{2, 1});
                } catch (const std::exception&) {
                    rejected_bool = true;
                }
                require(rejected_bool && founder_ptr->m_genome.m_loci.at("thrift") == Alleles{1, 1},
                        "invalid allele changed genome");
                require(edit.undo() && founder_ptr->m_genome.m_loci == parent_ptr->m_genome.m_loci,
                        "nested genome undo failed");
                edit.eraseMapEntry("preferences", std::string("affinity"));
                require(founder_ptr->m_genome.m_preferences.empty() && edit.undo() &&
                            founder_ptr->m_genome.m_preferences.at("affinity").front().index() ==
                                scout,
                        "nested resource map undo failed");
            }
            branch_ptr->m_pLevel->m_mutationRate = 0;
            advance(*branch_ptr, 1);
            require(branch_ptr->m_creatures.size() == 2, "genetic founder failed to reproduce");
            auto child_ptr =
                std::dynamic_pointer_cast<CGeneticCreature>(branch_ptr->m_creatures.back());
            require(child_ptr && child_ptr->m_genome.m_loci == founder_ptr->m_genome.m_loci &&
                        child_ptr->m_genome.m_preferences.at("affinity").front().index() == scout,
                    "offspring lost inherited genome");
            child_ptr->m_genome.m_loci.at("thrift")[0] = 1;
            require(founder_ptr->m_genome.m_loci.at("thrift") == Alleles{0, 0},
                    "child aliases parent genome");
            require(encode(*game_ptr, format<CBinary>(), false, true) == initial,
                    "branch mutation changed original world");
            for (auto next_format_ptr : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
                std::istringstream next(encode(*branch_ptr, *next_format_ptr, false));
                auto restored_ptr = decode<CGame>(next, *next_format_ptr, false);
                auto restored_child_ptr =
                    std::dynamic_pointer_cast<CGeneticCreature>(restored_ptr->m_creatures.back());
                require(restored_child_ptr &&
                            restored_child_ptr->m_genome.m_loci.at("thrift") == Alleles{1, 0},
                        "edited genotype failed cross-format reconstruction");
                advance(*restored_ptr, 4);
                std::istringstream control_input(encode(*branch_ptr, format<CBinary>(), false));
                auto control_ptr = decode<CGame>(control_input, format<CBinary>(), false);
                advance(*control_ptr, 4);
                require(encode(*restored_ptr, format<CBinary>(), false, true) ==
                            encode(*control_ptr, format<CBinary>(), false, true),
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
