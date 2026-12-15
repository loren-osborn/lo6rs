#pragma once
#include <lo6rs/reflection/array.hpp>
#include <lo6rs/reflection/scalar_types.hpp>
#include <lo6rs/reflection/sequence.hpp>
#include <lo6rs/serialization/metadata_coverage.hpp>

namespace lo6rs {
template <class T>
concept Coordinate = (std::integral<T> && !std::same_as<T, bool>) || std::floating_point<T>;
template <Coordinate T> struct CPoint2 {
    T m_x{}, m_y{};
    bool operator==(const CPoint2&) const = default;
};
/// Endpoints of a line segment; coordinates carry their own semantic constraints.
template <Coordinate T> struct CLine2 {
    CPoint2<T> m_start{}, m_end{};
    bool operator==(const CLine2&) const = default;
};
/// Opposing corners. Their order and coordinate orientation are application policy.
template <Coordinate T> struct CRect {
    CPoint2<T> m_first{}, m_second{};
    bool operator==(const CRect&) const = default;
};
/// Legacy lightweight RGBA storage. Prefer CColor for reflected class policy.
struct CRgba8 {
    std::uint8_t m_r = 0, m_g = 0, m_b = 0, m_a = 255;
    bool operator==(const CRgba8&) const = default;
};
} // namespace lo6rs

namespace lo6rs::serialization {
template <Coordinate T, class F>
    requires SerializableIn<T, F>
struct CCodec<CPoint2<T>, F> {
    static void write(std::ostream& s, const CPoint2<T>& v, const CContext& c) {
        CCodec<std::array<T, 2>, F>::write(s, {v.m_x, v.m_y}, c);
    }
    static CPoint2<T> read(std::istream& s, const CContext& c) {
        auto v = CCodec<std::array<T, 2>, F>::read(s, c);
        return {v[0], v[1]};
    }
};
template <Coordinate T, class F>
    requires SerializableIn<CPoint2<T>, F>
struct CCodec<CLine2<T>, F> {
    static void write(std::ostream& s, const CLine2<T>& v, const CContext& c) {
        CCodec<std::array<CPoint2<T>, 2>, F>::write(s, {v.m_start, v.m_end}, c);
    }
    static CLine2<T> read(std::istream& s, const CContext& c) {
        auto v = CCodec<std::array<CPoint2<T>, 2>, F>::read(s, c);
        return {v[0], v[1]};
    }
};
template <Coordinate T, class F>
    requires SerializableIn<CPoint2<T>, F>
struct CCodec<CRect<T>, F> {
    static void write(std::ostream& s, const CRect<T>& v, const CContext& c) {
        CCodec<std::array<CPoint2<T>, 2>, F>::write(s, {v.m_first, v.m_second}, c);
    }
    static CRect<T> read(std::istream& s, const CContext& c) {
        auto v = CCodec<std::array<CPoint2<T>, 2>, F>::read(s, c);
        return {v[0], v[1]};
    }
};
template <class F> struct CCodec<CRgba8, F> {
    static void write(std::ostream& s, const CRgba8& v, const CContext& c) {
        CCodec<std::array<std::uint8_t, 4>, F>::write(s, {v.m_r, v.m_g, v.m_b, v.m_a}, c);
    }
    static CRgba8 read(std::istream& s, const CContext& c) {
        auto v = CCodec<std::array<std::uint8_t, 4>, F>::read(s, c);
        return {v[0], v[1], v[2], v[3]};
    }
};
} // namespace lo6rs::serialization

