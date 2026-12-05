/** @file
 * @brief Polymorphic cell and polygon terrain values.
 */
#pragma once
#include "prototypes.hpp"
#include <lo6rs/geometry.hpp>

namespace alife {
struct Terrain : CObject {
    int x = 0, y = 0;
    virtual char glyph() const {
        return '?';
    }
    virtual int effect() const {
        return 0;
    }
    virtual bool solid() const {
        return false;
    }
    LO6RS_DECLARE_CLASS(Terrain, CObject);
};
struct Wall : Terrain {
    WallRef wall_type;
    int hp = 100;
    Wall() = default;
    Wall(const Wall&) = default;
    Wall& operator=(const Wall& other) {
        if (this != &other) {
            set_type(other.wall_type.index());
            Terrain::operator=(other);
            hp = other.hp;
        }
        return *this;
    }
    void set_type(int index) {
        LO6RS_SET_RESOURCE(wall_type, index);
    }
    bool solid() const override {
        return !wall_type || !wall_type->destructible || hp > 0;
    }
    bool permits(const LivingRef& type) const {
        return !solid() ||
               (wall_type && type &&
                std::any_of(wall_type->passable.begin(), wall_type->passable.end(),
                            [&](const auto& ref) { return ref.index() == type.index(); }));
    }
    char glyph() const override {
        return !solid()                                    ? '.'
               : wall_type && wall_type->destructible      ? '%'
               : wall_type && !wall_type->passable.empty() ? '='
                                                           : '#';
    }
    LO6RS_DECLARE_CLASS(Wall, Terrain);
};
struct Food : Terrain {
    int nutrition = 9;
    int effect() const override {
        return nutrition;
    }
    char glyph() const override {
        return '+';
    }
    LO6RS_DECLARE_CLASS(Food, Terrain);
};
// Area terrain coexists with ordinary cell terrain. The polygon uses cell
// coordinates, implicit closure, and includes its boundary.
struct FertilityZone : Terrain {
    std::vector<CPoint2<int>> vertices{{1, 1}, {5, 1}, {5, 5}, {1, 5}};
    int bonus = 3;
    bool contains(CPoint2<int> point) const {
        if (vertices.size() < 3)
            return false;
        bool inside = false;
        for (std::size_t i = 0, j = vertices.size() - 1; i < vertices.size(); j = i++) {
            const auto& a = vertices[j];
            const auto& b = vertices[i];
            const auto cross = (b.x - a.x) * (point.y - a.y) - (b.y - a.y) * (point.x - a.x);
            if (cross == 0 && point.x >= std::min(a.x, b.x) && point.x <= std::max(a.x, b.x) &&
                point.y >= std::min(a.y, b.y) && point.y <= std::max(a.y, b.y))
                return true;
            if ((a.y > point.y) != (b.y > point.y) && ((cross > 0) == (b.y > a.y)))
                inside = !inside;
        }
        return inside;
    }
    LO6RS_DECLARE_CLASS(FertilityZone, Terrain);
};
struct Hazard : Terrain {
    int damage = 5;
    int effect() const override {
        return -damage;
    }
    char glyph() const override {
        return '!';
    }
    LO6RS_DECLARE_CLASS(Hazard, Terrain);
};
struct Spring : Terrain {
    int healing = 3;
    int effect() const override {
        return healing;
    }
    char glyph() const override {
        return '~';
    }
    LO6RS_DECLARE_CLASS(Spring, Terrain);
};
} // namespace alife
