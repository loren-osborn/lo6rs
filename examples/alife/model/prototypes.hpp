/** @file
 * @brief Named living and wall prototype definitions and retaining resource types.
 */
#pragma once
#include <lo6rs/catalogs.hpp>

namespace alife {
using namespace lo6rs;
using namespace lo6rs::resources;
using namespace lo6rs::serialization;
struct CLivingType : CObject {
    bool m_bPredator = false;
    int m_metabolism = 1, m_reproduction = 32, m_lifespan = 65;
    LO6RS_DECLARE_CLASS(CLivingType, CObject);
};
struct CLivingTag {
    using dependencies = CDependencies<>;
};
using LivingTypes = DynamicResourceList<CLivingType, CLivingTag>;
LivingTypes& living_types();
using LivingRef = CResourceIndex<living_types, true>;
struct CWallTag {
    using dependencies = CDependencies<CLivingTag>;
};
using PassRef = CResourceIndex<living_types, false, CWallTag>;
struct CWallType : CObject {
    int m_maxHp = 100;
    bool m_bDestructible = false;
    std::vector<PassRef> m_passable;
    CWallType() = default;
    CWallType(const CWallType&) = default;
    CWallType& operator=(const CWallType& other) {
        if (this != &other) {
            // ResourceIndex is copy-constructible, but deliberately not assignable.
            auto replacement = other.m_passable;
            CObject::operator=(other);
            m_maxHp = other.m_maxHp;
            m_bDestructible = other.m_bDestructible;
            m_passable.swap(replacement);
        }
        return *this;
    }
    LO6RS_DECLARE_CLASS(CWallType, CObject);
};
using WallTypes = StaticResourceList<CWallType, CWallTag>;
WallTypes& wall_types();
using WallRef = CResourceIndex<wall_types, true>;
void init_prototypes(bool shifted_bool = false);
} // namespace alife
