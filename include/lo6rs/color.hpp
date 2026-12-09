/** @file
 * @brief Reflected RGBA color with compact, overridable default representations.
 */
#pragma once
#include <lo6rs/geometry.hpp>
#include <lo6rs/reflection/macros.hpp>
#include <lo6rs/serialization/modes.hpp>

namespace lo6rs {
/// Four independently reflected unsigned eight-bit channels. Color-space policy
/// belongs to the application. Direct Text, Binary and Wire defaults retain the
/// original fixed four-component representation.
class CColor final : public CObject {
public:
    std::uint8_t m_r = 0, m_g = 0, m_b = 0, m_a = 255;
    CColor() = default;
    CColor(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a = 255)
        : m_r(r), m_g(g), m_b(b), m_a(a) {}
    bool operator==(const CColor& other) const noexcept {
        return m_r == other.m_r && m_g == other.m_g && m_b == other.m_b && m_a == other.m_a;
    }
    LO6RS_DECLARE_CLASS(CColor, CObject);
    serialization::CSerializationRegistry::Plan selectSerialization(
        unsigned int mode, const serialization::CSerializationRegistry& registry,
        serialization::CSerializationRegistry::Plan plan_ptr) const override;
};

inline const CClassInfo& CColor::staticClassInfo() {
    static const auto info_ptr = [] {
        auto builder_ptr = std::make_unique<CClassInfo>(CName{"lo6rs::CColor", "Color"},
                                                        &CObject::staticClassInfo());
        builder_ptr->addProperty({"m_r", "Red"}, &CColor::m_r, integer_type<std::uint8_t>());
        builder_ptr->addProperty({"m_g", "Green"}, &CColor::m_g, integer_type<std::uint8_t>());
        builder_ptr->addProperty({"m_b", "Blue"}, &CColor::m_b, integer_type<std::uint8_t>());
        builder_ptr->addProperty({"m_a", "Alpha"}, &CColor::m_a,
                                 integer_type<std::uint8_t>(0, 255, std::uint8_t(255)));
        builder_ptr->setFactory<CColor>();
        detail::register_native_class(*builder_ptr, true);
        return builder_ptr;
    }();
    return *info_ptr;
}
namespace detail {
[[maybe_unused]] inline const auto* const COLOR_REGISTRATION = &CColor::staticClassInfo();
template <class F> serialization::CSerializationRegistry::Plan color_default_plan() {
    using namespace serialization;
    static const auto plan_ptr = [] {
        CReflectedRecordLayout layout(CColor::staticClassInfo());
        auto channel = record_scalar<std::uint8_t, F>();
        layout.sequenceFields<F>().value("m_r", channel).value("m_g", channel)
            .value("m_b", channel).value("m_a", channel);
        if constexpr (std::same_as<F, CText>)
            layout.textDynamicExtension();
        return memory::make_shared<const CCompiledDocumentFormat>(layout);
    }();
    return plan_ptr;
}
} // namespace detail
inline serialization::CSerializationRegistry::Plan CColor::selectSerialization(
    unsigned int mode, const serialization::CSerializationRegistry& registry,
    serialization::CSerializationRegistry::Plan plan_ptr) const {
    using namespace serialization;
    switch (mode) {
    case DefaultSerializationTypes::TEXT:
        return lo6rs::detail::color_default_plan<CText>();
    case DefaultSerializationTypes::BINARY:
        return lo6rs::detail::color_default_plan<CBinary>();
    case DefaultSerializationTypes::WIRE:
        return lo6rs::detail::color_default_plan<CWire>();
    default:
        return CObject::selectSerialization(mode, registry, std::move(plan_ptr));
    }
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
} // namespace lo6rs
