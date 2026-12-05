/** @file
 * @brief Fixed-size array descriptors and element-wise reconstruction.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs {
template <class T, std::size_t N> class CArrayType final : public CNativeType<std::array<T, N>> {
    TypedType<T> m_pElement;
    using Storage = std::array<T, N>;

public:
    explicit CArrayType(TypedType<T> e) : m_pElement(std::move(e)) {
        if (!m_pElement)
            throw std::invalid_argument("null element type");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::ARRAY;
    }
    // Typed helpers also serve composite descriptors without boxing the array.
    Storage native_default_value() const {
        std::vector<memory::any> values;
        values.reserve(N);
        for (std::size_t i = 0; i < N; ++i)
            values.push_back(m_pElement->defaultValue());
        return native_compose(values);
    }
    memory::any defaultValue() const override {
        if constexpr (std::is_copy_constructible_v<T>)
            return native_default_value();
        else {
            (void)native_default_value();
            throw std::logic_error("array elements cannot be copied");
        }
    }
    void visitResourceReferences(const void* pP,
                                   const ResourceReferenceVisitor& visit) const override {
        for (std::size_t i = 0; i < elementCount(pP); ++i)
            m_pElement->visitResourceReferences(elementAddress(pP, i), visit);
    }
    const CType* elementType() const noexcept override {
        return m_pElement.get();
    }
    bool equals(const CType& r) const noexcept override {
        auto p = dynamic_cast<const CArrayType*>(&r);
        return p && m_pElement->equals(*p->m_pElement);
    }
    std::vector<memory::any> elements(const memory::any& a) const override {
        auto& v = memory::any_cast<const Storage&>(a);
        std::vector<memory::any> result;
        auto n = elementCount(&v);
        result.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
            result.push_back(m_pElement->copyValue(elementAddress(&v, i)));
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
    std::optional<std::size_t> fixedExtent() const noexcept override {
        return N;
    }
    std::size_t elementCount(const void*) const override {
        return N;
    }
    const void* elementAddress(const void* pP, std::size_t i) const override {
        return &static_cast<const std::array<T, N>*>(pP)->at(i);
    }
    void* elementAddress(void* pP, std::size_t i) const override {
        return &static_cast<std::array<T, N>*>(pP)->at(i);
    }
    void validate(const void* pP) const override {
        for (auto& x : *static_cast<const std::array<T, N>*>(pP))
            m_pElement->validate(&x);
    }
    void write(std::ostream& s, const void* pP, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        auto child = c.sequence_element();
        validate(pP);
        if (N > c.max_collection)
            throw serialization::CError("collection limit exceeded");
        serialization::detail::sequence_begin(s, f, N, c);
        std::size_t index = 0;
        for (auto& x : *static_cast<const std::array<T, N>*>(pP)) {
            serialization::detail::sequence_item_begin(s, f, c, index++);
            m_pElement->write(s, &x, f, child);
            serialization::detail::sequence_item_end(s, f, c);
        }
        serialization::detail::sequence_end(s, f, c);
    }
    Storage native_read_default(std::istream& s, const serialization::CFormat& f,
                                const serialization::CContext& c) const {
        auto child = c.sequence_element();
        if (N > c.max_collection)
            throw serialization::CError("array size mismatch");
        auto sequence = serialization::detail::sequence_reader(s, f, N, c);
        std::vector<memory::any> values;
        values.reserve(N);
        for (std::size_t i = 0; i < N; ++i) {
            if (!sequence.next())
                throw serialization::CError("array size mismatch");
            sequence.begin_item();
            values.push_back(m_pElement->readDefault(s, f, child));
            sequence.item();
        }
        sequence.finish();
        return native_compose(values);
    }
    memory::any readDefault(std::istream& s, const serialization::CFormat& f,
                             const serialization::CContext& c) const override {
        if constexpr (std::is_copy_constructible_v<T>)
            return native_read_default(s, f, c);
        else {
            (void)native_read_default(s, f, c);
            throw std::logic_error("array elements cannot be copied");
        }
    }
    memory::any readValue(std::istream& s, const void*, const serialization::CFormat& f,
                           const serialization::CContext& c) const override {
        return readDefault(s, f, c);
    }
    void restoreValue(void* pP, const memory::any& value) const override {
        auto& next = memory::any_cast<const std::array<T, N>&>(value);
        for (std::size_t i = 0; i < N; ++i)
            m_pElement->restoreNativeValue(elementAddress(pP, i), &next[i]);
    }
    void assignValue(void* pP, const memory::any& value) const override {
        auto& next = memory::any_cast<const std::array<T, N>&>(value);
        validate(&next);
        auto before = this->copyValue(pP);
        try {
            for (std::size_t i = 0; i < N; ++i)
                m_pElement->assignNativeValue(elementAddress(pP, i), &next[i]);
        } catch (...) {
            restoreValue(pP, before);
            throw;
        }
    }
    void read(std::istream& s, void* pP, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        auto value = readDefault(s, f, c);
        assignValue(pP, value);
    }
};
template <class T, std::size_t N> TypedType<std::array<T, N>> array_type(TypedType<T> e) {
    return make_type<CArrayType<T, N>>(std::move(e));
}
} // namespace lo6rs
