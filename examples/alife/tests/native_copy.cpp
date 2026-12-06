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
static_assert(
    native_object_conventions<CLivingType, CWallType, CTerrain, CWall, CFood, CHazard, CSpring,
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
        auto source_ptr = memory::make_shared<CCreature>();
        source_ptr->setType(grazer);
        source_ptr->m_id = 7;
        source_ptr->m_x = 3;
        source_ptr->m_y = 4;
        source_ptr->m_energy = 34;
        source_ptr->m_age = 8;
        source_ptr->m_thrift = 1;
        auto prey_ptr = memory::make_shared<CCreature>();
        auto food_ptr = memory::make_shared<CFood>();
        source_ptr->m_pCreatureTarget = prey_ptr;
        source_ptr->m_pFoodTarget = food_ptr;
        {
            editor::CSession editor;
            editor.select(*source_ptr);
            editor.editBitfieldText("status", "behavior", "\"Rest\"");
            editor.addGenericText("Future field", "42");
        }
        CObjectView source_view(*source_ptr);
        auto copy_ptr = memory::make_shared<CCreature>(*source_ptr);
        CObjectView copy_view(*copy_ptr);
        require(copy_ptr.get() != source_ptr.get() &&
                    copy_ptr->shared_from_this().get() == copy_ptr.get() &&
                    living_types().count(grazer) == g + 2,
                "copy identity or retention failed");
        auto destination_ptr = memory::make_shared<CCreature>();
        destination_ptr->setType(hunter);
        CObjectView destination_view(*destination_ptr);
        std::weak_ptr<CCreature> observer_ptr = destination_ptr;
        *destination_ptr = *source_ptr;
        require(living_types().count(grazer) == g + 3 && living_types().count(hunter) == h,
                "assignment did not transfer prototype retention");
        require(destination_view.alive() && &destination_view.get() == destination_ptr.get() &&
                    observer_ptr.lock() == destination_ptr &&
                    destination_ptr->shared_from_this().get() == destination_ptr.get(),
                "assignment invalidated destination identity");
        for (const auto& value : {copy_ptr, destination_ptr}) {
            require(value->m_id == 7 && value->m_x == 3 && value->m_y == 4 &&
                        value->m_energy == 34 && value->m_age == 8 && value->m_thrift == 1 &&
                        value->m_status == source_ptr->m_status &&
                        value->m_livingType.index() == grazer &&
                        value->m_pCreatureTarget.lock() == prey_ptr &&
                        value->m_pFoodTarget.lock() == food_ptr &&
                        value->genericProperties().size() == 1 &&
                        value->genericProperties().front().m_value.render() == "42",
                    "native copy lost state");
        }
        const auto& same = *destination_ptr;
        *destination_ptr = same;
        require(living_types().count(grazer) == g + 3 && destination_view.alive(),
                "self assignment failed");
        {
            editor::CSession editor;
            editor.select(*source_ptr);
            editor.editGenericText("Future field", "99");
        }
        source_ptr->m_energy = 12;
        require(copy_ptr->m_energy == 34 && destination_ptr->m_energy == 34 &&
                    copy_ptr->genericProperties().front().m_value.render() == "42" &&
                    destination_ptr->genericProperties().front().m_value.render() == "42",
                "copied state was not independent");
        source_ptr.reset();
        require(!source_view.alive() && copy_view.alive() && destination_view.alive() &&
                    living_types().count(grazer) == g + 2,
                "source destruction affected copies");
        CCreature empty;
        *destination_ptr = empty;
        require(!destination_ptr->m_livingType && destination_ptr->genericProperties().empty() &&
                    destination_ptr->m_pCreatureTarget.expired() &&
                    destination_ptr->m_pFoodTarget.expired() && destination_view.alive() &&
                    living_types().count(grazer) == g + 1,
                "default assignment failed");
    }
    {
        CWall source;
        source.setType(brittle);
        source.m_x = 2;
        source.m_y = 3;
        source.m_hp = 1;
        CWall copy(source), destination;
        destination.setType(stone);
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
                    destination.m_passable.size() == 1 &&
                    destination.m_passable[0].index() == scout &&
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
        auto original_wall_ptr = memory::make_shared<CWall>();
        original_wall_ptr->setType(brittle);
        source.m_baseline.m_terrain.push_back(original_wall_ptr);
        source.m_pLevel = memory::make_shared<CLevel>();
        source.m_pLandmark = memory::make_shared<CWall>();
        source.m_pLevel->m_terrain.push_back(source.m_pLandmark);
        source.m_creatures.push_back(memory::make_shared<CCreature>());
        source.m_pTracked = source.m_creatures.front();
        CGame copy(source), destination;
        destination.m_baseline.m_terrain.push_back(memory::make_shared<CWall>());
        static_cast<CWall&>(*destination.m_baseline.m_terrain.front()).setType(stone);
        destination = source;
        require(copy.m_baseline.m_terrain.front() == original_wall_ptr &&
                    destination.m_baseline.m_terrain.front() == original_wall_ptr &&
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
                    copy.m_baseline.m_title == "Original" &&
                    source.m_baseline.m_title == "Original",
                "baseline container/scalar copy was not independent");
    }
    require(living_types().count(grazer) == g && living_types().count(hunter) == h &&
                living_types().count(scout) == s && wall_types().count(stone) == w &&
                wall_types().count(brittle) == b,
            "native object copy leaked prototype retention");
}
} // namespace alife
