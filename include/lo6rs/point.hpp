/** @file
 * @brief Reflected two-dimensional points and compact default representations.
 */
#pragma once
#include <lo6rs/geometry.hpp>
#include <lo6rs/reflection/macros.hpp>
#include <lo6rs/serialization/modes.hpp>

namespace lo6rs {
/// Portable coordinate specializations. Other native arithmetic coordinates
/// remain available through CPoint2.
template <class T>
concept ReflectedCoordinate = std::same_as<T, std::int8_t> || std::same_as<T, std::uint8_t> ||
    std::same_as<T, std::int16_t> || std::same_as<T, std::uint16_t> ||
    std::same_as<T, std::int32_t> || std::same_as<T, std::uint32_t> ||
    std::same_as<T, std::int64_t> || std::same_as<T, std::uint64_t> ||
    std::same_as<T, float> || std::same_as<T, double>;
namespace detail {
template <ReflectedCoordinate T> constexpr std::string_view point_coordinate_name() {
    if constexpr (std::same_as<T, std::int8_t>) return "std::int8_t";
    else if constexpr (std::same_as<T, std::uint8_t>) return "std::uint8_t";
    else if constexpr (std::same_as<T, std::int16_t>) return "std::int16_t";
    else if constexpr (std::same_as<T, std::uint16_t>) return "std::uint16_t";
    else if constexpr (std::same_as<T, std::int32_t>) return "std::int32_t";
    else if constexpr (std::same_as<T, std::uint32_t>) return "std::uint32_t";
    else if constexpr (std::same_as<T, std::int64_t>) return "std::int64_t";
    else if constexpr (std::same_as<T, std::uint64_t>) return "std::uint64_t";
    else if constexpr (std::same_as<T, float>) return "float";
    else return "double";
}
template <ReflectedCoordinate T> TypedType<T> point_coordinate_type() {
    if constexpr (std::integral<T>) return integer_type<T>();
    else return float_type<T>();
}
} // namespace detail

/// Reflected Cartesian coordinate pair. Equality compares coordinates, not metadata.
/// Register desired specializations during application bootstrap by calling
/// staticClassInfo() before reading a document that names them.
template <ReflectedCoordinate T> class CPoint final : public CObject {
public:
    T m_x{}, m_y{};
    CPoint() = default;
    CPoint(T x, T y) : m_x(x), m_y(y) {}
    bool operator==(const CPoint& other) const noexcept {
        return m_x == other.m_x && m_y == other.m_y;
    }
    LO6RS_DECLARE_CLASS(CPoint, CObject);
    serialization::CSerializationRegistry::Plan selectSerialization(
        unsigned int mode, const serialization::CSerializationRegistry& registry,
        serialization::CSerializationRegistry::Plan plan_ptr) const override;
};

template <ReflectedCoordinate T> const CClassInfo& CPoint<T>::staticClassInfo() {
    static const auto info_ptr = [] {
        const std::string suffix(detail::point_coordinate_name<T>());
        auto builder_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::CPoint<" + suffix + ">", "Point (" + suffix + ")"},
            &CObject::staticClassInfo());
        auto coordinate_ptr = detail::point_coordinate_type<T>();
        builder_ptr->addProperty({"m_x", "X"}, &CPoint::m_x, coordinate_ptr);
        builder_ptr->addProperty({"m_y", "Y"}, &CPoint::m_y, coordinate_ptr);
        builder_ptr->template setFactory<CPoint>();
        detail::register_native_class(*builder_ptr, true);
        return builder_ptr;
    }();
    return *info_ptr;
}
namespace detail {
template <ReflectedCoordinate T, class F>
serialization::CSerializationRegistry::Plan point_default_plan() {
    using namespace serialization;
    static const auto plan_ptr = [] {
        CReflectedRecordLayout layout(CPoint<T>::staticClassInfo());
        auto coordinate = record_scalar<T, F>();
        layout.sequenceFields<F>().value("m_x", coordinate).value("m_y", coordinate);
        if constexpr (std::same_as<F, CText>)
            layout.textDynamicExtension();
        return memory::make_shared<const CCompiledDocumentFormat>(layout);
    }();
    return plan_ptr;
}
} // namespace detail

template <ReflectedCoordinate T>
serialization::CSerializationRegistry::Plan CPoint<T>::selectSerialization(
    unsigned int mode, const serialization::CSerializationRegistry& registry,
    serialization::CSerializationRegistry::Plan plan_ptr) const {
    using namespace serialization;
    switch (mode) {
    case DefaultSerializationTypes::TEXT:
        return lo6rs::detail::point_default_plan<T, CText>();
    case DefaultSerializationTypes::BINARY:
        return lo6rs::detail::point_default_plan<T, CBinary>();
    case DefaultSerializationTypes::WIRE:
        return lo6rs::detail::point_default_plan<T, CWire>();
    default:
        return CObject::selectSerialization(mode, registry, std::move(plan_ptr));
    }
}
/// Transitional fixed-array property preserving the old point schema, local
/// coordinate constraints and physical encoding. Does not dispatch class policy.
template <ReflectedCoordinate T> TypedType<CPoint<T>> legacy_point_type(TypedType<T> coordinate_ptr) {
    return make_type<detail::CComponentsType<SemanticKind::POINT, CPoint<T>, T,
        &CPoint<T>::m_x, &CPoint<T>::m_y>>(std::move(coordinate_ptr));
}
} // namespace lo6rs
