/** @file
 * @brief Level validation, transient terrain views and historical migration.
 */
#include "level.hpp"
#include <unordered_set>

namespace alife {
int cell(const CLevel& level, int x, int y) {
    return y * level.m_width + x;
}
bool inside(const CLevel& level, int x, int y) {
    return x >= 0 && x < level.m_width && y >= 0 && y < level.m_height;
}
void validate_zone(const CLevel& level, const CFertilityZone& zone) {
    const auto& vertices = zone.m_vertices.m_vertices.values();
    require(vertices.size() >= 3 && vertices.size() <= 64 && zone.m_bonus >= 1 &&
                zone.m_bonus <= 12,
            "invalid fertility zone");
    int area = 0;
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        const auto& a = vertices[i];
        const auto& b = vertices[(i + 1) % vertices.size()];
        require(inside(level, a.m_x, a.m_y) && inside(level, b.m_x, b.m_y) && a != b,
                "invalid fertility vertex");
        area += a.m_x * b.m_y - b.m_x * a.m_y;
    }
    require(area != 0, "degenerate fertility polygon");
}
// No allocations for ordinary levels; overlapping zones add up to a bounded
// food supplement. Separate from the solid/single-cell terrain grid.
std::vector<int> fertility(const CLevel& level) {
    std::vector<int> result;
    for (const auto& t : level.m_terrain) {
        auto zone_ptr = dynamic_cast<const CFertilityZone*>(t.get());
        if (!zone_ptr)
            continue;
        if (result.empty())
            result.resize(static_cast<std::size_t>(level.m_width * level.m_height));
        for (int y = 0; y < level.m_height; ++y)
            for (int x = 0; x < level.m_width; ++x)
                if (zone_ptr->contains({x, y})) {
                    auto& value = result[cell(level, x, y)];
                    value = std::min(24, value + zone_ptr->m_bonus);
                }
    }
    return result;
}
Grid grid(const CLevel& level) {
    require(level.m_width >= 8 && level.m_width <= 64 && level.m_height >= 8 &&
                level.m_height <= 64,
            "invalid level dimensions");
    Grid result(static_cast<std::size_t>(level.m_width * level.m_height));
    std::unordered_set<const CFertilityZone*> zones;
    for (const auto& t : level.m_terrain) {
        require(t && inside(level, t->m_x, t->m_y), "invalid terrain coordinate");
        if (auto zone_ptr = dynamic_cast<const CFertilityZone*>(t.get())) {
            validate_zone(level, *zone_ptr);
            require(zones.insert(zone_ptr).second && zones.size() <= 32,
                    "duplicate or too many fertility zones");
            continue;
        }
        if (auto wall_ptr = dynamic_cast<CWall*>(t.get()))
            require(wall_ptr->m_wallType && wall_ptr->m_hp > 0 &&
                        wall_ptr->m_hp <= wall_ptr->m_wallType->m_maxHp,
                    "invalid wall type or HP");
        auto& slot = result[cell(level, t->m_x, t->m_y)];
        require(!slot, "duplicate terrain cell");
        slot = t.get();
    }
    return result;
}
bool open(const Grid& terrain, int index, const LivingRef* type_ptr) {
    if (auto wall_ptr = dynamic_cast<CWall*>(terrain[index]); wall_ptr && type_ptr)
        return wall_ptr->permits(*type_ptr);
    return !terrain[index] || !terrain[index]->solid();
}
void validate(const CLevel& level) {
    auto terrain = grid(level);
    int capacity = 0;
    for (int i = 0; i < static_cast<int>(terrain.size()); ++i)
        capacity += open(terrain, i);
    require(!level.m_title.empty() && level.m_seed != 0 && level.m_grazerStart >= 0 &&
                level.m_hunterStart >= 0 && level.m_hunterStart <= level.m_hunterLimit &&
                level.m_grazerStart + level.m_hunterStart <= std::min(capacity, MAX_POPULATION),
            "invalid initial population or level settings");
}
CBaseline baseline_from(const CLevel& level) {
    CBaseline result;
    static_cast<CLevelSettings&>(result) = level;
    for (const auto& t : level.m_terrain) {
        CTerrainSpec record;
        record.m_x = t->m_x;
        record.m_y = t->m_y;
        if (auto wall_ptr = dynamic_cast<const CWall*>(t.get())) {
            record.m_kind = 0;
            record.m_parameter = wall_ptr->m_hp;
            record.setType(wall_ptr->m_wallType.index());
        } else if (auto food_ptr = dynamic_cast<const CFood*>(t.get())) {
            record.m_kind = 1;
            record.m_parameter = food_ptr->m_nutrition;
        } else if (auto hazard_ptr = dynamic_cast<const CHazard*>(t.get())) {
            record.m_kind = 2;
            record.m_parameter = hazard_ptr->m_damage;
        } else if (auto spring_ptr = dynamic_cast<const CSpring*>(t.get())) {
            record.m_kind = 3;
            record.m_parameter = spring_ptr->m_healing;
        } else
            throw std::runtime_error("unknown terrain kind");
        result.m_terrain.push_back(record);
    }
    return result;
}
std::shared_ptr<CLevel> materialize(const CBaseline& baseline) {
    auto level_ptr = memory::make_shared<CLevel>();
    static_cast<CLevelSettings&>(*level_ptr) = baseline;
    for (const auto& record : baseline.m_terrain) {
        require(record.m_kind >= 0 && record.m_kind <= 3, "invalid terrain kind");
        if (record.m_kind == 0) {
            require(bool(record.m_wallType), "wall requires a prototype");
            auto wall_ptr = place<CWall>(*level_ptr, record.m_x, record.m_y);
            wall_ptr->setType(record.m_wallType.index());
            wall_ptr->m_hp = record.m_parameter;
        } else {
            require(!record.m_wallType && record.m_parameter >= 1 && record.m_parameter <= 30,
                    "invalid non-wall terrain parameter");
            if (record.m_kind == 1)
                place<CFood>(*level_ptr, record.m_x, record.m_y)->m_nutrition = record.m_parameter;
            if (record.m_kind == 2)
                place<CHazard>(*level_ptr, record.m_x, record.m_y)->m_damage = record.m_parameter;
            if (record.m_kind == 3)
                place<CSpring>(*level_ptr, record.m_x, record.m_y)->m_healing = record.m_parameter;
        }
    }
    validate(*level_ptr);
    return level_ptr;
}
} // namespace alife
