/** @file
 * @brief Persistent level settings, owning terrain tree and historical level schema.
 */
#pragma once
#include "terrain.hpp"

namespace alife {
struct CLevelSettings : CObject {
    std::string m_title;
    int m_width = 32, m_height = 20;
    int m_grazerStart = 45, m_hunterStart = 9, m_hunterLimit = 18;
    int m_ambientFood = 2, m_preyReward = 23;
    int m_mutationRate = 8;
    std::uint32_t m_seed = 1;
    LO6RS_DECLARE_CLASS(CLevelSettings, CObject);
};
// Historical migration schema only; ordinary levels contain actual terrain objects.
struct CTerrainSpec : CObject {
    int m_kind = 0, m_x = 0, m_y = 0, m_parameter = 0;
    WallRef m_wallType;
    CTerrainSpec() = default;
    CTerrainSpec(const CTerrainSpec&) = default;
    CTerrainSpec& operator=(const CTerrainSpec& other) {
        if (this != &other) {
            LO6RS_SET_RESOURCE(m_wallType, other.m_wallType.index());
            CObject::operator=(other);
            m_kind = other.m_kind;
            m_x = other.m_x;
            m_y = other.m_y;
            m_parameter = other.m_parameter;
        }
        return *this;
    }
    void set_type(int index) {
        LO6RS_SET_RESOURCE(m_wallType, index);
    }
    LO6RS_DECLARE_CLASS(CTerrainSpec, CObject);
};
struct CBaseline : CLevelSettings {
    std::vector<CTerrainSpec> m_terrain;
    LO6RS_DECLARE_CLASS(CBaseline, CLevelSettings);
};
struct CLevel : CLevelSettings {
    std::vector<std::shared_ptr<CTerrain>> m_terrain;
    CLevel() = default;
    CLevel(int w, int h) {
        m_width = w;
        m_height = h;
    }
    LO6RS_DECLARE_CLASS(CLevel, CLevelSettings);
};
struct CLevelAsset {
    std::shared_ptr<const CLevel> m_pData;
};
struct CLevelTag {
    using dependencies = CDependencies<CWallTag, CLivingTag>;
};
using Levels = StaticResourceList<CLevelAsset, CLevelTag>;
Levels& levels();
using LevelRef = CResourceIndex<levels, true>;
} // namespace alife
