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
        auto game_ptr = cooperative_demo();
        auto donor_ptr =
            std::dynamic_pointer_cast<CCooperativeCreature>(game_ptr->m_creatures.at(0));
        auto recipient_ptr =
            std::dynamic_pointer_cast<CCooperativeCreature>(game_ptr->m_creatures.at(1));
        require(donor_ptr && recipient_ptr, "cooperative class lost");
        {
            std::cerr << "cooperative acceptance: editor operations\n";
            editor::CSession edit;
            edit.select(*donor_ptr);
            edit.eraseMapEntry("allies", recipient_ptr->m_id);
            require(donor_ptr->m_allies.empty() && edit.undo() &&
                        donor_ptr->m_allies.at(recipient_ptr->m_id).lock() == recipient_ptr,
                    "ally editor undo lost identity");
            edit.edit("reserve", 15);
            require(donor_ptr->m_reserve == 15 && edit.undo() && donor_ptr->m_reserve == 12,
                    "cooperative policy editor undo failed");
        }
        std::cerr << "cooperative acceptance: validation\n";
        auto reject = [&] {
            bool rejected_bool = false;
            try {
                validate(*game_ptr);
            } catch (const std::exception&) {
                rejected_bool = true;
            }
            require(rejected_bool, "invalid alliance accepted");
        };
        donor_ptr->m_allies.emplace(donor_ptr->m_id, donor_ptr);
        reject();
        donor_ptr->m_allies.erase(donor_ptr->m_id);
        donor_ptr->m_allies.emplace(99, recipient_ptr);
        reject();
        donor_ptr->m_allies.erase(99);
        auto external_ptr = memory::make_shared<CCooperativeCreature>();
        external_ptr->m_id = 99;
        donor_ptr->m_allies.emplace(external_ptr->m_id, external_ptr);
        reject();
        donor_ptr->m_allies.erase(external_ptr->m_id);
        std::cerr << "cooperative acceptance: small colony round trips and replay\n";
        for (auto f_ptr : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
            std::istringstream in(encode(*game_ptr, *f_ptr, false));
            auto resumed_ptr = decode<CGame>(in, *f_ptr, false);
            validate(*resumed_ptr);
            auto a_ptr =
                std::dynamic_pointer_cast<CCooperativeCreature>(resumed_ptr->m_creatures.at(0));
            auto b_ptr =
                std::dynamic_pointer_cast<CCooperativeCreature>(resumed_ptr->m_creatures.at(1));
            require(a_ptr && b_ptr && a_ptr->m_allies.at(b_ptr->m_id).lock() == b_ptr &&
                        b_ptr->m_allies.at(a_ptr->m_id).lock() == a_ptr,
                    "alliance graph identity lost");
            advance(*resumed_ptr, 1);
            require(a_ptr->m_energy == 21 && b_ptr->m_energy == 9, "mutual aid transfer failed");
            advance(*resumed_ptr, 4);
            auto direct_ptr = cooperative_demo();
            advance(*direct_ptr, 5);
            require(encode(*resumed_ptr, format<CBinary>(), false, true) ==
                        encode(*direct_ptr, format<CBinary>(), false, true),
                    "cooperative replay diverged");
        }
        std::cerr << "cooperative acceptance: reproduction and cleanup\n";
        donor_ptr->m_energy = 70;
        advance(*game_ptr, 1);
        require(game_ptr->m_creatures.size() == 3, "cooperative creature did not reproduce");
        auto child_ptr =
            std::dynamic_pointer_cast<CCooperativeCreature>(game_ptr->m_creatures.back());
        require(child_ptr && child_ptr->m_allies.empty() && child_ptr->m_reserve == 12,
                "cooperative offspring lost class or inherited live alliances");
        donor_ptr->m_reserve = 100; // withhold aid to exercise actual death
        recipient_ptr->m_energy = 1;
        recipient_ptr->m_thrift = -1;
        advance(*game_ptr, 1);
        require(donor_ptr->m_allies.empty() && recipient_ptr.use_count() == 1,
                "dead ally survived in the social graph");
    }
    require(living_types().count(grazer_id) == retained, "cooperative graph leaked resources");
    // Dense networks are intentionally bounded. Inline Text expands the first
    // encounter of each object and can become very deeply indented. The table
    // codecs exercise all 140 members; Text exercises a smaller dense world.
    for (const int population : {48, MAX_POPULATION}) {
        std::cerr << "cooperative acceptance: dense colony setup\n";
        auto game_ptr = memory::make_shared<CGame>();
        game_ptr->m_pLevel = memory::make_shared<CLevel>(16, 16);
        game_ptr->m_pLevel->m_title = "Dense cooperative colony";
        game_ptr->m_pLevel->m_grazerStart = population;
        game_ptr->m_pLevel->m_hunterStart = 0;
        game_ptr->m_pLevel->m_hunterLimit = 0;
        game_ptr->m_pLevel->m_ambientFood = 1;
        game_ptr->m_baseline = *game_ptr->m_pLevel;
        for (int i = 0; i < population; ++i) {
            auto member_ptr = memory::make_shared<CCooperativeCreature>();
            member_ptr->setType(grazer_id);
            member_ptr->m_id = game_ptr->m_nextId++;
            member_ptr->m_x = i % game_ptr->m_pLevel->m_width;
            member_ptr->m_y = i / game_ptr->m_pLevel->m_width;
            member_ptr->m_energy = (i % 2 == 0) ? 20 : 5;
            member_ptr->m_status &= ~(1u << ENABLED_BIT);
            game_ptr->m_creatures.push_back(member_ptr);
        }
        for (const auto& member : game_ptr->m_creatures) {
            auto& cooperative = dynamic_cast<CCooperativeCreature&>(*member);
            for (const auto& ally : game_ptr->m_creatures)
                if (ally != member)
                    cooperative.m_allies.emplace(ally->m_id, ally);
        }
        game_ptr->m_pTracked = game_ptr->m_creatures.front();
        validate(*game_ptr);
        auto rejected_text = [&](const CContext& limits, std::string_view message) {
            std::ostringstream output;
            bool rejected_bool = false;
            try {
                write_graph(output, *game_ptr, format<CText>(), limits);
            } catch (const serialization::CLegacyException& error) {
                rejected_bool =
                    std::string_view(error.what()).find(message) != std::string_view::npos;
            }
            require(rejected_bool && output.str().empty(),
                    "bounded Text graph did not reject atomically");
        };
        std::cerr << "cooperative acceptance: dense colony validation and text limits\n";
        std::vector<const CFormat*> codecs{&format<CBinary>(), &format<CWire>()};
        if (population == MAX_POPULATION) {
            // Even with a sufficient depth allowance, the actual application
            // byte budget is insufficient for this highly indented Text graph.
            rejected_text(context(), "write failed");
        } else {
            auto shallow = context();
            shallow.limits().m_maxDepth = CContext{}.limits().m_maxDepth;
            rejected_text(shallow, "depth limit");
            codecs.insert(codecs.begin(), &format<CText>());
        }
        std::cerr << "cooperative acceptance: dense colony save\n";
        std::vector<std::string> initial;
        for (auto f_ptr : codecs) {
            initial.push_back(encode(*game_ptr, *f_ptr, false));
            std::cout << f_ptr->m_id << " dense save (" << population
                      << " creatures): " << initial.back().size() << " bytes\n";
        }
        std::cerr << "cooperative acceptance: dense colony simulation\n";
        advance(*game_ptr, 2);
        const auto expected = encode(*game_ptr, format<CBinary>(), false, true);
        std::cerr << "cooperative acceptance: dense colony restore and replay\n";
        for (std::size_t i = 0; i < codecs.size(); ++i) {
            std::istringstream input(initial[i]);
            auto restored_ptr = decode<CGame>(input, *codecs[i], false);
            validate(*restored_ptr);
            require(restored_ptr->m_creatures.size() == static_cast<std::size_t>(population),
                    "dense colony population lost");
            for (const auto& member : restored_ptr->m_creatures) {
                const auto& cooperative = dynamic_cast<const CCooperativeCreature&>(*member);
                require(cooperative.m_allies.size() == static_cast<std::size_t>(population - 1),
                        "dense colony edges lost");
                for (const auto& [id, reference] : cooperative.m_allies)
                    require(reference.lock() == restored_ptr->m_creatures.at(id - 1),
                            "dense colony edge has wrong identity");
            }
            advance(*restored_ptr, 2);
            require(encode(*restored_ptr, format<CBinary>(), false, true) == expected,
                    "dense colony replay diverged");
            std::weak_ptr<CCreature> observer_ptr = restored_ptr->m_creatures.front();
            restored_ptr.reset();
            require(observer_ptr.expired(), "dense weak graph retained a world member");
            require(living_types().count(grazer_id) == retained + population,
                    "dense colony reconstruction leaked resources");
        }
    }
    std::cerr << "cooperative acceptance: final resource check\n";
    require(living_types().count(grazer_id) == retained, "dense colony leaked resources");
    std::cout << "ALife cooperative colony PASS (" << MAX_POPULATION << " creatures, "
              << MAX_POPULATION * (MAX_POPULATION - 1) << " weak edges)\n";
}
} // namespace alife
