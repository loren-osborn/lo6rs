/** @file
 * @brief Named living and wall prototype definitions and retaining resource types.
 */
#pragma once
#include <lo6rs/catalogs.hpp>

namespace alife {
using namespace lo6rs;
using namespace lo6rs::resources;
using namespace lo6rs::serialization;
struct LivingType : CObject {
    bool predator = false;
    int metabolism = 1, reproduction = 32, lifespan = 65;
    LO6RS_DECLARE_CLASS(LivingType, CObject);
};
struct LivingTag {
    using dependencies = CDependencies<>;
};
using LivingTypes = DynamicResourceList<LivingType, LivingTag>;
LivingTypes& living_types();
using LivingRef = CResourceIndex<living_types, true>;
struct WallTag {
    using dependencies = CDependencies<LivingTag>;
};
using PassRef = CResourceIndex<living_types, false, WallTag>;
struct WallType : CObject {
    int max_hp = 100;
    bool destructible = false;
    std::vector<PassRef> passable;
    WallType() = default;
    WallType(const WallType&) = default;
    WallType& operator=(const WallType& other) {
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
    LO6RS_DECLARE_CLASS(WallType, CObject);
};
using WallTypes = StaticResourceList<WallType, WallTag>;
WallTypes& wall_types();
using WallRef = CResourceIndex<wall_types, true>;
void init_prototypes(bool shifted = false);
} // namespace alife
