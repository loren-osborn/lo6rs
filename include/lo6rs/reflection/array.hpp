/** @file
 * @brief Fixed-size array descriptors and element-wise reconstruction.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs {
template <class T, std::size_t N> class CArrayType final : public NativeType<std::array<T, N>> {
    TypedType<T> element_;
    using Storage = std::array<T, N>;

public:
    explicit CArrayType(TypedType<T> e) : element_(std::move(e)) {
        if (!element_)
            throw std::invalid_argument("null element type");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::array;
    }
    // Typed helpers also serve composite descriptors without boxing the array.
    Storage native_default_value() const {
        std::vector<memory::any> values;
        values.reserve(N);
        for (std::size_t i = 0; i < N; ++i)
            values.push_back(element_->default_value());
        return native_compose(values);
    }
    memory::any default_value() const override {
        if constexpr (std::is_copy_constructible_v<T>)
            return native_default_value();
        else {
            (void)native_default_value();
            throw std::logic_error("array elements cannot be copied");
        }
    }
    void visit_resource_references(const void* p,
                                   const ResourceReferenceVisitor& visit) const override {
        for (std::size_t i = 0; i < element_count(p); ++i)
            element_->visit_resource_references(element_address(p, i), visit);
    }
    const CType* element_type() const noexcept override {
        return element_.get();
    }
    bool equals(const CType& r) const noexcept override {
        auto p = dynamic_cast<const CArrayType*>(&r);
        return p && element_->equals(*p->element_);
    }
    std::vector<memory::any> elements(const memory::any& a) const override {
        auto& v = memory::any_cast<const Storage&>(a);
        std::vector<memory::any> result;
        auto n = element_count(&v);
        result.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
            result.push_back(element_->copy_value(element_address(&v, i)));
        return result;
    }
    Storage native_compose(const std::vector<memory::any>& values) const {
        if (values.size() != N)
            throw std::invalid_argument("array size mismatch");
        if constexpr (std::is_copy_constructible_v<T>) {
            auto make = [&]<std::size_t... I>(std::index_sequence<I...>) {
                return Storage{memory::any_cast<const T&>(values[I])...};
            };
            auto result = make(std::make_index_sequence<N>{});
            validate(&result);
            return result;
        } else
            throw std::logic_error("array elements cannot be copied");
    }
    memory::any compose(const std::vector<memory::any>& values) const override {
        if constexpr (std::is_copy_constructible_v<T>)
            return native_compose(values);
        else {
            (void)native_compose(values);
            throw std::logic_error("array elements cannot be copied");
        }
    }
    std::optional<std::size_t> fixed_extent() const noexcept override {
        return N;
    }
    std::size_t element_count(const void*) const override {
        return N;
    }
    const void* element_address(const void* p, std::size_t i) const override {
        return &static_cast<const std::array<T, N>*>(p)->at(i);
    }
    void* element_address(void* p, std::size_t i) const override {
        return &static_cast<std::array<T, N>*>(p)->at(i);
    }
    void validate(const void* p) const override {
        for (auto& x : *static_cast<const std::array<T, N>*>(p))
            element_->validate(&x);
    }
    void write(std::ostream& s, const void* p, const serialization::Format& f,
               const serialization::Context& c) const override {
        auto child = c.sequence_element();
        validate(p);
        if (N > c.max_collection)
            throw serialization::Error("collection limit exceeded");
        serialization::detail::sequence_begin(s, f, N, c);
        std::size_t index = 0;
        for (auto& x : *static_cast<const std::array<T, N>*>(p)) {
            serialization::detail::sequence_item_begin(s, f, c, index++);
            element_->write(s, &x, f, child);
            serialization::detail::sequence_item_end(s, f, c);
        }
        serialization::detail::sequence_end(s, f, c);
    }
    Storage native_read_default(std::istream& s, const serialization::Format& f,
                                const serialization::Context& c) const {
        auto child = c.sequence_element();
        if (N > c.max_collection)
            throw serialization::Error("array size mismatch");
        auto sequence = serialization::detail::sequence_reader(s, f, N, c);
        std::vector<memory::any> values;
        values.reserve(N);
        for (std::size_t i = 0; i < N; ++i) {
            if (!sequence.next())
                throw serialization::Error("array size mismatch");
            sequence.begin_item();
            values.push_back(element_->read_default(s, f, child));
            sequence.item();
        }
        sequence.finish();
        return native_compose(values);
    }
    memory::any read_default(std::istream& s, const serialization::Format& f,
                             const serialization::Context& c) const override {
        if constexpr (std::is_copy_constructible_v<T>)
            return native_read_default(s, f, c);
        else {
            (void)native_read_default(s, f, c);
            throw std::logic_error("array elements cannot be copied");
        }
    }
    memory::any read_value(std::istream& s, const void*, const serialization::Format& f,
                        const serialization::Context& c) const override {
        return read_default(s, f, c);
    }
    void restore_value(void* p, const memory::any& value) const override {
        auto& next = memory::any_cast<const std::array<T, N>&>(value);
        for (std::size_t i = 0; i < N; ++i)
            element_->restore_value(element_address(p, i), element_->copy_value(&next[i]));
    }
    void assign_value(void* p, const memory::any& value) const override {
        auto& next = memory::any_cast<const std::array<T, N>&>(value);
        validate(&next);
        auto before = this->copy_value(p);
        try {
            for (std::size_t i = 0; i < N; ++i)
                element_->assign_value(element_address(p, i), element_->copy_value(&next[i]));
        } catch (...) {
            restore_value(p, before);
            throw;
        }
    }
    void read(std::istream& s, void* p, const serialization::Format& f,
              const serialization::Context& c) const override {
        auto value = read_default(s, f, c);
        assign_value(p, value);
    }
};
template <class T, std::size_t N> TypedType<std::array<T, N>> array_type(TypedType<T> e) {
    return make_type<CArrayType<T, N>>(std::move(e));
}
} // namespace lo6rs
