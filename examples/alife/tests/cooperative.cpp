/** @file
 * @brief Cooperative relationships, editing and replay.
 */
#include "tests/contract_support.hpp"

namespace alife {
void test_cooperative_colony() {
    std::cerr << "cooperative acceptance: small colony setup\n";
    const auto grazer_id = living_types().findCanonicalId("grazer");
    const auto retained = living_types().count(grazer_id);
    {
        auto game = cooperative_demo();
        auto donor = std::dynamic_pointer_cast<CCooperativeCreature>(game->m_creatures.at(0));
        auto recipient = std::dynamic_pointer_cast<CCooperativeCreature>(game->m_creatures.at(1));
        require(donor && recipient, "cooperative class lost");
        {
            std::cerr << "cooperative acceptance: editor operations\n";
            editor::CSession edit;
            edit.select(*donor);
            edit.eraseMapEntry("allies", recipient->m_id);
            require(donor->m_allies.empty() && edit.undo() &&
                        donor->m_allies.at(recipient->m_id).lock() == recipient,
                    "ally editor undo lost identity");
            edit.edit("reserve", 15);
            require(donor->m_reserve == 15 && edit.undo() && donor->m_reserve == 12,
                    "cooperative policy editor undo failed");
        }
        std::cerr << "cooperative acceptance: validation\n";
        auto reject = [&] {
            bool rejected = false;
            try {
                validate(*game);
            } catch (const std::exception&) {
                rejected = true;
            }
            require(rejected, "invalid alliance accepted");
        };
        donor->m_allies.emplace(donor->m_id, donor);
        reject();
        donor->m_allies.erase(donor->m_id);
        donor->m_allies.emplace(99, recipient);
        reject();
        donor->m_allies.erase(99);
        auto external = memory::make_shared<CCooperativeCreature>();
        external->m_id = 99;
        donor->m_allies.emplace(external->m_id, external);
        reject();
        donor->m_allies.erase(external->m_id);
        std::cerr << "cooperative acceptance: small colony round trips and replay\n";
        for (auto f : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
            std::istringstream in(encode(*game, *f, false));
            auto resumed = decode<CGame>(in, *f, false);
            validate(*resumed);
            auto a = std::dynamic_pointer_cast<CCooperativeCreature>(resumed->m_creatures.at(0));
            auto b = std::dynamic_pointer_cast<CCooperativeCreature>(resumed->m_creatures.at(1));
            require(a && b && a->m_allies.at(b->m_id).lock() == b && b->m_allies.at(a->m_id).lock() == a,
                    "alliance graph identity lost");
            advance(*resumed, 1);
            require(a->m_energy == 21 && b->m_energy == 9, "mutual aid transfer failed");
            advance(*resumed, 4);
            auto direct = cooperative_demo();
            advance(*direct, 5);
            require(encode(*resumed, format<CBinary>(), false, true) ==
                        encode(*direct, format<CBinary>(), false, true),
                    "cooperative replay diverged");
        }
        std::cerr << "cooperative acceptance: reproduction and cleanup\n";
        donor->m_energy = 70;
        advance(*game, 1);
        require(game->m_creatures.size() == 3, "cooperative creature did not reproduce");
        auto child = std::dynamic_pointer_cast<CCooperativeCreature>(game->m_creatures.back());
        require(child && child->m_allies.empty() && child->m_reserve == 12,
                "cooperative offspring lost class or inherited live alliances");
        donor->m_reserve = 100; // withhold aid to exercise actual death
        recipient->m_energy = 1;
        recipient->m_thrift = -1;
        advance(*game, 1);
        require(donor->m_allies.empty() && recipient.use_count() == 1,
                "dead ally survived in the social graph");
    }
    require(living_types().count(grazer_id) == retained, "cooperative graph leaked resources");
    // Dense networks are intentionally bounded. Inline Text expands the first
    // encounter of each object and can become very deeply indented. The table
    // codecs exercise all 140 members; Text exercises a smaller dense world.
    for (const int population : {48, max_population}) {
        std::cerr << "cooperative acceptance: dense colony setup\n";
        auto game = memory::make_shared<CGame>();
        game->m_pLevel = memory::make_shared<CLevel>(16, 16);
        game->m_pLevel->m_title = "Dense cooperative colony";
        game->m_pLevel->m_grazerStart = population;
        game->m_pLevel->m_hunterStart = 0;
        game->m_pLevel->m_hunterLimit = 0;
        game->m_pLevel->m_ambientFood = 1;
        game->m_baseline = *game->m_pLevel;
        for (int i = 0; i < population; ++i) {
            auto member = memory::make_shared<CCooperativeCreature>();
            member->set_type(grazer_id);
            member->m_id = game->m_nextId++;
            member->m_x = i % game->m_pLevel->m_width;
            member->m_y = i / game->m_pLevel->m_width;
            member->m_energy = (i % 2 == 0) ? 20 : 5;
            member->m_status &= ~(1u << enabled_bit);
            game->m_creatures.push_back(member);
        }
        for (const auto& member : game->m_creatures) {
            auto& cooperative = dynamic_cast<CCooperativeCreature&>(*member);
            for (const auto& ally : game->m_creatures)
                if (ally != member)
                    cooperative.m_allies.emplace(ally->m_id, ally);
        }
        game->m_pTracked = game->m_creatures.front();
        validate(*game);
        auto rejected_text = [&](const CContext& limits, std::string_view message) {
            std::ostringstream output;
            bool rejected = false;
            try {
                write_graph(output, *game, format<CText>(), limits);
            } catch (const serialization::CError& error) {
                rejected = std::string_view(error.what()).find(message) != std::string_view::npos;
            }
            require(rejected && output.str().empty(),
                    "bounded Text graph did not reject atomically");
        };
        std::cerr << "cooperative acceptance: dense colony validation and text limits\n";
        std::vector<const CFormat*> codecs{&format<CBinary>(), &format<CWire>()};
        if (population == max_population) {
            // Even with a sufficient depth allowance, the actual application
            // byte budget is insufficient for this highly indented Text graph.
            rejected_text(context(), "write failed");
        } else {
            auto shallow = context();
            shallow.m_maxDepth = CContext{}.m_maxDepth;
            rejected_text(shallow, "depth limit");
            codecs.insert(codecs.begin(), &format<CText>());
        }
        std::cerr << "cooperative acceptance: dense colony save\n";
        std::vector<std::string> initial;
        for (auto f : codecs) {
            initial.push_back(encode(*game, *f, false));
            std::cout << f->m_id << " dense save (" << population
                      << " creatures): " << initial.back().size() << " bytes\n";
        }
        std::cerr << "cooperative acceptance: dense colony simulation\n";
        advance(*game, 2);
        const auto expected = encode(*game, format<CBinary>(), false, true);
        std::cerr << "cooperative acceptance: dense colony restore and replay\n";
        for (std::size_t i = 0; i < codecs.size(); ++i) {
            std::istringstream input(initial[i]);
            auto restored = decode<CGame>(input, *codecs[i], false);
            validate(*restored);
            require(restored->m_creatures.size() == static_cast<std::size_t>(population),
                    "dense colony population lost");
            for (const auto& member : restored->m_creatures) {
                const auto& cooperative = dynamic_cast<const CCooperativeCreature&>(*member);
                require(cooperative.m_allies.size() == static_cast<std::size_t>(population - 1),
                        "dense colony edges lost");
                for (const auto& [id, reference] : cooperative.m_allies)
                    require(reference.lock() == restored->m_creatures.at(id - 1),
                            "dense colony edge has wrong identity");
            }
            advance(*restored, 2);
            require(encode(*restored, format<CBinary>(), false, true) == expected,
                    "dense colony replay diverged");
            std::weak_ptr<CCreature> observer = restored->m_creatures.front();
            restored.reset();
            require(observer.expired(), "dense weak graph retained a world member");
            require(living_types().count(grazer_id) == retained + population,
                    "dense colony reconstruction leaked resources");
        }
    }
    std::cerr << "cooperative acceptance: final resource check\n";
    require(living_types().count(grazer_id) == retained, "dense colony leaked resources");
    std::cout << "ALife cooperative colony PASS (" << max_population << " creatures, "
              << max_population * (max_population - 1) << " weak edges)\n";
}
} // namespace alife
