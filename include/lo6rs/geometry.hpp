#pragma once
#include <lo6rs/reflection/sequence.hpp>

namespace lo6rs {
template <class T>
concept Coordinate = (std::integral<T> && !std::same_as<T, bool>) || std::floating_point<T>;
template <Coordinate T> struct CPoint2 {
    T m_x{}, m_y{};
    bool operator==(const CPoint2&) const = default;
};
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
template <class D, class T, T D::*... Members> class CComponentsType final : public CNativeType<D> {
    static constexpr std::size_t COUNT = sizeof...(Members);
    static constexpr std::array<T D::*, COUNT> MEMBERS{Members...};
    TypedType<T> m_pComponent;
    CArrayType<T, COUNT> m_array;
    std::optional<D> m_default;
    static std::array<T, COUNT> unpack(const D& value) {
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
    TypeKind kind() const noexcept override {
        return TypeKind::ARRAY;
    }
    const CType* elementType() const noexcept override {
        return m_pComponent.get();
    }
    bool equals(const CType& rhs) const noexcept override {
        auto p = dynamic_cast<const CComponentsType*>(&rhs);
        return p && m_pComponent->equals(*p->m_pComponent) && m_default == p->m_default;
    }
    memory::any defaultValue() const override {
        return m_default ? memory::any(*m_default)
                         : memory::any(pack(m_array.nativeDefaultValue()));
    }
    std::optional<std::size_t> fixedExtent() const noexcept override {
        return COUNT;
    }
    std::size_t elementCount(const void*) const override {
        return COUNT;
    }
    const void* elementAddress(const void* p_ptr, std::size_t i) const override {
        return &(static_cast<const D*>(p_ptr)->*MEMBERS.at(i));
    }
    void* elementAddress(void* p_ptr, std::size_t i) const override {
        return &(static_cast<D*>(p_ptr)->*MEMBERS.at(i));
    }
    void validate(const void* p_ptr) const override {
        for (auto member : MEMBERS)
            m_pComponent->validate(&(static_cast<const D*>(p_ptr)->*member));
    }
    std::vector<memory::any> elements(const memory::any& value) const override {
        const auto& native = memory::any_cast<const D&>(value);
        std::vector<memory::any> result;
        result.reserve(COUNT);
        for (auto member : MEMBERS)
            result.push_back(m_pComponent->copyValue(&(native.*member)));
        return result;
    }
    memory::any compose(const std::vector<memory::any>& values) const override {
        return pack(m_array.nativeCompose(values));
    }
    void write(std::ostream& out, const void* p_ptr, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        auto values = unpack(*static_cast<const D*>(p_ptr));
        m_array.write(out, &values, f, c);
    }
    memory::any readDefault(std::istream& in, const serialization::CFormat& f,
                            const serialization::CContext& c) const override {
        return pack(m_array.nativeReadDefault(in, f, c));
    }
    memory::any readValue(std::istream& in, const void*, const serialization::CFormat& f,
                          const serialization::CContext& c) const override {
        return readDefault(in, f, c);
    }
    void read(std::istream& in, void* p_ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        auto value = readDefault(in, f, c);
        this->assignValue(p_ptr, value);
    }
};
} // namespace lo6rs::detail

namespace lo6rs {
template <Coordinate T> TypedType<CPoint2<T>> point_type(TypedType<T> coordinate) {
    return make_type<detail::CComponentsType<CPoint2<T>, T, &CPoint2<T>::m_x, &CPoint2<T>::m_y>>(
        std::move(coordinate));
}
inline TypedType<CRgba8> rgba8_type() {
    return make_type<detail::CComponentsType<CRgba8, std::uint8_t, &CRgba8::m_r, &CRgba8::m_g,
                                             &CRgba8::m_b, &CRgba8::m_a>>(
        integer_type<std::uint8_t>(), CRgba8{});
}
// Polygon is an ordinary ordered vertex sequence. Closure, winding and
// intersection policies belong to the consuming application.
template <Coordinate T, class A = std::allocator<CPoint2<T>>>
TypedType<std::vector<CPoint2<T>, A>> polygon_type(TypedType<T> coordinate) {
    return sequence_type<CPoint2<T>, A>(point_type(std::move(coordinate)));
}
} // namespace lo6rs
