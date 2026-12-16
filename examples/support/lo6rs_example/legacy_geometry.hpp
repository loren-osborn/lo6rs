/** @file
 * @brief Example-owned historical field projections and indexed geometry adapters.
 */
#pragma once
#include <lo6rs/color.hpp>
#include <lo6rs/reflected_geometry.hpp>
#include <lo6rs/polygon.hpp>
#include <lo6rs/reflection/compatibility.hpp>

namespace lo6rs {
/// Transitional fixed-array property preserving the old point schema, local
/// coordinate constraints and physical encoding. Does not dispatch class policy.
template <ReflectedCoordinate T>
TypedType<CPoint<T>> legacy_point_type(TypedType<T> coordinate_ptr) {
    return make_type<detail::CComponentsType<SemanticKind::POINT, CPoint<T>, T, &CPoint<T>::m_x,
                                             &CPoint<T>::m_y>>(std::move(coordinate_ptr));
}
/// Transitional array-shaped property descriptor for existing color fields.
/// The native value is now a CObject, but the old portable schema and physical
/// array body are unchanged. Use object_type<CColor>() for new reflected fields.
inline TypedType<CColor> legacy_color_type() {
    return make_type<
        detail::CComponentsType<SemanticKind::COLOR, CColor, std::uint8_t, &CColor::m_r,
                                &CColor::m_g, &CColor::m_b, &CColor::m_a>>(
        integer_type<std::uint8_t>(), CColor{});
}

namespace detail {
inline void require_legacy_geometry_metadata(const CObject& object) {
    serialization::CObjectMetadataCoverage::fixedFields().requireSupported(object);
    if (object.definitionObject() || object.GetClassInfo().inspectionOnly())
        throw serialization::CLegacyException(
            "legacy geometry cannot represent inspection-only values");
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
template <ReflectedCoordinate T, class Modern, class Legacy, CPoint<T> Modern::* First,
          CPoint<T> Modern::* Second, CPoint2<T> Legacy::* OldFirst, CPoint2<T> Legacy::* OldSecond>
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
template <ReflectedCoordinate T>
struct CLegacyGeometryProjection<CLine<T>, CLine2<T>>
    : CLegacyPointPairProjection<T, CLine<T>, CLine2<T>, &CLine<T>::m_start, &CLine<T>::m_end,
                                 &CLine2<T>::m_start, &CLine2<T>::m_end> {};
template <ReflectedCoordinate T>
struct CLegacyGeometryProjection<CRectangle<T>, CRect<T>>
    : CLegacyPointPairProjection<T, CRectangle<T>, CRect<T>, &CRectangle<T>::m_first,
                                 &CRectangle<T>::m_second, &CRect<T>::m_first,
                                 &CRect<T>::m_second> {};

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
// Transitional indexed editor and persistence view of reflected polygon storage.
template <ReflectedCoordinate T>
class CLegacyPolygonType final
    : public CCapabilityType<CLegacyPolygonType<T>, CNativeTypeBase<CPolygon<T>>> {
    using Polygon = CPolygon<T>;
    using Point = CPoint<T>;
    using Storage = typename Polygon::Vertices::NativeStorage;
    TypedType<Point> m_pPoint;
    TypedType<Storage> m_pStorage;

    static void requirePreservable(const Polygon& polygon) {
        require_legacy_geometry_metadata(polygon);
        for (const auto& point : polygon.m_vertices.values())
            require_legacy_geometry_metadata(point);
    }
    static Polygon wrap(memory::any value) {
        return Polygon(memory::any_cast<Storage>(std::move(value)));
    }

public:
    explicit CLegacyPolygonType(TypedType<T> coordinate_ptr)
        : m_pPoint(legacy_point_type(std::move(coordinate_ptr))),
          m_pStorage(sequence_type<Point, memory::CAllocator<Point>>(m_pPoint)) {}
    TypeKind kind() const noexcept override {
        return TypeKind::SEQUENCE;
    }
    SemanticKind capSemanticKind() const noexcept {
        return SemanticKind::POLYGON;
    }
    const CType* capElementType() const noexcept {
        return m_pPoint.get();
    }
    bool equals(const CType& rhs) const noexcept override {
        const auto* other_ptr = object_cast<const CLegacyPolygonType>(&rhs);
        return other_ptr && m_pPoint->equals(*other_ptr->m_pPoint);
    }
    std::size_t capElementCount(const void* ptr) const {
        return static_cast<const Polygon*>(ptr)->m_vertices.size();
    }
    const void* capElementAddress(const void* ptr, std::size_t index) const {
        return &static_cast<const Polygon*>(ptr)->m_vertices.values().at(index);
    }
    void* capElementAddress(void* ptr, std::size_t index) const {
        if (index >= capElementCount(ptr))
            throw std::out_of_range("polygon vertex index");
        return &static_cast<Polygon*>(ptr)->m_vertices.at(static_cast<std::int32_t>(index));
    }
    std::vector<memory::any> capElements(const memory::any& value) const {
        const auto& polygon = memory::any_cast<const Polygon&>(value);
        requirePreservable(polygon);
        return m_pStorage->elements(memory::any(polygon.m_vertices.values()));
    }
    memory::any capCompose(const std::vector<memory::any>& values) const {
        return wrap(m_pStorage->compose(values));
    }
    memory::any defaultValue() const override {
        return Polygon{};
    }
    void requireReadReplacement(const void* ptr) const override {
        requirePreservable(*static_cast<const Polygon*>(ptr));
    }
    void validate(const void* ptr) const override {
        const auto& polygon = *static_cast<const Polygon*>(ptr);
        requirePreservable(polygon);
        m_pStorage->validate(&polygon.m_vertices.values());
    }
    void write(std::ostream& out, const void* ptr, const serialization::CFormat& f,
               const serialization::CContext& context) const override {
        const auto& polygon = *static_cast<const Polygon*>(ptr);
        requirePreservable(polygon);
        m_pStorage->write(out, &polygon.m_vertices.values(), f, context);
    }
    memory::any readDefault(std::istream& in, const serialization::CFormat& f,
                            const serialization::CContext& context) const override {
        auto bounded = context;
        bounded.limits().m_maxCollection =
            std::min(context.limits().m_maxCollection, static_cast<std::size_t>(INT32_MAX));
        return wrap(m_pStorage->readDefault(in, f, bounded));
    }
    memory::any readValue(std::istream& in, const void* current_ptr,
                          const serialization::CFormat& f,
                          const serialization::CContext& context) const override {
        if (current_ptr)
            requireReadReplacement(current_ptr);
        return readDefault(in, f, context);
    }
    void read(std::istream& in, void* ptr, const serialization::CFormat& f,
              const serialization::CContext& context) const override {
        this->assignValue(ptr, readValue(in, ptr, f, context));
    }
};
} // namespace detail

/// Transitional polygon view preserving the historical sequence schema and
/// indexed coordinate editing. Prefer ordinary object descriptors with explicit
/// compatibility profiles when the consumer no longer requires this view.
template <ReflectedCoordinate T>
TypedType<CPolygon<T>> legacy_polygon_type(TypedType<T> coordinate_ptr) {
    return make_type<detail::CLegacyPolygonType<T>>(std::move(coordinate_ptr));
}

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
