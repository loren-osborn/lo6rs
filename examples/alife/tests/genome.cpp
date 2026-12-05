/** @file
 * @brief Nested genomes, branches and resource retention.
 */
#include "tests/contract_support.hpp"

namespace alife {
// Independent branches exercise nested reflected values, retention and history.
void test_genome_branches() {
    const auto grazer = living_types().find_canonical_id("grazer");
    const auto scout = living_types().find_canonical_id("scout");
    const auto grazer_count = living_types().count(grazer);
    const auto scout_count = living_types().count(scout);
    {
        auto game = genome_demo();
        auto parent = std::dynamic_pointer_cast<GeneticCreature>(game->creatures.front());
        require(parent && parent->genome.loci.at("thrift") == Alleles{0, 0},
                "missing founder genome");
        {
            const auto retained = living_types().count(scout);
            const auto old_retained = living_types().count(grazer);
            Genome destination;
            destination.preferences["old"].emplace_back(grazer);
            destination = parent->genome;
            require(destination.loci == parent->genome.loci &&
                        !destination.preferences.contains("old") &&
                        destination.preferences.at("affinity").front().index() == scout &&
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
            auto branch = decode<Game>(in, *f, false);
            auto founder = std::dynamic_pointer_cast<GeneticCreature>(branch->creatures.front());
            require(founder && founder.get() != parent.get(), "branch lost native class");
            require(founder->genome.loci == parent->genome.loci &&
                        founder->genome.preferences.at("affinity").front().index() == scout,
                    "nested genome values lost");
            {
                editor::CSession edit;
                edit.select(*founder);
                edit.follow("genome");
                edit.set_map_entry("loci", std::string("thrift"), Alleles{1, 1});
                require(founder->genome.loci.at("thrift") == Alleles{1, 1}, "nested editor failed");
                bool rejected = false;
                try {
                    edit.set_map_entry("loci", std::string("thrift"), Alleles{2, 1});
                } catch (const std::exception&) {
                    rejected = true;
                }
                require(rejected && founder->genome.loci.at("thrift") == Alleles{1, 1},
                        "invalid allele changed genome");
                require(edit.undo() && founder->genome.loci == parent->genome.loci,
                        "nested genome undo failed");
                edit.erase_map_entry("preferences", std::string("affinity"));
                require(founder->genome.preferences.empty() && edit.undo() &&
                            founder->genome.preferences.at("affinity").front().index() == scout,
                        "nested resource map undo failed");
            }
            branch->level->mutation_rate = 0;
            advance(*branch, 1);
            require(branch->creatures.size() == 2, "genetic founder failed to reproduce");
            auto child = std::dynamic_pointer_cast<GeneticCreature>(branch->creatures.back());
            require(child && child->genome.loci == founder->genome.loci &&
                        child->genome.preferences.at("affinity").front().index() == scout,
                    "offspring lost inherited genome");
            child->genome.loci.at("thrift")[0] = 1;
            require(founder->genome.loci.at("thrift") == Alleles{0, 0},
                    "child aliases parent genome");
            require(encode(*game, format<CBinary>(), false, true) == initial,
                    "branch mutation changed original world");
            for (auto next_format : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
                std::istringstream next(encode(*branch, *next_format, false));
                auto restored = decode<Game>(next, *next_format, false);
                auto restored_child =
                    std::dynamic_pointer_cast<GeneticCreature>(restored->creatures.back());
                require(restored_child && restored_child->genome.loci.at("thrift") == Alleles{1, 0},
                        "edited genotype failed cross-format reconstruction");
                advance(*restored, 4);
                std::istringstream control_input(encode(*branch, format<CBinary>(), false));
                auto control = decode<Game>(control_input, format<CBinary>(), false);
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
