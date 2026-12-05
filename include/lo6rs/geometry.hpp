#pragma once
#include <lo6rs/reflection/sequence.hpp>

namespace lo6rs {
template <class T>
concept Coordinate = (std::integral<T> && !std::same_as<T, bool>) || std::floating_point<T>;
template <Coordinate T> struct CPoint2 {
    T x{}, y{};
    bool operator==(const CPoint2&) const = default;
};
struct CRgba8 {
    std::uint8_t r = 0, g = 0, b = 0, a = 255;
    bool operator==(const CRgba8&) const = default;
};
} // namespace lo6rs

namespace lo6rs::serialization {
template <Coordinate T, class F>
    requires SerializableIn<T, F>
struct Codec<CPoint2<T>, F> {
    static void write(std::ostream& s, const CPoint2<T>& v, const Context& c) {
        Codec<std::array<T, 2>, F>::write(s, {v.x, v.y}, c);
    }
    static CPoint2<T> read(std::istream& s, const Context& c) {
        auto v = Codec<std::array<T, 2>, F>::read(s, c);
        return {v[0], v[1]};
    }
};
template <class F> struct Codec<CRgba8, F> {
    static void write(std::ostream& s, const CRgba8& v, const Context& c) {
        Codec<std::array<std::uint8_t, 4>, F>::write(s, {v.r, v.g, v.b, v.a}, c);
    }
    static CRgba8 read(std::istream& s, const Context& c) {
        auto v = Codec<std::array<std::uint8_t, 4>, F>::read(s, c);
        return {v[0], v[1], v[2], v[3]};
    }
};
} // namespace lo6rs::serialization

namespace lo6rs::detail {
// Named native components with the ordinary fixed-array reflection contract.
// Use real pointer-to-member access rather than assuming contiguous layout.
template <class D, class T, T D::*... Members> class CComponentsType final : public CNativeType<D> {
    static constexpr std::size_t count = sizeof...(Members);
    static constexpr std::array<T D::*, count> members{Members...};
    TypedType<T> component_;
    CArrayType<T, count> array_;
    std::optional<D> default_;
    static std::array<T, count> unpack(const D& value) {
        return {value.*Members...};
    }
    static D pack(const std::array<T, count>& value) {
        D result{};
        for (std::size_t i = 0; i < count; ++i)
            result.*members[i] = value[i];
        return result;
    }

public:
    CComponentsType(TypedType<T> component, std::optional<D> initial = {})
        : component_(std::move(component)), array_(component_), default_(std::move(initial)) {
        if (default_)
            validate(&*default_);
    }
    TypeKind kind() const noexcept override {
        return TypeKind::array;
    }
    const CType* element_type() const noexcept override {
        return component_.get();
    }
    bool equals(const CType& rhs) const noexcept override {
        auto p = dynamic_cast<const CComponentsType*>(&rhs);
        return p && component_->equals(*p->component_) && default_ == p->default_;
    }
    memory::any default_value() const override {
        return default_ ? memory::any(*default_) : memory::any(pack(array_.native_default_value()));
    }
    std::optional<std::size_t> fixed_extent() const noexcept override {
        return count;
    }
    std::size_t element_count(const void*) const override {
        return count;
    }
    const void* element_address(const void* p, std::size_t i) const override {
        return &(static_cast<const D*>(p)->*members.at(i));
    }
    void* element_address(void* p, std::size_t i) const override {
        return &(static_cast<D*>(p)->*members.at(i));
    }
    void validate(const void* p) const override {
        for (auto member : members)
            component_->validate(&(static_cast<const D*>(p)->*member));
    }
    std::vector<memory::any> elements(const memory::any& value) const override {
        const auto& native = memory::any_cast<const D&>(value);
        std::vector<memory::any> result;
        result.reserve(count);
        for (auto member : members)
            result.push_back(component_->copy_value(&(native.*member)));
        return result;
    }
    memory::any compose(const std::vector<memory::any>& values) const override {
        return pack(array_.native_compose(values));
    }
    void write(std::ostream& out, const void* p, const serialization::Format& f,
               const serialization::Context& c) const override {
        auto values = unpack(*static_cast<const D*>(p));
        array_.write(out, &values, f, c);
    }
    memory::any read_default(std::istream& in, const serialization::Format& f,
                             const serialization::Context& c) const override {
        return pack(array_.native_read_default(in, f, c));
    }
    memory::any read_value(std::istream& in, const void*, const serialization::Format& f,
                           const serialization::Context& c) const override {
        return read_default(in, f, c);
    }
    void read(std::istream& in, void* p, const serialization::Format& f,
              const serialization::Context& c) const override {
        auto value = read_default(in, f, c);
        this->assign_value(p, value);
    }
};
} // namespace lo6rs::detail

namespace lo6rs {
template <Coordinate T> TypedType<CPoint2<T>> point_type(TypedType<T> coordinate) {
    return make_type<detail::CComponentsType<CPoint2<T>, T, &CPoint2<T>::x, &CPoint2<T>::y>>(
        std::move(coordinate));
}
inline TypedType<CRgba8> rgba8_type() {
    return make_type<
        detail::CComponentsType<CRgba8, std::uint8_t, &CRgba8::r, &CRgba8::g, &CRgba8::b, &CRgba8::a>>(
        integer_type<std::uint8_t>(), CRgba8{});
}
// Polygon is an ordinary ordered vertex sequence. Closure, winding and
// intersection policies belong to the consuming application.
template <Coordinate T, class A = std::allocator<CPoint2<T>>>
TypedType<std::vector<CPoint2<T>, A>> polygon_type(TypedType<T> coordinate) {
    return sequence_type<CPoint2<T>, A>(point_type(std::move(coordinate)));
}
} // namespace lo6rs
