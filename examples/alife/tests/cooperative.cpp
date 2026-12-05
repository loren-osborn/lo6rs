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
        auto donor = std::dynamic_pointer_cast<CCooperativeCreature>(game->creatures.at(0));
        auto recipient = std::dynamic_pointer_cast<CCooperativeCreature>(game->creatures.at(1));
        require(donor && recipient, "cooperative class lost");
        {
            std::cerr << "cooperative acceptance: editor operations\n";
            editor::CSession edit;
            edit.select(*donor);
            edit.eraseMapEntry("allies", recipient->id);
            require(donor->allies.empty() && edit.undo() &&
                        donor->allies.at(recipient->id).lock() == recipient,
                    "ally editor undo lost identity");
            edit.edit("reserve", 15);
            require(donor->reserve == 15 && edit.undo() && donor->reserve == 12,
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
        donor->allies.emplace(donor->id, donor);
        reject();
        donor->allies.erase(donor->id);
        donor->allies.emplace(99, recipient);
        reject();
        donor->allies.erase(99);
        auto external = memory::make_shared<CCooperativeCreature>();
        external->id = 99;
        donor->allies.emplace(external->id, external);
        reject();
        donor->allies.erase(external->id);
        std::cerr << "cooperative acceptance: small colony round trips and replay\n";
        for (auto f : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
            std::istringstream in(encode(*game, *f, false));
            auto resumed = decode<CGame>(in, *f, false);
            validate(*resumed);
            auto a = std::dynamic_pointer_cast<CCooperativeCreature>(resumed->creatures.at(0));
            auto b = std::dynamic_pointer_cast<CCooperativeCreature>(resumed->creatures.at(1));
            require(a && b && a->allies.at(b->id).lock() == b && b->allies.at(a->id).lock() == a,
                    "alliance graph identity lost");
            advance(*resumed, 1);
            require(a->energy == 21 && b->energy == 9, "mutual aid transfer failed");
            advance(*resumed, 4);
            auto direct = cooperative_demo();
            advance(*direct, 5);
            require(encode(*resumed, format<CBinary>(), false, true) ==
                        encode(*direct, format<CBinary>(), false, true),
                    "cooperative replay diverged");
        }
        std::cerr << "cooperative acceptance: reproduction and cleanup\n";
        donor->energy = 70;
        advance(*game, 1);
        require(game->creatures.size() == 3, "cooperative creature did not reproduce");
        auto child = std::dynamic_pointer_cast<CCooperativeCreature>(game->creatures.back());
        require(child && child->allies.empty() && child->reserve == 12,
                "cooperative offspring lost class or inherited live alliances");
        donor->reserve = 100; // withhold aid to exercise actual death
        recipient->energy = 1;
        recipient->thrift = -1;
        advance(*game, 1);
        require(donor->allies.empty() && recipient.use_count() == 1,
                "dead ally survived in the social graph");
    }
    require(living_types().count(grazer_id) == retained, "cooperative graph leaked resources");
    // Dense networks are intentionally bounded. Inline Text expands the first
    // encounter of each object and can become very deeply indented. The table
    // codecs exercise all 140 members; Text exercises a smaller dense world.
    for (const int population : {48, max_population}) {
        std::cerr << "cooperative acceptance: dense colony setup\n";
        auto game = memory::make_shared<CGame>();
        game->level = memory::make_shared<CLevel>(16, 16);
        game->level->title = "Dense cooperative colony";
        game->level->grazer_start = population;
        game->level->hunter_start = 0;
        game->level->hunter_limit = 0;
        game->level->ambient_food = 1;
        game->baseline = *game->level;
        for (int i = 0; i < population; ++i) {
            auto member = memory::make_shared<CCooperativeCreature>();
            member->set_type(grazer_id);
            member->id = game->next_id++;
            member->x = i % game->level->width;
            member->y = i / game->level->width;
            member->energy = (i % 2 == 0) ? 20 : 5;
            member->status &= ~(1u << enabled_bit);
            game->creatures.push_back(member);
        }
        for (const auto& member : game->creatures) {
            auto& cooperative = dynamic_cast<CCooperativeCreature&>(*member);
            for (const auto& ally : game->creatures)
                if (ally != member)
                    cooperative.allies.emplace(ally->id, ally);
        }
        game->tracked = game->creatures.front();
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
            require(restored->creatures.size() == static_cast<std::size_t>(population),
                    "dense colony population lost");
            for (const auto& member : restored->creatures) {
                const auto& cooperative = dynamic_cast<const CCooperativeCreature&>(*member);
                require(cooperative.allies.size() == static_cast<std::size_t>(population - 1),
                        "dense colony edges lost");
                for (const auto& [id, reference] : cooperative.allies)
                    require(reference.lock() == restored->creatures.at(id - 1),
                            "dense colony edge has wrong identity");
            }
            advance(*restored, 2);
            require(encode(*restored, format<CBinary>(), false, true) == expected,
                    "dense colony replay diverged");
            std::weak_ptr<CCreature> observer = restored->creatures.front();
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
