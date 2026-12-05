/** @file
 * @brief Persistent level settings, owning terrain tree and historical level schema.
 */
#pragma once
#include "terrain.hpp"

namespace alife {
struct CLevelSettings : CObject {
    std::string title;
    int width = 32, height = 20;
    int grazer_start = 45, hunter_start = 9, hunter_limit = 18;
    int ambient_food = 2, prey_reward = 23;
    int mutation_rate = 8;
    std::uint32_t seed = 1;
    LO6RS_DECLARE_CLASS(CLevelSettings, CObject);
};
// Historical migration schema only; ordinary levels contain actual terrain objects.
struct CTerrainSpec : CObject {
    int kind = 0, x = 0, y = 0, parameter = 0;
    WallRef wall_type;
    CTerrainSpec() = default;
    CTerrainSpec(const CTerrainSpec&) = default;
    CTerrainSpec& operator=(const CTerrainSpec& other) {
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
    LO6RS_DECLARE_CLASS(CTerrainSpec, CObject);
};
struct CBaseline : CLevelSettings {
    std::vector<CTerrainSpec> terrain;
    LO6RS_DECLARE_CLASS(CBaseline, CLevelSettings);
};
struct CLevel : CLevelSettings {
    std::vector<std::shared_ptr<CTerrain>> terrain;
    CLevel() = default;
    CLevel(int w, int h) {
        width = w;
        height = h;
    }
    LO6RS_DECLARE_CLASS(CLevel, CLevelSettings);
};
struct CLevelAsset {
    std::shared_ptr<const CLevel> data;
};
struct CLevelTag {
    using dependencies = CDependencies<CWallTag, CLivingTag>;
};
using Levels = StaticResourceList<CLevelAsset, CLevelTag>;
Levels& levels();
using LevelRef = CResourceIndex<levels, true>;
} // namespace alife
