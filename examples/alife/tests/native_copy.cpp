/** @file
 * @brief Native object copy and assignment contracts.
 */
#include "tests/contract_support.hpp"

namespace alife {
// Check the intended native conventions for every concrete ALife object.
template <class... T>
constexpr bool native_object_conventions =
    ((std::is_default_constructible_v<T> && std::is_copy_constructible_v<T> &&
      std::is_copy_assignable_v<T>) &&
     ...);
static_assert(native_object_conventions<CLivingType, CWallType, CTerrain, CWall, CFood, CHazard, CSpring,
                                        CLevelSettings, CTerrainSpec, CBaseline, CLevel, CCreature, CGame,
                                        CCooperativeCreature, CBookmark, CTerrainPreview>);

void test_native_object_copy() {
    const auto grazer = living_types().findCanonicalId("grazer");
    const auto hunter = living_types().findCanonicalId("hunter");
    const auto scout = living_types().findCanonicalId("scout");
    const auto stone = wall_types().findCanonicalId("stone");
    const auto brittle = wall_types().findCanonicalId("brittle");
    const auto g = living_types().count(grazer), h = living_types().count(hunter);
    const auto s = living_types().count(scout), w = wall_types().count(stone);
    const auto b = wall_types().count(brittle);
    {
        auto source = memory::make_shared<CCreature>();
        source->set_type(grazer);
        source->m_id = 7;
        source->m_x = 3;
        source->m_y = 4;
        source->m_energy = 34;
        source->m_age = 8;
        source->m_thrift = 1;
        auto prey = memory::make_shared<CCreature>();
        auto food = memory::make_shared<CFood>();
        source->m_pCreatureTarget = prey;
        source->m_pFoodTarget = food;
        {
            editor::CSession editor;
            editor.select(*source);
            editor.editBitfieldText("status", "behavior", "\"Rest\"");
            editor.addGenericText("Future field", "42");
        }
        CObjectView source_view(*source);
        auto copy = memory::make_shared<CCreature>(*source);
        CObjectView copy_view(*copy);
        require(copy.get() != source.get() && copy->shared_from_this().get() == copy.get() &&
                    living_types().count(grazer) == g + 2,
                "copy identity or retention failed");
        auto destination = memory::make_shared<CCreature>();
        destination->set_type(hunter);
        CObjectView destination_view(*destination);
        std::weak_ptr<CCreature> observer = destination;
        *destination = *source;
        require(living_types().count(grazer) == g + 3 && living_types().count(hunter) == h,
                "assignment did not transfer prototype retention");
        require(destination_view.alive() && &destination_view.get() == destination.get() &&
                    observer.lock() == destination &&
                    destination->shared_from_this().get() == destination.get(),
                "assignment invalidated destination identity");
        for (const auto& value : {copy, destination}) {
            require(
                value->m_id == 7 && value->m_x == 3 && value->m_y == 4 && value->m_energy == 34 &&
                    value->m_age == 8 && value->m_thrift == 1 && value->m_status == source->m_status &&
                    value->m_livingType.index() == grazer && value->m_pCreatureTarget.lock() == prey &&
                    value->m_pFoodTarget.lock() == food && value->genericProperties().size() == 1 &&
                    value->genericProperties().front().m_value.render() == "42",
                "native copy lost state");
        }
        const auto& same = *destination;
        *destination = same;
        require(living_types().count(grazer) == g + 3 && destination_view.alive(),
                "self assignment failed");
        {
            editor::CSession editor;
            editor.select(*source);
            editor.editGenericText("Future field", "99");
        }
        source->m_energy = 12;
        require(copy->m_energy == 34 && destination->m_energy == 34 &&
                    copy->genericProperties().front().m_value.render() == "42" &&
                    destination->genericProperties().front().m_value.render() == "42",
                "copied state was not independent");
        source.reset();
        require(!source_view.alive() && copy_view.alive() && destination_view.alive() &&
                    living_types().count(grazer) == g + 2,
                "source destruction affected copies");
        CCreature empty;
        *destination = empty;
        require(!destination->m_livingType && destination->genericProperties().empty() &&
                    destination->m_pCreatureTarget.expired() && destination->m_pFoodTarget.expired() &&
                    destination_view.alive() && living_types().count(grazer) == g + 1,
                "default assignment failed");
    }
    {
        CWall source;
        source.set_type(brittle);
        source.m_x = 2;
        source.m_y = 3;
        source.m_hp = 1;
        CWall copy(source), destination;
        destination.set_type(stone);
        CObjectView view(destination);
        destination = source;
        require(view.alive() && copy.m_wallType.index() == brittle &&
                    destination.m_wallType.index() == brittle && destination.m_x == 2 &&
                    destination.m_y == 3 && destination.m_hp == 1 &&
                    wall_types().count(brittle) == b + 3 && wall_types().count(stone) == w,
                "wall assignment failed");
        destination.m_hp = 2;
        require(source.m_hp == 1 && copy.m_hp == 1, "wall instance HP was shared");
        destination = CWall{};
        require(!destination.m_wallType && wall_types().count(brittle) == b + 2,
                "wall release failed");
    }
    {
        CWallType source;
        source.m_maxHp = 20;
        source.m_bDestructible = true;
        source.m_passable.emplace_back(scout);
        CWallType copy(source), destination;
        destination.m_passable.emplace_back(hunter);
        destination = source; // Instantiate the actual assignment, not just a type trait.
        require(destination.m_maxHp == 20 && destination.m_bDestructible &&
                    destination.m_passable.size() == 1 && destination.m_passable[0].index() == scout &&
                    copy.m_passable[0].index() == scout && living_types().count(scout) == s + 3 &&
                    living_types().count(hunter) == h,
                "prototype assignment failed");
        const auto& same = destination;
        destination = same;
        require(living_types().count(scout) == s + 3, "prototype self-assignment leaked retention");
        destination.m_passable.clear();
        require(copy.m_passable.size() == 1 && source.m_passable.size() == 1,
                "prototype collection was shared");
    }
    {
        CGame source;
        source.m_baseline.m_title = "Original";
        auto original_wall = memory::make_shared<CWall>();
        original_wall->set_type(brittle);
        source.m_baseline.m_terrain.push_back(original_wall);
        source.m_pLevel = memory::make_shared<CLevel>();
        source.m_pLandmark = memory::make_shared<CWall>();
        source.m_pLevel->m_terrain.push_back(source.m_pLandmark);
        source.m_creatures.push_back(memory::make_shared<CCreature>());
        source.m_pTracked = source.m_creatures.front();
        CGame copy(source), destination;
        destination.m_baseline.m_terrain.push_back(memory::make_shared<CWall>());
        static_cast<CWall&>(*destination.m_baseline.m_terrain.front()).set_type(stone);
        destination = source;
        require(copy.m_baseline.m_terrain.front() == original_wall &&
                    destination.m_baseline.m_terrain.front() == original_wall &&
                    wall_types().count(brittle) == b + 1 && wall_types().count(stone) == w,
                "baseline assignment failed");
        require(copy.m_pLevel == source.m_pLevel && destination.m_pLevel == source.m_pLevel &&
                    destination.m_pLandmark == source.m_pLandmark &&
                    destination.m_pLandmark == destination.m_pLevel->m_terrain.front() &&
                    destination.m_creatures.front() == source.m_creatures.front() &&
                    destination.m_pTracked.lock() == source.m_pTracked.lock(),
                "native copy deep-cloned shared references");
        destination.m_baseline.m_terrain.clear();
        destination.m_baseline.m_title = "Changed";
        require(source.m_baseline.m_terrain.size() == 1 && copy.m_baseline.m_terrain.size() == 1 &&
                    copy.m_baseline.m_title == "Original" && source.m_baseline.m_title == "Original",
                "baseline container/scalar copy was not independent");
    }
    require(living_types().count(grazer) == g && living_types().count(hunter) == h &&
                living_types().count(scout) == s && wall_types().count(stone) == w &&
                wall_types().count(brittle) == b,
            "native object copy leaked prototype retention");
}
} // namespace alife
