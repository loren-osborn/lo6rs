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
        source->id = 7;
        source->x = 3;
        source->y = 4;
        source->energy = 34;
        source->age = 8;
        source->thrift = 1;
        auto prey = memory::make_shared<CCreature>();
        auto food = memory::make_shared<CFood>();
        source->creature_target = prey;
        source->food_target = food;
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
                value->id == 7 && value->x == 3 && value->y == 4 && value->energy == 34 &&
                    value->age == 8 && value->thrift == 1 && value->status == source->status &&
                    value->living_type.index() == grazer && value->creature_target.lock() == prey &&
                    value->food_target.lock() == food && value->genericProperties().size() == 1 &&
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
        source->energy = 12;
        require(copy->energy == 34 && destination->energy == 34 &&
                    copy->genericProperties().front().m_value.render() == "42" &&
                    destination->genericProperties().front().m_value.render() == "42",
                "copied state was not independent");
        source.reset();
        require(!source_view.alive() && copy_view.alive() && destination_view.alive() &&
                    living_types().count(grazer) == g + 2,
                "source destruction affected copies");
        CCreature empty;
        *destination = empty;
        require(!destination->living_type && destination->genericProperties().empty() &&
                    destination->creature_target.expired() && destination->food_target.expired() &&
                    destination_view.alive() && living_types().count(grazer) == g + 1,
                "default assignment failed");
    }
    {
        CWall source;
        source.set_type(brittle);
        source.x = 2;
        source.y = 3;
        source.hp = 1;
        CWall copy(source), destination;
        destination.set_type(stone);
        CObjectView view(destination);
        destination = source;
        require(view.alive() && copy.wall_type.index() == brittle &&
                    destination.wall_type.index() == brittle && destination.x == 2 &&
                    destination.y == 3 && destination.hp == 1 &&
                    wall_types().count(brittle) == b + 3 && wall_types().count(stone) == w,
                "wall assignment failed");
        destination.hp = 2;
        require(source.hp == 1 && copy.hp == 1, "wall instance HP was shared");
        destination = CWall{};
        require(!destination.wall_type && wall_types().count(brittle) == b + 2,
                "wall release failed");
    }
    {
        CWallType source;
        source.max_hp = 20;
        source.destructible = true;
        source.passable.emplace_back(scout);
        CWallType copy(source), destination;
        destination.passable.emplace_back(hunter);
        destination = source; // Instantiate the actual assignment, not just a type trait.
        require(destination.max_hp == 20 && destination.destructible &&
                    destination.passable.size() == 1 && destination.passable[0].index() == scout &&
                    copy.passable[0].index() == scout && living_types().count(scout) == s + 3 &&
                    living_types().count(hunter) == h,
                "prototype assignment failed");
        const auto& same = destination;
        destination = same;
        require(living_types().count(scout) == s + 3, "prototype self-assignment leaked retention");
        destination.passable.clear();
        require(copy.passable.size() == 1 && source.passable.size() == 1,
                "prototype collection was shared");
    }
    {
        CGame source;
        source.baseline.title = "Original";
        auto original_wall = memory::make_shared<CWall>();
        original_wall->set_type(brittle);
        source.baseline.terrain.push_back(original_wall);
        source.level = memory::make_shared<CLevel>();
        source.landmark = memory::make_shared<CWall>();
        source.level->terrain.push_back(source.landmark);
        source.creatures.push_back(memory::make_shared<CCreature>());
        source.tracked = source.creatures.front();
        CGame copy(source), destination;
        destination.baseline.terrain.push_back(memory::make_shared<CWall>());
        static_cast<CWall&>(*destination.baseline.terrain.front()).set_type(stone);
        destination = source;
        require(copy.baseline.terrain.front() == original_wall &&
                    destination.baseline.terrain.front() == original_wall &&
                    wall_types().count(brittle) == b + 1 && wall_types().count(stone) == w,
                "baseline assignment failed");
        require(copy.level == source.level && destination.level == source.level &&
                    destination.landmark == source.landmark &&
                    destination.landmark == destination.level->terrain.front() &&
                    destination.creatures.front() == source.creatures.front() &&
                    destination.tracked.lock() == source.tracked.lock(),
                "native copy deep-cloned shared references");
        destination.baseline.terrain.clear();
        destination.baseline.title = "Changed";
        require(source.baseline.terrain.size() == 1 && copy.baseline.terrain.size() == 1 &&
                    copy.baseline.title == "Original" && source.baseline.title == "Original",
                "baseline container/scalar copy was not independent");
    }
    require(living_types().count(grazer) == g && living_types().count(hunter) == h &&
                living_types().count(scout) == s && wall_types().count(stone) == w &&
                wall_types().count(brittle) == b,
            "native object copy leaked prototype retention");
}
} // namespace alife
