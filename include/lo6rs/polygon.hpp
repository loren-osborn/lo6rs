/** @file
 * @brief Reflected polygon vertex lists with independently selected point bodies.
 */
#pragma once
#include <lo6rs/point.hpp>
#include <lo6rs/lists/positional_type.hpp>

namespace lo6rs {
/// A sequence of reflected vertices. No winding, convexity or minimum-cardinality
/// assumption is imposed by the class; application properties can add constraints.
template <ReflectedCoordinate T> class CPolygon final : public CObject {
public:
    using Point = CPoint<T>;
    using Vertices = CVariableList<Point>;
    Vertices m_vertices{object_type<Point>()};
    CPolygon() = default;
    explicit CPolygon(typename Vertices::NativeStorage vertices)
        : m_vertices(object_type<Point>(), std::move(vertices)) {}
    /// Compare geometric coordinates, independently of retained object metadata.
    bool operator==(const CPolygon& other) const noexcept {
        return m_vertices.values() == other.m_vertices.values();
    }
    LO6RS_DECLARE_CLASS(CPolygon, CObject);
    serialization::CSerializationRegistry::Plan
    selectSerialization(unsigned int mode, const serialization::CSerializationRegistry& registry,
                        serialization::CSerializationRegistry::Plan plan_ptr) const override;
};

template <ReflectedCoordinate T> const CClassInfo& CPolygon<T>::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    const std::string suffix(detail::point_coordinate_name<T>());
    auto builder_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr, CName{"lo6rs::CPolygon<" + suffix + ">", "Polygon (" + suffix + ")"},
        &CObject::GetStaticClassInfo, &CPolygon<T>::GetStaticClassInfo);
    (void)Point::GetStaticClassInfo();
    builder_ptr->addProperty({"m_vertices", "Vertices"}, &CPolygon::m_vertices,
                             variable_list_type(object_type<Point>()));
    builder_ptr->template setFactory<CPolygon>();
    detail::register_native_class(*builder_ptr, true);
    owner_ptr = std::move(builder_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
template <ReflectedCoordinate T>
serialization::CSerializationRegistry::Plan
CPolygon<T>::selectSerialization(unsigned int mode,
                                 const serialization::CSerializationRegistry& registry,
                                 serialization::CSerializationRegistry::Plan plan_ptr) const {
    using namespace serialization;
    using Mode = DefaultSerializationTypes;
    if (mode != Mode::TEXT && mode != Mode::BINARY && mode != Mode::WIRE)
        return CObject::selectSerialization(mode, registry, std::move(plan_ptr));
    auto point_ptr = registry.selectInlineLayout(Point{}, mode);
    CReflectedRecordLayout layout(GetStaticClassInfo());
    if (mode == Mode::TEXT) {
        layout.template textListBody<Point>("m_vertices", *point_ptr).textDynamicExtension();
    } else {
        auto count_ptr = mode == Mode::BINARY ? little_endian_index32() : varuint_index();
        layout.template inlineList<Point>("m_vertices", counted_collection(std::move(count_ptr)),
                                          *point_ptr);
    }
    return memory::make_shared<const CPreparedSerializationPlan>(layout);
}
} // namespace lo6rs
