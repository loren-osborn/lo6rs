/** @file
 * @brief Polymorphic cell and polygon terrain values.
 */
#pragma once
#include "prototypes.hpp"
#include <lo6rs/polygon.hpp>

namespace alife {
struct CTerrain : CObject {
    int m_x = 0, m_y = 0;
    virtual char glyph() const {
        return '?';
    }
    virtual int effect() const {
        return 0;
    }
    virtual bool solid() const {
        return false;
    }
    LO6RS_DECLARE_CLASS(CTerrain, CObject);
};
struct CWall : CTerrain {
    WallRef m_wallType;
    int m_hp = 100;
    CWall() = default;
    CWall(const CWall&) = default;
    CWall& operator=(const CWall& other) {
        if (this != &other) {
            setType(other.m_wallType.index());
            CTerrain::operator=(other);
            m_hp = other.m_hp;
        }
        return *this;
    }
    void setType(int index) {
        LO6RS_SET_RESOURCE(m_wallType, index);
    }
    bool solid() const override {
        return !m_wallType || !m_wallType->m_bDestructible || m_hp > 0;
    }
    bool permits(const LivingRef& type) const {
        return !solid() ||
               (m_wallType && type &&
                std::any_of(m_wallType->m_passable.begin(), m_wallType->m_passable.end(),
                            [&](const auto& ref) { return ref.index() == type.index(); }));
    }
    char glyph() const override {
        return !solid()                                        ? '.'
               : m_wallType && m_wallType->m_bDestructible     ? '%'
               : m_wallType && !m_wallType->m_passable.empty() ? '='
                                                               : '#';
    }
    LO6RS_DECLARE_CLASS(CWall, CTerrain);
};
struct CFood : CTerrain {
    int m_nutrition = 9;
    int effect() const override {
        return m_nutrition;
    }
    char glyph() const override {
        return '+';
    }
    LO6RS_DECLARE_CLASS(CFood, CTerrain);
};
// Area terrain coexists with ordinary cell terrain. The polygon uses cell
// coordinates, implicit closure, and includes its boundary.
struct CFertilityZone : CTerrain {
    CPolygon<int> m_vertices{{{1, 1}, {5, 1}, {5, 5}, {1, 5}}};
    int m_bonus = 3;
    bool contains(CPoint2<int> point) const {
        const auto& vertices = m_vertices.m_vertices.values();
        if (vertices.size() < 3)
            return false;
        bool inside_bool = false;
        for (std::size_t i = 0, j = vertices.size() - 1; i < vertices.size(); j = i++) {
            const auto& a = vertices[j];
            const auto& b = vertices[i];
            const auto cross =
                (b.m_x - a.m_x) * (point.m_y - a.m_y) - (b.m_y - a.m_y) * (point.m_x - a.m_x);
            if (cross == 0 && point.m_x >= std::min(a.m_x, b.m_x) &&
                point.m_x <= std::max(a.m_x, b.m_x) && point.m_y >= std::min(a.m_y, b.m_y) &&
                point.m_y <= std::max(a.m_y, b.m_y))
                return true;
            if ((a.m_y > point.m_y) != (b.m_y > point.m_y) && ((cross > 0) == (b.m_y > a.m_y)))
                inside_bool = !inside_bool;
        }
        return inside_bool;
    }
    LO6RS_DECLARE_CLASS(CFertilityZone, CTerrain);
};
struct CHazard : CTerrain {
    int m_damage = 5;
    int effect() const override {
        return -m_damage;
    }
    char glyph() const override {
        return '!';
    }
    LO6RS_DECLARE_CLASS(CHazard, CTerrain);
};
struct CSpring : CTerrain {
    int m_healing = 3;
    int effect() const override {
        return m_healing;
    }
    char glyph() const override {
        return '~';
    }
    LO6RS_DECLARE_CLASS(CSpring, CTerrain);
};
} // namespace alife