namespace lo6rs::detail {
// Named native components with the ordinary fixed-array reflection contract.
// Use real pointer-to-member access rather than assuming contiguous layout.
template <SemanticKind Semantic, class D, class T, T D::*... Members>
class CComponentsType final
    : public CCapabilityType<CComponentsType<Semantic, D, T, Members...>, CNativeTypeBase<D>> {
    static constexpr std::size_t COUNT = sizeof...(Members);
    static constexpr std::array<T D::*, COUNT> MEMBERS{Members...};
    TypedType<T> m_pComponent;
    CArrayType<T, COUNT> m_array;
    std::optional<D> m_default;
    static void requireComponentStorage(const D& value) {
        if constexpr (std::derived_from<D, CObject>) {
            serialization::CObjectMetadataCoverage::fixedFields().requireSupported(value);
            if (value.definitionObject())
                throw serialization::CLegacyException("legacy component value is inspection-only");
        } else
            (void)value;
    }
    static std::array<T, COUNT> unpack(const D& value) {
        requireComponentStorage(value);
        return {value.*Members...};
    }
    static D pack(const std::array<T, COUNT>& value) {
        D result{};
        for (std::size_t i = 0; i < COUNT; ++i)
            result.*MEMBERS[i] = value[i];
        return result;
    }

public:
    CComponentsType(TypedType<T> component, std::optional<D> initial = {})
        : m_pComponent(std::move(component)), m_array(m_pComponent), m_default(std::move(initial)) {
        if (m_default)
            validate(&*m_default);
    }
    SemanticKind capSemanticKind() const noexcept {
        return Semantic;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::ARRAY;
    }
    const CType* capElementType() const noexcept {
        return m_pComponent.get();
    }
    bool equals(const CType& rhs) const noexcept override {
        auto p = object_cast<const CComponentsType>(&rhs);
        return p && m_pComponent->equals(*p->m_pComponent) && m_default == p->m_default;
    }
    memory::any defaultValue() const override {
        return m_default ? memory::any(*m_default)
                         : memory::any(pack(m_array.nativeDefaultValue()));
    }
    std::optional<std::size_t> capFixedExtent() const noexcept {
        return COUNT;
    }
    std::size_t capElementCount(const void*) const {
        return COUNT;
    }
    const void* capElementAddress(const void* ptr, std::size_t i) const {
        return &(static_cast<const D*>(ptr)->*MEMBERS.at(i));
    }
    void* capElementAddress(void* ptr, std::size_t i) const {
        return &(static_cast<D*>(ptr)->*MEMBERS.at(i));
    }
    void requireReadReplacement(const void* ptr) const override {
        const auto& value = *static_cast<const D*>(ptr);
        requireComponentStorage(value);
        for (auto member : MEMBERS)
            m_pComponent->requireReadReplacement(&(value.*member));
    }
    void validate(const void* ptr) const override {
        const auto& value = *static_cast<const D*>(ptr);
        requireComponentStorage(value);
        for (auto member : MEMBERS)
            m_pComponent->validate(&(value.*member));
    }
    std::vector<memory::any> capElements(const memory::any& value) const {
        const auto& native = memory::any_cast<const D&>(value);
        requireComponentStorage(native);
        std::vector<memory::any> result;
        result.reserve(COUNT);
        for (auto member : MEMBERS)
            result.push_back(m_pComponent->copyValue(&(native.*member)));
        return result;
    }
    memory::any capCompose(const std::vector<memory::any>& values) const {
        return pack(m_array.nativeCompose(values));
    }
    void write(std::ostream& out, const void* ptr, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        auto values = unpack(*static_cast<const D*>(ptr));
        m_array.write(out, &values, f, c);
    }
    memory::any readDefault(std::istream& in, const serialization::CFormat& f,
                            const serialization::CContext& c) const override {
        return pack(m_array.nativeReadDefault(in, f, c));
    }
    memory::any readValue(std::istream& in, const void* current_ptr,
                          const serialization::CFormat& f,
                          const serialization::CContext& c) const override {
        if (current_ptr)
            requireReadReplacement(current_ptr);
        return readDefault(in, f, c);
    }
    void read(std::istream& in, void* ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        requireReadReplacement(ptr);
        auto value = readDefault(in, f, c);
        this->assignValue(ptr, value);
    }
};
} // namespace lo6rs::detail

namespace lo6rs {
template <Coordinate T> TypedType<CPoint2<T>> point_type(TypedType<T> coordinate) {
    return make_type<detail::CComponentsType<SemanticKind::POINT, CPoint2<T>, T, &CPoint2<T>::m_x,
                                             &CPoint2<T>::m_y>>(std::move(coordinate));
}
template <Coordinate T> TypedType<CLine2<T>> line_type(TypedType<T> coordinate) {
    return make_type<detail::CComponentsType<SemanticKind::LINE, CLine2<T>, CPoint2<T>,
                                             &CLine2<T>::m_start, &CLine2<T>::m_end>>(
        point_type(std::move(coordinate)));
}
template <Coordinate T> TypedType<CRect<T>> rect_type(TypedType<T> coordinate) {
    return make_type<detail::CComponentsType<SemanticKind::RECTANGLE, CRect<T>, CPoint2<T>,
                                             &CRect<T>::m_first, &CRect<T>::m_second>>(
        point_type(std::move(coordinate)));
}
inline TypedType<CRgba8> rgba8_type() {
    return make_type<
        detail::CComponentsType<SemanticKind::COLOR, CRgba8, std::uint8_t, &CRgba8::m_r,
                                &CRgba8::m_g, &CRgba8::m_b, &CRgba8::m_a>>(
        integer_type<std::uint8_t>(), CRgba8{});
}
// Polygon shares sequence storage/encoding but retains its semantic identity. Closure, winding and
// intersection policies belong to the consuming application.
template <Coordinate T, class A = std::allocator<CPoint2<T>>>
TypedType<std::vector<CPoint2<T>, A>> polygon_type(TypedType<T> coordinate) {
    return make_type<CSequenceType<CPoint2<T>, A, SemanticKind::POLYGON>>(
        point_type(std::move(coordinate)));
}
} // namespace lo6rs
