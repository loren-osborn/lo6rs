/** @file
 * @brief Persistent level settings, owning terrain tree and historical level schema.
 */
#pragma once
#include "terrain.hpp"

namespace alife {
struct LevelSettings : CObject {
    std::string title;
    int width = 32, height = 20;
    int grazer_start = 45, hunter_start = 9, hunter_limit = 18;
    int ambient_food = 2, prey_reward = 23;
    int mutation_rate = 8;
    std::uint32_t seed = 1;
    LO6RS_DECLARE_CLASS(LevelSettings, CObject);
};
// Historical migration schema only; ordinary levels contain actual terrain objects.
struct TerrainSpec : CObject {
    int kind = 0, x = 0, y = 0, parameter = 0;
    WallRef wall_type;
    TerrainSpec() = default;
    TerrainSpec(const TerrainSpec&) = default;
    TerrainSpec& operator=(const TerrainSpec& other) {
        if (this != &other) {
            LO6RS_SET_RESOURCE(wall_type, other.wall_type.index());
            CObject::operator=(other);
            kind = other.kind;
            x = other.x;
            y = other.y;
            parameter = other.parameter;
        }
        return *this;
    }
    void set_type(int index) {
        LO6RS_SET_RESOURCE(wall_type, index);
    }
    LO6RS_DECLARE_CLASS(TerrainSpec, CObject);
};
struct Baseline : LevelSettings {
    std::vector<TerrainSpec> terrain;
    LO6RS_DECLARE_CLASS(Baseline, LevelSettings);
};
struct Level : LevelSettings {
    std::vector<std::shared_ptr<Terrain>> terrain;
    Level() = default;
    Level(int w, int h) {
        width = w;
        height = h;
    }
    LO6RS_DECLARE_CLASS(Level, LevelSettings);
};
struct LevelAsset {
    std::shared_ptr<const Level> data;
};
struct LevelTag {
    using dependencies = CDependencies<WallTag, LivingTag>;
};
using Levels = StaticResourceList<LevelAsset, LevelTag>;
Levels& levels();
using LevelRef = CResourceIndex<levels, true>;
} // namespace alife
