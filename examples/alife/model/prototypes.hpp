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
    bool predator = false;
    int metabolism = 1, reproduction = 32, lifespan = 65;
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
    int max_hp = 100;
    bool destructible = false;
    std::vector<PassRef> passable;
    CWallType() = default;
    CWallType(const CWallType&) = default;
    CWallType& operator=(const CWallType& other) {
        if (this != &other) {
            // ResourceIndex is copy-constructible, but deliberately not assignable.
            auto replacement = other.passable;
            CObject::operator=(other);
            max_hp = other.max_hp;
            destructible = other.destructible;
            passable.swap(replacement);
        }
        return *this;
    }
    LO6RS_DECLARE_CLASS(CWallType, CObject);
};
using WallTypes = StaticResourceList<CWallType, CWallTag>;
WallTypes& wall_types();
using WallRef = CResourceIndex<wall_types, true>;
void init_prototypes(bool shifted = false);
} // namespace alife
