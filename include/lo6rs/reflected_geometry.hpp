/** @file
 * @brief Reflected line segments and rectangles composed of reflected points.
 */
#pragma once
#include <lo6rs/point.hpp>

namespace lo6rs {
/// Reflected line segment. Endpoint order is significant; no orientation policy.
template <ReflectedCoordinate T> class CLine final : public CObject {
public:
    CPoint<T> m_start, m_end;
    CLine() = default;
    CLine(CPoint<T> start, CPoint<T> end) : m_start(std::move(start)), m_end(std::move(end)) {}
    bool operator==(const CLine& other) const noexcept {
        return m_start == other.m_start && m_end == other.m_end;
    }
    LO6RS_DECLARE_CLASS(CLine, CObject);
    serialization::CSerializationRegistry::Plan
    selectSerialization(unsigned int mode, const serialization::CSerializationRegistry& registry,
                        serialization::CSerializationRegistry::Plan plan_ptr) const override;
};

/// Reflected rectangle defined by two opposing corners. No corner normalization.
template <ReflectedCoordinate T> class CRectangle final : public CObject {
public:
    CPoint<T> m_first, m_second;
    CRectangle() = default;
    CRectangle(CPoint<T> first, CPoint<T> second)
        : m_first(std::move(first)), m_second(std::move(second)) {}
    bool operator==(const CRectangle& other) const noexcept {
        return m_first == other.m_first && m_second == other.m_second;
    }
    LO6RS_DECLARE_CLASS(CRectangle, CObject);
    serialization::CSerializationRegistry::Plan
    selectSerialization(unsigned int mode, const serialization::CSerializationRegistry& registry,
                        serialization::CSerializationRegistry::Plan plan_ptr) const override;
};

namespace detail {
// Ordinary reflected property descriptors; no geometry-specific CType.
template <class Shape, ReflectedCoordinate T>
std::unique_ptr<CNormalClassInfo> point_pair_class(CNormalClassInfo** self_ptr,
                                                   std::string_view name, std::string_view label,
                                                   CName first, CPoint<T> Shape::* first_ptr,
                                                   CName second, CPoint<T> Shape::* second_ptr) {
    const std::string suffix(point_coordinate_name<T>());
    auto builder_ptr = std::make_unique<CNormalClassInfo>(
        self_ptr,
        CName{"lo6rs::" + std::string(name) + "<" + suffix + ">",
              std::string(label) + " (" + suffix + ")"},
        &CObject::GetStaticClassInfo, &Shape::GetStaticClassInfo);
    (void)CPoint<T>::GetStaticClassInfo();
    auto point_ptr = object_type<CPoint<T>>();
    builder_ptr->addProperty(std::move(first), first_ptr, point_ptr);
    builder_ptr->addProperty(std::move(second), second_ptr, point_ptr);
    builder_ptr->template setFactory<Shape>();
    register_native_class(*builder_ptr, true);
    return builder_ptr;
}
// Prepare against the caller's registry, not a process-global cached plan.
// The selected point bodies must be compatible with the outer sequence grammar.
// A full document plan is not an inline body and must reject, never fall back.
template <class Shape, ReflectedCoordinate T>
serialization::CSerializationRegistry::Plan
point_pair_plan(unsigned int mode, const serialization::CSerializationRegistry& registry,
                std::string_view first, std::string_view second) {
    using namespace serialization;
    const auto child_ptr = registry.selectInlineLayout(CPoint<T>{}, mode);
    CReflectedRecordLayout layout(Shape::GetStaticClassInfo());
    switch (mode) {
    case DefaultSerializationTypes::TEXT:
        layout.sequenceFields<CText>()
            .textDynamicExtension()
            .template inlineTextObject<CPoint<T>>(first, *child_ptr)
            .template inlineTextObject<CPoint<T>>(second, *child_ptr);
        return memory::make_shared<const CPreparedSerializationPlan>(layout);
    case DefaultSerializationTypes::BINARY:
        layout.sequenceFields<CBinary>();
        break;
    case DefaultSerializationTypes::WIRE:
        layout.sequenceFields<CWire>();
        break;
    default:
        throw CLegacyException("unsupported default point-pair mode");
    }
    layout.inlineObject<CPoint<T>>(first, *child_ptr)
        .template inlineObject<CPoint<T>>(second, *child_ptr);
    return memory::make_shared<const CPreparedSerializationPlan>(layout);
}
} // namespace detail

template <ReflectedCoordinate T> const CClassInfo& CLine<T>::GetStaticClassInfo() {
    std::lock_guard lock(detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    detail::CNativeClassBuildGuard guard{info_ptr};
    owner_ptr =
        detail::point_pair_class<CLine<T>, T>(&info_ptr, "CLine", "Line", {"m_start", "Start"},
                                              &CLine::m_start, {"m_end", "End"}, &CLine::m_end);
    guard.m_bComplete = true;
    return *info_ptr;
}
template <ReflectedCoordinate T> const CClassInfo& CRectangle<T>::GetStaticClassInfo() {
    std::lock_guard lock(detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    detail::CNativeClassBuildGuard guard{info_ptr};
    owner_ptr = detail::point_pair_class<CRectangle<T>, T>(
        &info_ptr, "CRectangle", "Rectangle", {"m_first", "First"}, &CRectangle::m_first,
        {"m_second", "Second"}, &CRectangle::m_second);
    guard.m_bComplete = true;
    return *info_ptr;
}

template <ReflectedCoordinate T>
serialization::CSerializationRegistry::Plan
CLine<T>::selectSerialization(unsigned int mode,
                              const serialization::CSerializationRegistry& registry,
                              serialization::CSerializationRegistry::Plan plan_ptr) const {
    using Mode = serialization::DefaultSerializationTypes;
    if (mode == Mode::TEXT || mode == Mode::BINARY || mode == Mode::WIRE)
        return detail::point_pair_plan<CLine<T>, T>(mode, registry, "m_start", "m_end");
    return CObject::selectSerialization(mode, registry, std::move(plan_ptr));
}
template <ReflectedCoordinate T>
serialization::CSerializationRegistry::Plan
CRectangle<T>::selectSerialization(unsigned int mode,
                                   const serialization::CSerializationRegistry& registry,
                                   serialization::CSerializationRegistry::Plan plan_ptr) const {
    using Mode = serialization::DefaultSerializationTypes;
    if (mode == Mode::TEXT || mode == Mode::BINARY || mode == Mode::WIRE)
        return detail::point_pair_plan<CRectangle<T>, T>(mode, registry, "m_first", "m_second");
    return CObject::selectSerialization(mode, registry, std::move(plan_ptr));
}
} // namespace lo6rs
