/** @file
 * @brief Explicit historical field projections for modern reflected geometry.
 */
#pragma once
#include <lo6rs/color.hpp>
#include <lo6rs/reflected_geometry.hpp>
#include <lo6rs/polygon.hpp>
#include <lo6rs/reflection/compatibility.hpp>

namespace lo6rs {
namespace detail {
inline void require_legacy_geometry_metadata(const CObject& object) {
    serialization::CObjectMetadataCoverage::fixedFields().requireSupported(object);
    if (object.definitionObject() || object.classInfo().inspectionOnly())
        throw serialization::CError("legacy geometry cannot represent inspection-only values");
}

// The historical CType, not the projection, specifies the physical grammar,
// schema, scalar constraints and sequence limits. These are value conversions.
template <class Modern, class Legacy> struct CLegacyGeometryProjection;

template <ReflectedCoordinate T> struct CLegacyGeometryProjection<CPoint<T>, CPoint2<T>> {
    static void requirePreservable(const CPoint<T>& point) {
        require_legacy_geometry_metadata(point);
    }
    static CPoint2<T> project(const CPoint<T>& point) {
        requirePreservable(point);
        return {point.m_x, point.m_y};
    }
    static CPoint<T> reconstruct(const CPoint2<T>& point) {
        return {point.m_x, point.m_y};
    }
};

template <> struct CLegacyGeometryProjection<CColor, CRgba8> {
    static void requirePreservable(const CColor& color) {
        require_legacy_geometry_metadata(color);
    }
    static CRgba8 project(const CColor& color) {
        requirePreservable(color);
        return {color.m_r, color.m_g, color.m_b, color.m_a};
    }
    static CColor reconstruct(const CRgba8& color) {
        return {color.m_r, color.m_g, color.m_b, color.m_a};
    }
};

// Reuse the point projection for any historical pair of endpoints.
template <ReflectedCoordinate T, class Modern, class Legacy,
          CPoint<T> Modern::* First, CPoint<T> Modern::* Second,
          CPoint2<T> Legacy::* OldFirst, CPoint2<T> Legacy::* OldSecond>
struct CLegacyPointPairProjection {
    using Point = CLegacyGeometryProjection<CPoint<T>, CPoint2<T>>;
    static void requirePreservable(const Modern& shape) {
        require_legacy_geometry_metadata(shape);
        Point::requirePreservable(shape.*First);
        Point::requirePreservable(shape.*Second);
    }
    static Legacy project(const Modern& shape) {
        requirePreservable(shape);
        return {Point::project(shape.*First), Point::project(shape.*Second)};
    }
    static Modern reconstruct(const Legacy& shape) {
        return {Point::reconstruct(shape.*OldFirst), Point::reconstruct(shape.*OldSecond)};
    }
};
template <ReflectedCoordinate T> struct CLegacyGeometryProjection<CLine<T>, CLine2<T>>
    : CLegacyPointPairProjection<T, CLine<T>, CLine2<T>, &CLine<T>::m_start, &CLine<T>::m_end,
                                 &CLine2<T>::m_start, &CLine2<T>::m_end> {};
template <ReflectedCoordinate T> struct CLegacyGeometryProjection<CRectangle<T>, CRect<T>>
    : CLegacyPointPairProjection<T, CRectangle<T>, CRect<T>, &CRectangle<T>::m_first,
                                 &CRectangle<T>::m_second, &CRect<T>::m_first, &CRect<T>::m_second> {};

template <ReflectedCoordinate T, class A>
struct CLegacyGeometryProjection<CPolygon<T>, std::vector<CPoint2<T>, A>> {
    using Point = CLegacyGeometryProjection<CPoint<T>, CPoint2<T>>;
    using Legacy = std::vector<CPoint2<T>, A>;
    static void requirePreservable(const CPolygon<T>& polygon) {
        require_legacy_geometry_metadata(polygon);
        for (const auto& point : polygon.m_vertices.values())
            Point::requirePreservable(point);
    }
    static Legacy project(const CPolygon<T>& polygon) {
        requirePreservable(polygon);
        Legacy result;
        result.reserve(polygon.m_vertices.size());
        for (const auto& point : polygon.m_vertices.values())
            result.push_back(Point::project(point));
        return result;
    }
    static CPolygon<T> reconstruct(const Legacy& vertices) {
        typename CPolygon<T>::Vertices::NativeStorage result;
        result.reserve(vertices.size());
        for (const auto& point : vertices)
            result.push_back(Point::reconstruct(point));
        return CPolygon<T>(std::move(result));
    }
};

template <class Modern, class Legacy>
struct CLegacyGeometryProjection<std::optional<Modern>, std::optional<Legacy>> {
    using Element = CLegacyGeometryProjection<Modern, Legacy>;
    static void requirePreservable(const std::optional<Modern>& value) {
        if (value)
            Element::requirePreservable(*value);
    }
    static std::optional<Legacy> project(const std::optional<Modern>& value) {
        if (!value)
            return std::nullopt;
        return Element::project(*value);
    }
    static std::optional<Modern> reconstruct(const std::optional<Legacy>& value) {
        if (!value)
            return std::nullopt;
        return Element::reconstruct(*value);
    }
};

template <class Modern, class Legacy, class A, class B>
struct CLegacyGeometryProjection<std::vector<Modern, A>, std::vector<Legacy, B>> {
    using Element = CLegacyGeometryProjection<Modern, Legacy>;
    using ModernList = std::vector<Modern, A>;
    using LegacyList = std::vector<Legacy, B>;
    static void requirePreservable(const ModernList& values) {
        for (const auto& value : values)
            Element::requirePreservable(value);
    }
    static LegacyList project(const ModernList& values) {
        LegacyList result;
        result.reserve(values.size());
        for (const auto& value : values)
            result.push_back(Element::project(value));
        return result;
    }
    static ModernList reconstruct(const LegacyList& values) {
        ModernList result;
        result.reserve(values.size());
        for (const auto& value : values)
            result.push_back(Element::reconstruct(value));
        return result;
    }
};
} // namespace detail

/// An explicitly selected compatibility field. The native member remains an
/// ordinary reflected object (or collection of objects). The historical
/// descriptor governs its serialized field schema and value constraints.
/// Existing unrepresented nested metadata rejects on replacement as on write;
/// the enclosing reflected read transaction rolls back all registered fields.
/// No class policy is inferred from legacy bytes, and no fallback is performed.
template <class Owner, class Modern, class Legacy>
CSerializedField legacy_geometry_field(std::string human, Modern Owner::* member_ptr,
                                       TypedType<Legacy> historical_ptr) {
    using Projection = detail::CLegacyGeometryProjection<Modern, Legacy>;
    return CSerializedField::adapt<Owner, Legacy>(
        std::move(human), std::move(historical_ptr),
        [member_ptr](const Owner& owner) { return Projection::project(owner.*member_ptr); },
        [member_ptr](Owner& owner, Legacy value) {
            Projection::requirePreservable(owner.*member_ptr);
            owner.*member_ptr = Projection::reconstruct(value);
        });
}
} // namespace lo6rs
