/** @file
 * @brief Reproduction and founder-brood acceptance.
 */
#include "tests/contract_support.hpp"

namespace alife {
void test_reproduction() {
    auto pair = [](ReproductionMode mode) {
        auto g = reproductive_demo(1, mode, 0);
        g->m_creatures.resize(2);
        g->m_generation = 4;
        g->m_pLevel->m_mutationRate = 0;
        g->m_pLevel->m_hunterLimit = 0;
        for (std::size_t i = 0; i < 2; ++i) {
            auto& c = dynamic_cast<CReproductiveCreature&>(*g->m_creatures[i]);
            c.m_x = 3 + static_cast<int>(i);
            c.m_y = 3;
            c.m_energy = 80;
            c.m_age = 4;
            c.m_status &= static_cast<std::uint16_t>(~(1u << ENABLED_BIT));
            c.m_matingEmission = c.m_matingResponse = i ? MatingAlleles{3, 3} : MatingAlleles{0, 0};
        }
        return g;
    };
    {
        // Reproduction by itself transfers energy; movement/feeding does not
        // obscure conservation. The same pair cannot breed twice in a turn.
        auto g = pair(ReproductionMode::SEXUAL);
        const auto terrain = grid(*g->m_pLevel);
        std::vector<CCreature*> occupied(terrain.size());
        for (const auto& member : g->m_creatures)
            occupied[cell(*g->m_pLevel, member->m_x, member->m_y)] = member.get();
        std::size_t live = g->m_creatures.size();
        reproduce(*g, *g->m_pLevel, terrain, occupied, 2, live);
        require(live == 3 && g->m_creatures[0]->m_energy == 60 && g->m_creatures[1]->m_energy == 60 &&
                    g->m_creatures[2]->m_energy == 40,
                "sexual reproduction failed to conserve parental energy");
        reproduce(*g, *g->m_pLevel, terrain, occupied, 2, live);
        require(live == 3, "parents reproduced again during cooldown");
    }
    auto world = pair(ReproductionMode::SEXUAL);
    auto a = world->m_creatures[0], b = world->m_creatures[1];
    const auto p = cell(*world->m_pLevel, a->m_x, a->m_y), q = cell(*world->m_pLevel, b->m_x, b->m_y);
    auto& first = dynamic_cast<CReproductiveCreature&>(*a);
    first.m_matingResponse = {2, 2};
    world->m_matingFields[1].m_pixels.m_bytes[q] = 80;
    require(mating_bias(*world, *a, p, q) == 20 && mating_bias(*world, *b, q, p) == 0,
            "wrong mating channel response");
    first.m_matingResponse = {0, 0};
    record_mating_fields(*world, *world->m_pLevel);
    require(world->m_matingFields[0].m_pixels.m_bytes[p] == 0 &&
                world->m_matingFields[1].m_pixels.m_bytes[q] == 176,
            "mating signal not deposited");
    alife::advance(*world, 1);
    require(world->m_creatures.size() == 3 && world->m_sexualBirths == 1 && world->m_clonalBirths == 0,
            "compatible mature pair did not reproduce exactly once");
    auto child = std::dynamic_pointer_cast<CReproductiveCreature>(world->m_creatures.back());
    require(child && child->m_matingEmission == MatingAlleles{0, 3} &&
                child->m_matingResponse == MatingAlleles{0, 3} &&
                child->m_parentIds == std::array<int, 2>{a->m_id, b->m_id} &&
                child->m_parents[0].lock() == a && child->m_parents[1].lock() == b,
            "recombination or parent identity lost");
    require(first.m_cooldown == 4 && dynamic_cast<CReproductiveCreature&>(*b).m_cooldown == 4 &&
                child->m_age == 0,
            "cooldown or newborn phase invalid");
    const auto canonical = encode(*world, format<CBinary>(), false, true);
    {
        // Exercise both the unchanged default and a differently framed document
        // against embedded genomes, named resources, raster arrays and weak aliases.
        auto config = CBinaryConfiguration::dictionary();
        config.m_revision = 2;
        config.m_pCollectionComponent = marked_collection('[', '+', ']');
        config.m_pFieldComponent = escaped_terminator_field(';', '\\');
        const CCompiledBinaryFormat alternative(config);
        for (const auto* profile : {&default_binary_format(), &alternative}) {
            const auto& composed = *profile;
            std::ostringstream bytes;
            composed.writeGraph(bytes, *world, context(true));
            std::istringstream input(bytes.str());
            auto graph = composed.readGraph(input, context(true));
            auto restored = std::dynamic_pointer_cast<CReproductiveGame>(graph.sharedRoot());
            require(restored && input.rdbuf()->sgetc() == EOF, "configured binary root mismatch");
            validate(*restored);
            validate_companions(*restored);
            require(encode(*restored, format<CBinary>(), false, true) == canonical,
                    "configured binary reproductive checkpoint changed");
            const auto& offspring =
                dynamic_cast<const CReproductiveCreature&>(*restored->m_creatures.back());
            require(offspring.m_parents[0].lock() == restored->m_creatures[0] &&
                        offspring.m_parents[1].lock() == restored->m_creatures[1],
                    "configured binary parent alias lost");
            std::istringstream control_input(canonical);
            auto control_graph = read_graph_strict(control_input, format<CBinary>(), context(true));
            auto control = std::dynamic_pointer_cast<CReproductiveGame>(control_graph.sharedRoot());
            require(control != nullptr, "configured binary replay control root mismatch");
            alife::advance(*restored, 40);
            alife::advance(*control, 40);
            require(encode(*restored, format<CBinary>(), false, true) ==
                        encode(*control, format<CBinary>(), false, true),
                    "configured binary replay diverged");
            std::ostringstream level_bytes;
            composed.writeTree(level_bytes, *world->m_pLevel, context());
            std::istringstream level_input(level_bytes.str());
            auto restored_level = std::dynamic_pointer_cast<CLevel>(
                composed.readTree(level_input, context(), CLevel::staticClassInfo()));
            require(restored_level && encode(*restored_level, format<CText>(), true) ==
                                          encode(*world->m_pLevel, format<CText>(), true),
                    "configured binary level changed");
            std::cout << "Configured binary reproductive checkpoint (revision "
                      << composed.configuration().m_revision << "): " << bytes.str().size()
                      << " bytes; positional: " << canonical.size() << " bytes\n";
        }
    }
    for (const auto* profile :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        std::ostringstream bytes;
        profile->writeGraph(bytes, *world, context(true));
        std::istringstream input(bytes.str());
        auto graph = profile->readGraphStrict(input, context(true));
        auto restored = std::dynamic_pointer_cast<CReproductiveGame>(graph.sharedRoot());
        require(restored && encode(*restored, format<CBinary>(), false, true) == canonical,
                "default stream profile reproductive checkpoint changed");
        validate(*restored);
        validate_companions(*restored);
        const auto& offspring =
            dynamic_cast<const CReproductiveCreature&>(*restored->m_creatures.back());
        require(offspring.m_parents[0].lock() == restored->m_creatures[0] &&
                    offspring.m_parents[1].lock() == restored->m_creatures[1],
                "default stream profile parent alias lost");
    }
    for (auto f : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
        std::istringstream in(encode(*world, *f, false));
        auto restored = decode<CReproductiveGame>(in, *f, false);
        validate(*restored);
        auto& offspring = dynamic_cast<CReproductiveCreature&>(*restored->m_creatures.back());
        require(offspring.m_parents[0].lock() == restored->m_creatures[0] &&
                    offspring.m_parents[1].lock() == restored->m_creatures[1],
                "parent aliases did not reconstruct");
        editor::CSession edit;
        edit.select(offspring);
        edit.editPath("mating_emission", {0}, 2);
        require(offspring.m_matingEmission[0] == 2 && edit.undo() &&
                    offspring.m_matingEmission == MatingAlleles{0, 3},
                "allele edit/undo failed");
        bool rejected = false;
        try {
            edit.editPath("mating_emission", {0}, 4);
        } catch (const std::exception&) {
            rejected = true;
        }
        require(rejected, "invalid allele accepted");
        edit.select(*restored);
        auto image = restored->m_matingFields[0];
        image.m_pixels.m_bytes[0] = 255;
        edit.editPath("mating_fields", {0}, image);
        require(restored->m_matingFields[0] == image && edit.undo(),
                "mating image edit/undo failed");
        require(encode(*restored, format<CBinary>(), false, true) == canonical,
                "reproductive checkpoint changed");
    }
    {
        // Reject foreign parents while the ObjectGraph still owns even nodes
        // not belonging to the world. Do not turn an invalid alias into null.
        auto external = create(false, &CReproductiveCreature::staticClassInfo());
        external->m_id = a->m_id;
        child->m_parents[0] = external;
        for (auto f : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
            bool rejected = false;
            try {
                std::istringstream in(encode(*world, *f, false));
                (void)decode<CReproductiveGame>(in, *f, false);
            } catch (const std::exception&) {
                rejected = true;
            }
            require(rejected, "foreign parent alias survived persistence");
        }
        child->m_parents[0] = a;
        world->m_matingFields[0].m_width += 1;
        bool rejected = false;
        try {
            validate(*world);
        } catch (const std::exception&) {
            rejected = true;
        }
        require(rejected, "invalid mating raster dimensions accepted");
        world->m_matingFields[0].m_width -= 1;
        validate(*world);
    }
    // An externally retained dead parent must cease to be a living reference.
    a->m_age = a->m_livingType->m_lifespan - 1;
    world->m_generation = a->m_age;
    alife::advance(*world, 1);
    require(a->m_energy == 0 && child->m_parents[0].expired() && child->m_parentIds[0] == a->m_id,
            "dead parent alias was retained or historical ID lost");
    {
        auto g = pair(ReproductionMode::SEXUAL);
        auto& x = dynamic_cast<CReproductiveCreature&>(*g->m_creatures[0]);
        auto& y = dynamic_cast<CReproductiveCreature&>(*g->m_creatures[1]);
        y.m_matingType = x.m_matingType;
        alife::advance(*g, 1);
        require(g->m_creatures.size() == 2, "same-type sexual pair reproduced");
        g->m_creatures.resize(1);
        alife::advance(*g, 1);
        require(g->m_creatures.size() == 1, "isolated sexual creature reproduced");
    }
    for (auto mode : {ReproductionMode::CLONAL, ReproductionMode::FACULTATIVE}) {
        auto g = pair(mode);
        g->m_creatures.resize(1);
        g->m_transitionPerMillion = 1000000; // forced boundary, not default rate
        alife::advance(*g, 1);
        auto& c = dynamic_cast<CReproductiveCreature&>(*g->m_creatures.back());
        require(g->m_creatures.size() == 2 && g->m_clonalBirths == 1 && g->m_strategyMutations == 1 &&
                    c.m_reproductionMode == (mode == ReproductionMode::CLONAL
                                                ? ReproductionMode::FACULTATIVE
                                                : ReproductionMode::SEXUAL) &&
                    c.m_parentIds[1] == 0 && c.m_parents[1].expired(),
                "strategy mutation or clonal fallback failed");
    }
    {
        std::set<int> sizes;
        bool scrambled = false;
        for (std::uint32_t seed = 1; seed <= 32; ++seed) {
            auto g = memory::make_shared<CFounderBroodGame>();
            static_cast<CReproductiveGame&>(*g) = *pair(ReproductionMode::CLONAL);
            g->m_creatures.resize(1);
            g->m_transitionPerMillion = 1000000;
            g->m_rng = seed;
            auto parent = g->m_creatures.front();
            auto& founder = dynamic_cast<CReproductiveCreature&>(*parent);
            const auto terrain = grid(*g->m_pLevel);
            std::vector<CCreature*> occupied(terrain.size());
            occupied[cell(*g->m_pLevel, parent->m_x, parent->m_y)] = parent.get();
            std::size_t live = 1;
            reproduce(*g, *g->m_pLevel, terrain, occupied, 1, live);
            require(live >= 3 && live <= 7 && g->m_creatures.size() == live &&
                        g->m_clonalBirths == static_cast<int>(live - 1) &&
                        g->m_strategyMutations == 1,
                    "founder brood must contain two to six offspring");
            sizes.insert(static_cast<int>(live - 1));
            int energy = parent->m_energy, types = 0;
            std::set<int> cells;
            for (std::size_t i = 1; i < live; ++i) {
                const auto& offspring = dynamic_cast<const CReproductiveCreature&>(*g->m_creatures[i]);
                energy += offspring.m_energy;
                types |= offspring.m_matingType == MatingType::A ? 1 : 2;
                scrambled |= offspring.m_matingEmission != founder.m_matingEmission ||
                             offspring.m_matingResponse != founder.m_matingResponse;
                require(offspring.m_reproductionMode == ReproductionMode::SEXUAL &&
                            offspring.m_energy > 0 && offspring.m_age == 0 &&
                            offspring.m_parents[0].lock() == parent &&
                            offspring.m_parents[1].expired() &&
                            offspring.m_parentIds == std::array<int, 2>{parent->m_id, 0} &&
                            distance(parent->m_x, parent->m_y, offspring) <= 2 &&
                            cells.insert(cell(*g->m_pLevel, offspring.m_x, offspring.m_y)).second,
                        "invalid sexual founder or placement");
            }
            require(types == 3 && energy == 80 && parent->m_energy == 40 && founder.m_cooldown == 4 &&
                        founder.m_reproductionMode == ReproductionMode::CLONAL &&
                        g->m_sexualBirths == 0,
                    "founder brood mating types, energy or parent strategy invalid");
            validate(*g);
            if (seed == 1) {
                const auto brood_canonical = encode(*g, format<CBinary>(), false, true);
                for (auto f : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
                    std::istringstream in(encode(*g, *f, false));
                    auto restored = decode<CFounderBroodGame>(in, *f, false);
                    validate(*restored);
                    require(encode(*restored, format<CBinary>(), false, true) == brood_canonical,
                            "founder brood persistence diverged");
                }
            }
        }
        require(sizes.size() == 5 && scrambled,
                "founder broods lacked expected size or allele variation");
    }
    {
        auto g = memory::make_shared<CFounderBroodGame>();
        static_cast<CReproductiveGame&>(*g) = *pair(ReproductionMode::CLONAL);
        g->m_creatures.resize(1);
        g->m_transitionPerMillion = 1000000;
        auto parent = g->m_creatures.front();
        const auto terrain = grid(*g->m_pLevel);
        // Artificially restrict placement to a single available adjacent cell.
        std::vector<CCreature*> occupied(terrain.size(), parent.get());
        occupied[cell(*g->m_pLevel, parent->m_x + 1, parent->m_y)] = nullptr;
        std::size_t live = 1;
        reproduce(*g, *g->m_pLevel, terrain, occupied, 1, live);
        require(live == 2 && g->m_strategyMutations == 0 && g->m_clonalBirths == 1 &&
                    dynamic_cast<CReproductiveCreature&>(*g->m_creatures.back()).m_reproductionMode ==
                        ReproductionMode::CLONAL,
                "space-limited founder event did not fall back to ordinary clonal birth");
    }
    auto direct = reproductive_demo(2);
    auto resumed = reproductive_demo(2);
    alife::advance(*direct, 120);
    for (auto f : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
        alife::advance(*resumed, 40);
        std::istringstream in(encode(*resumed, *f, false));
        resumed = decode<CReproductiveGame>(in, *f, false);
    }
    require(encode(*direct, format<CBinary>(), false, true) ==
                encode(*resumed, format<CBinary>(), false, true),
            "reproductive replay diverged");
    require(direct->m_clonalBirths > 0 && direct->m_sexualBirths > 0,
            "facultative ecology failed to exercise both reproductive strategies");
    std::cout << "ALife reproductive ecology PASS: clonal=" << direct->m_clonalBirths
              << " sexual=" << direct->m_sexualBirths
              << " strategy mutations=" << direct->m_strategyMutations << '\n';
}

// Mutable raster state, nested fixed arrays, nullable labels and bounded history.
} // namespace alife
