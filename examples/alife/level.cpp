/** @file
 * @brief Level validation, transient terrain views and historical migration.
 */
#include "level.hpp"
#include <unordered_set>

namespace alife {
int cell(const CLevel& level, int x, int y) {
    return y * level.width + x;
}
bool inside(const CLevel& level, int x, int y) {
    return x >= 0 && x < level.width && y >= 0 && y < level.height;
}
void validate_zone(const CLevel& level, const CFertilityZone& zone) {
    require(zone.vertices.size() >= 3 && zone.vertices.size() <= 64 && zone.bonus >= 1 &&
                zone.bonus <= 12,
            "invalid fertility zone");
    int area = 0;
    for (std::size_t i = 0; i < zone.vertices.size(); ++i) {
        const auto& a = zone.vertices[i];
        const auto& b = zone.vertices[(i + 1) % zone.vertices.size()];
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
    for (const auto& t : level.terrain) {
        auto zone = dynamic_cast<const CFertilityZone*>(t.get());
        if (!zone)
            continue;
        if (result.empty())
            result.resize(static_cast<std::size_t>(level.width * level.height));
        for (int y = 0; y < level.height; ++y)
            for (int x = 0; x < level.width; ++x)
                if (zone->contains({x, y})) {
                    auto& value = result[cell(level, x, y)];
                    value = std::min(24, value + zone->bonus);
                }
    }
    return result;
}
Grid grid(const CLevel& level) {
    require(level.width >= 8 && level.width <= 64 && level.height >= 8 && level.height <= 64,
            "invalid level dimensions");
    Grid result(static_cast<std::size_t>(level.width * level.height));
    std::unordered_set<const CFertilityZone*> zones;
    for (const auto& t : level.terrain) {
        require(t && inside(level, t->x, t->y), "invalid terrain coordinate");
        if (auto zone = dynamic_cast<const CFertilityZone*>(t.get())) {
            validate_zone(level, *zone);
            require(zones.insert(zone).second && zones.size() <= 32,
                    "duplicate or too many fertility zones");
            continue;
        }
        if (auto wall = dynamic_cast<CWall*>(t.get()))
            require(wall->wall_type && wall->hp > 0 && wall->hp <= wall->wall_type->max_hp,
                    "invalid wall type or HP");
        auto& slot = result[cell(level, t->x, t->y)];
        require(!slot, "duplicate terrain cell");
        slot = t.get();
    }
    return result;
}
bool open(const Grid& terrain, int index, const LivingRef* type) {
    if (auto wall = dynamic_cast<CWall*>(terrain[index]); wall && type)
        return wall->permits(*type);
    return !terrain[index] || !terrain[index]->solid();
}
void validate(const CLevel& level) {
    auto terrain = grid(level);
    int capacity = 0;
    for (int i = 0; i < static_cast<int>(terrain.size()); ++i)
        capacity += open(terrain, i);
    require(!level.title.empty() && level.seed != 0 && level.grazer_start >= 0 &&
                level.hunter_start >= 0 && level.hunter_start <= level.hunter_limit &&
                level.grazer_start + level.hunter_start <= std::min(capacity, max_population),
            "invalid initial population or level settings");
}
CBaseline baseline_from(const CLevel& level) {
    CBaseline result;
    static_cast<CLevelSettings&>(result) = level;
    for (const auto& t : level.terrain) {
        CTerrainSpec record;
        record.x = t->x;
        record.y = t->y;
        if (auto wall = dynamic_cast<const CWall*>(t.get())) {
            record.kind = 0;
            record.parameter = wall->hp;
            record.set_type(wall->wall_type.index());
        } else if (auto food = dynamic_cast<const CFood*>(t.get())) {
            record.kind = 1;
            record.parameter = food->nutrition;
        } else if (auto hazard = dynamic_cast<const CHazard*>(t.get())) {
            record.kind = 2;
            record.parameter = hazard->damage;
        } else if (auto spring = dynamic_cast<const CSpring*>(t.get())) {
            record.kind = 3;
            record.parameter = spring->healing;
        } else
            throw std::runtime_error("unknown terrain kind");
        result.terrain.push_back(record);
    }
    return result;
}
std::shared_ptr<CLevel> materialize(const CBaseline& baseline) {
    auto level = memory::make_shared<CLevel>();
    static_cast<CLevelSettings&>(*level) = baseline;
    for (const auto& record : baseline.terrain) {
        require(record.kind >= 0 && record.kind <= 3, "invalid terrain kind");
        if (record.kind == 0) {
            require(bool(record.wall_type), "wall requires a prototype");
            auto wall = place<CWall>(*level, record.x, record.y);
            wall->set_type(record.wall_type.index());
            wall->hp = record.parameter;
        } else {
            require(!record.wall_type && record.parameter >= 1 && record.parameter <= 30,
                    "invalid non-wall terrain parameter");
            if (record.kind == 1)
                place<CFood>(*level, record.x, record.y)->nutrition = record.parameter;
            if (record.kind == 2)
                place<CHazard>(*level, record.x, record.y)->damage = record.parameter;
            if (record.kind == 3)
                place<CSpring>(*level, record.x, record.y)->healing = record.parameter;
        }
    }
    validate(*level);
    return level;
}
} // namespace alife
