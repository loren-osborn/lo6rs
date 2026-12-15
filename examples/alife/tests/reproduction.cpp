/** @file
 * @brief Reproduction and founder-brood acceptance.
 */
#include "tests/contract_support.hpp"

namespace alife {
void test_reproduction() {
    auto pair = [](ReproductionMode mode) {
        auto g_ptr = reproductive_demo(1, mode, 0);
        g_ptr->m_creatures.resize(2);
        g_ptr->m_generation = 4;
        g_ptr->m_pLevel->m_mutationRate = 0;
        g_ptr->m_pLevel->m_hunterLimit = 0;
        for (std::size_t i = 0; i < 2; ++i) {
            auto& c = dynamic_cast<CReproductiveCreature&>(*g_ptr->m_creatures[i]);
            c.m_x = 3 + static_cast<int>(i);
            c.m_y = 3;
            c.m_energy = 80;
            c.m_age = 4;
            c.m_status &= static_cast<std::uint16_t>(~(1u << ENABLED_BIT));
            c.m_matingEmission = c.m_matingResponse = i ? MatingAlleles{3, 3} : MatingAlleles{0, 0};
        }
        return g_ptr;
    };
    {
        // Reproduction by itself transfers energy; movement/feeding does not
        // obscure conservation. The same pair cannot breed twice in a turn.
        auto g_ptr = pair(ReproductionMode::SEXUAL);
        const auto terrain = grid(*g_ptr->m_pLevel);
        std::vector<CCreature*> occupied(terrain.size());
        for (const auto& member : g_ptr->m_creatures)
            occupied[cell(*g_ptr->m_pLevel, member->m_x, member->m_y)] = member.get();
        std::size_t live = g_ptr->m_creatures.size();
        reproduce(*g_ptr, *g_ptr->m_pLevel, terrain, occupied, 2, live);
        require(live == 3 && g_ptr->m_creatures[0]->m_energy == 60 &&
                    g_ptr->m_creatures[1]->m_energy == 60 && g_ptr->m_creatures[2]->m_energy == 40,
                "sexual reproduction failed to conserve parental energy");
        reproduce(*g_ptr, *g_ptr->m_pLevel, terrain, occupied, 2, live);
        require(live == 3, "parents reproduced again during cooldown");
    }
    auto world_ptr = pair(ReproductionMode::SEXUAL);
    auto a_ptr = world_ptr->m_creatures[0], b_ptr = world_ptr->m_creatures[1];
    const auto p = cell(*world_ptr->m_pLevel, a_ptr->m_x, a_ptr->m_y),
               q = cell(*world_ptr->m_pLevel, b_ptr->m_x, b_ptr->m_y);
    auto& first = dynamic_cast<CReproductiveCreature&>(*a_ptr);
    first.m_matingResponse = {2, 2};
    world_ptr->m_matingFields[1].m_pixels.m_bytes[q] = 80;
    require(mating_bias(*world_ptr, *a_ptr, p, q) == 20 &&
                mating_bias(*world_ptr, *b_ptr, q, p) == 0,
            "wrong mating channel response");
    first.m_matingResponse = {0, 0};
    record_mating_fields(*world_ptr, *world_ptr->m_pLevel);
    require(world_ptr->m_matingFields[0].m_pixels.m_bytes[p] == 0 &&
                world_ptr->m_matingFields[1].m_pixels.m_bytes[q] == 176,
            "mating signal not deposited");
    alife::advance(*world_ptr, 1);
    require(world_ptr->m_creatures.size() == 3 && world_ptr->m_sexualBirths == 1 &&
                world_ptr->m_clonalBirths == 0,
            "compatible mature pair did not reproduce exactly once");
    auto child_ptr =
        std::dynamic_pointer_cast<CReproductiveCreature>(world_ptr->m_creatures.back());
    require(child_ptr && child_ptr->m_matingEmission == MatingAlleles{0, 3} &&
                child_ptr->m_matingResponse == MatingAlleles{0, 3} &&
                child_ptr->m_parentIds == std::array<int, 2>{a_ptr->m_id, b_ptr->m_id} &&
                child_ptr->m_parents[0].lock() == a_ptr && child_ptr->m_parents[1].lock() == b_ptr,
            "recombination or parent identity lost");
    require(first.m_cooldown == 4 && dynamic_cast<CReproductiveCreature&>(*b_ptr).m_cooldown == 4 &&
                child_ptr->m_age == 0,
            "cooldown or newborn phase invalid");
    const auto canonical = encode(*world_ptr, format<CBinary>(), false, true);
    {
        // Exercise both the unchanged default and a differently framed document
        // against embedded genomes, named resources, raster arrays and weak aliases.
        auto config = CBinaryConfiguration::dictionary();
        config.m_revision = 2;
        config.m_pCollectionComponent = marked_collection('[', '+', ']');
        config.m_pFieldComponent = escaped_terminator_field(';', '\\');
        const CCompiledBinaryFormat alternative(config);
        for (const auto* profile_ptr : {&default_binary_format(), &alternative}) {
            const auto& composed = *profile_ptr;
            std::ostringstream bytes;
            composed.writeGraph(bytes, *world_ptr, context(true));
            std::istringstream input(bytes.str());
            auto graph = composed.readGraph(input, context(true));
            auto restored_ptr = std::dynamic_pointer_cast<CReproductiveGame>(graph.sharedRoot());
            require(restored_ptr && input.rdbuf()->sgetc() == EOF,
                    "configured binary root mismatch");
            validate(*restored_ptr);
            validate_companions(*restored_ptr);
            require(encode(*restored_ptr, format<CBinary>(), false, true) == canonical,
                    "configured binary reproductive checkpoint changed");
            const auto& offspring =
                dynamic_cast<const CReproductiveCreature&>(*restored_ptr->m_creatures.back());
            require(offspring.m_parents[0].lock() == restored_ptr->m_creatures[0] &&
                        offspring.m_parents[1].lock() == restored_ptr->m_creatures[1],
                    "configured binary parent alias lost");
            std::istringstream control_input(canonical);
            auto control_graph = read_graph_strict(control_input, format<CBinary>(), context(true));
            auto control_ptr =
                std::dynamic_pointer_cast<CReproductiveGame>(control_graph.sharedRoot());
            require(control_ptr != nullptr, "configured binary replay control root mismatch");
            alife::advance(*restored_ptr, 40);
            alife::advance(*control_ptr, 40);
            require(encode(*restored_ptr, format<CBinary>(), false, true) ==
                        encode(*control_ptr, format<CBinary>(), false, true),
                    "configured binary replay diverged");
            std::ostringstream level_bytes;
            composed.writeTree(level_bytes, *world_ptr->m_pLevel, context());
            std::istringstream level_input(level_bytes.str());
            auto restored_level_ptr = std::dynamic_pointer_cast<CLevel>(
                composed.readTree(level_input, context(), CLevel::GetStaticClassInfo()));
            require(restored_level_ptr && encode(*restored_level_ptr, format<CText>(), true) ==
                                              encode(*world_ptr->m_pLevel, format<CText>(), true),
                    "configured binary level changed");
            std::cout << "Configured binary reproductive checkpoint (revision "
                      << composed.configuration().m_revision << "): " << bytes.str().size()
                      << " bytes; positional: " << canonical.size() << " bytes\n";
        }
    }
    for (const auto* profile_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        std::ostringstream bytes;
        profile_ptr->writeGraph(bytes, *world_ptr, context(true));
        std::istringstream input(bytes.str());
        auto graph = profile_ptr->readGraphStrict(input, context(true));
        auto restored_ptr = std::dynamic_pointer_cast<CReproductiveGame>(graph.sharedRoot());
        require(restored_ptr && encode(*restored_ptr, format<CBinary>(), false, true) == canonical,
                "default stream profile reproductive checkpoint changed");
        validate(*restored_ptr);
        validate_companions(*restored_ptr);
        const auto& offspring =
            dynamic_cast<const CReproductiveCreature&>(*restored_ptr->m_creatures.back());
        require(offspring.m_parents[0].lock() == restored_ptr->m_creatures[0] &&
                    offspring.m_parents[1].lock() == restored_ptr->m_creatures[1],
                "default stream profile parent alias lost");
    }
    for (auto f_ptr : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
        std::istringstream in(encode(*world_ptr, *f_ptr, false));
        auto restored_ptr = decode<CReproductiveGame>(in, *f_ptr, false);
        validate(*restored_ptr);
        auto& offspring = dynamic_cast<CReproductiveCreature&>(*restored_ptr->m_creatures.back());
        require(offspring.m_parents[0].lock() == restored_ptr->m_creatures[0] &&
                    offspring.m_parents[1].lock() == restored_ptr->m_creatures[1],
                "parent aliases did not reconstruct");
        editor::CSession edit;
        edit.select(offspring);
        edit.editPath("mating_emission", {0}, 2);
        require(offspring.m_matingEmission[0] == 2 && edit.undo() &&
                    offspring.m_matingEmission == MatingAlleles{0, 3},
                "allele edit/undo failed");
        bool rejected_bool = false;
        try {
            edit.editPath("mating_emission", {0}, 4);
        } catch (const std::exception&) {
            rejected_bool = true;
        }
        require(rejected_bool, "invalid allele accepted");
        edit.select(*restored_ptr);
        auto image = restored_ptr->m_matingFields[0];
        image.m_pixels.m_bytes[0] = 255;
        edit.editPath("mating_fields", {0}, image);
        require(restored_ptr->m_matingFields[0] == image && edit.undo(),
                "mating image edit/undo failed");
        require(encode(*restored_ptr, format<CBinary>(), false, true) == canonical,
                "reproductive checkpoint changed");
    }
    {
        // Reject foreign parents while the ObjectGraph still owns even nodes
        // not belonging to the world. Do not turn an invalid alias into null.
        auto external_ptr = create(false, &CReproductiveCreature::GetStaticClassInfo());
        external_ptr->m_id = a_ptr->m_id;
        child_ptr->m_parents[0] = external_ptr;
        for (auto f_ptr : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
            bool rejected_bool = false;
            try {
                std::istringstream in(encode(*world_ptr, *f_ptr, false));
                (void)decode<CReproductiveGame>(in, *f_ptr, false);
            } catch (const std::exception&) {
                rejected_bool = true;
            }
            require(rejected_bool, "foreign parent alias survived persistence");
        }
        child_ptr->m_parents[0] = a_ptr;
        world_ptr->m_matingFields[0].m_width += 1;
        bool rejected_bool = false;
        try {
            validate(*world_ptr);
        } catch (const std::exception&) {
            rejected_bool = true;
        }
        require(rejected_bool, "invalid mating raster dimensions accepted");
        world_ptr->m_matingFields[0].m_width -= 1;
        validate(*world_ptr);
    }
    // An externally retained dead parent must cease to be a living reference.
    a_ptr->m_age = a_ptr->m_livingType->m_lifespan - 1;
    world_ptr->m_generation = a_ptr->m_age;
    alife::advance(*world_ptr, 1);
    require(a_ptr->m_energy == 0 && child_ptr->m_parents[0].expired() &&
                child_ptr->m_parentIds[0] == a_ptr->m_id,
            "dead parent alias was retained or historical ID lost");
    {
        auto g_ptr = pair(ReproductionMode::SEXUAL);
        auto& x = dynamic_cast<CReproductiveCreature&>(*g_ptr->m_creatures[0]);
        auto& y = dynamic_cast<CReproductiveCreature&>(*g_ptr->m_creatures[1]);
        y.m_matingType = x.m_matingType;
        alife::advance(*g_ptr, 1);
        require(g_ptr->m_creatures.size() == 2, "same-type sexual pair reproduced");
        g_ptr->m_creatures.resize(1);
        alife::advance(*g_ptr, 1);
        require(g_ptr->m_creatures.size() == 1, "isolated sexual creature reproduced");
    }
    for (auto mode : {ReproductionMode::CLONAL, ReproductionMode::FACULTATIVE}) {
        auto g_ptr = pair(mode);
        g_ptr->m_creatures.resize(1);
        g_ptr->m_transitionPerMillion = 1000000; // forced boundary, not default rate
        alife::advance(*g_ptr, 1);
        auto& c = dynamic_cast<CReproductiveCreature&>(*g_ptr->m_creatures.back());
        require(g_ptr->m_creatures.size() == 2 && g_ptr->m_clonalBirths == 1 &&
                    g_ptr->m_strategyMutations == 1 &&
                    c.m_reproductionMode == (mode == ReproductionMode::CLONAL
                                                 ? ReproductionMode::FACULTATIVE
                                                 : ReproductionMode::SEXUAL) &&
                    c.m_parentIds[1] == 0 && c.m_parents[1].expired(),
                "strategy mutation or clonal fallback failed");
    }
    {
        std::set<int> sizes;
        bool scrambled_bool = false;
        for (std::uint32_t seed = 1; seed <= 32; ++seed) {
            auto g_ptr = memory::make_shared<CFounderBroodGame>();
            static_cast<CReproductiveGame&>(*g_ptr) = *pair(ReproductionMode::CLONAL);
            g_ptr->m_creatures.resize(1);
            g_ptr->m_transitionPerMillion = 1000000;
            g_ptr->m_rng = seed;
            auto parent_ptr = g_ptr->m_creatures.front();
            auto& founder = dynamic_cast<CReproductiveCreature&>(*parent_ptr);
            const auto terrain = grid(*g_ptr->m_pLevel);
            std::vector<CCreature*> occupied(terrain.size());
            occupied[cell(*g_ptr->m_pLevel, parent_ptr->m_x, parent_ptr->m_y)] = parent_ptr.get();
            std::size_t live = 1;
            reproduce(*g_ptr, *g_ptr->m_pLevel, terrain, occupied, 1, live);
            require(live >= 3 && live <= 7 && g_ptr->m_creatures.size() == live &&
                        g_ptr->m_clonalBirths == static_cast<int>(live - 1) &&
                        g_ptr->m_strategyMutations == 1,
                    "founder brood must contain two to six offspring");
            sizes.insert(static_cast<int>(live - 1));
            int energy = parent_ptr->m_energy, types = 0;
            std::set<int> cells;
            for (std::size_t i = 1; i < live; ++i) {
                const auto& offspring =
                    dynamic_cast<const CReproductiveCreature&>(*g_ptr->m_creatures[i]);
                energy += offspring.m_energy;
                types |= offspring.m_matingType == MatingType::A ? 1 : 2;
                scrambled_bool |= offspring.m_matingEmission != founder.m_matingEmission ||
                                  offspring.m_matingResponse != founder.m_matingResponse;
                require(
                    offspring.m_reproductionMode == ReproductionMode::SEXUAL &&
                        offspring.m_energy > 0 && offspring.m_age == 0 &&
                        offspring.m_parents[0].lock() == parent_ptr &&
                        offspring.m_parents[1].expired() &&
                        offspring.m_parentIds == std::array<int, 2>{parent_ptr->m_id, 0} &&
                        distance(parent_ptr->m_x, parent_ptr->m_y, offspring) <= 2 &&
                        cells.insert(cell(*g_ptr->m_pLevel, offspring.m_x, offspring.m_y)).second,
                    "invalid sexual founder or placement");
            }
            require(types == 3 && energy == 80 && parent_ptr->m_energy == 40 &&
                        founder.m_cooldown == 4 &&
                        founder.m_reproductionMode == ReproductionMode::CLONAL &&
                        g_ptr->m_sexualBirths == 0,
                    "founder brood mating types, energy or parent strategy invalid");
            validate(*g_ptr);
            if (seed == 1) {
                const auto brood_canonical = encode(*g_ptr, format<CBinary>(), false, true);
                for (auto f_ptr : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
                    std::istringstream in(encode(*g_ptr, *f_ptr, false));
                    auto restored_ptr = decode<CFounderBroodGame>(in, *f_ptr, false);
                    validate(*restored_ptr);
                    require(encode(*restored_ptr, format<CBinary>(), false, true) ==
                                brood_canonical,
                            "founder brood persistence diverged");
                }
            }
        }
        require(sizes.size() == 5 && scrambled_bool,
                "founder broods lacked expected size or allele variation");
    }
    {
        auto g_ptr = memory::make_shared<CFounderBroodGame>();
        static_cast<CReproductiveGame&>(*g_ptr) = *pair(ReproductionMode::CLONAL);
        g_ptr->m_creatures.resize(1);
        g_ptr->m_transitionPerMillion = 1000000;
        auto parent_ptr = g_ptr->m_creatures.front();
        const auto terrain = grid(*g_ptr->m_pLevel);
        // Artificially restrict placement to a single available adjacent cell.
        std::vector<CCreature*> occupied(terrain.size(), parent_ptr.get());
        occupied[cell(*g_ptr->m_pLevel, parent_ptr->m_x + 1, parent_ptr->m_y)] = nullptr;
        std::size_t live = 1;
        reproduce(*g_ptr, *g_ptr->m_pLevel, terrain, occupied, 1, live);
        require(live == 2 && g_ptr->m_strategyMutations == 0 && g_ptr->m_clonalBirths == 1 &&
                    dynamic_cast<CReproductiveCreature&>(*g_ptr->m_creatures.back())
                            .m_reproductionMode == ReproductionMode::CLONAL,
                "space-limited founder event did not fall back to ordinary clonal birth");
    }
    auto direct_ptr = reproductive_demo(2);
    auto resumed_ptr = reproductive_demo(2);
    alife::advance(*direct_ptr, 120);
    for (auto f_ptr : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
        alife::advance(*resumed_ptr, 40);
        std::istringstream in(encode(*resumed_ptr, *f_ptr, false));
        resumed_ptr = decode<CReproductiveGame>(in, *f_ptr, false);
    }
    require(encode(*direct_ptr, format<CBinary>(), false, true) ==
                encode(*resumed_ptr, format<CBinary>(), false, true),
            "reproductive replay diverged");
    require(direct_ptr->m_clonalBirths > 0 && direct_ptr->m_sexualBirths > 0,
            "facultative ecology failed to exercise both reproductive strategies");
    std::cout << "ALife reproductive ecology PASS: clonal=" << direct_ptr->m_clonalBirths
              << " sexual=" << direct_ptr->m_sexualBirths
              << " strategy mutations=" << direct_ptr->m_strategyMutations << '\n';
}

// Mutable raster state, nested fixed arrays, nullable labels and bounded history.
} // namespace alife
