/** @file
 * @brief Fixed-size array descriptors and element-wise reconstruction.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs {
template <class T, std::size_t N>
class CArrayType final
    : public CCapabilityType<CArrayType<T, N>, CNativeTypeBase<std::array<T, N>>> {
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
    Storage nativeDefaultValue() const {
        std::vector<memory::any> values;
        values.reserve(N);
        for (std::size_t i = 0; i < N; ++i)
            values.push_back(m_pElement->defaultValue());
        return nativeCompose(values);
    }
    memory::any defaultValue() const override {
        if constexpr (std::is_copy_constructible_v<T>)
            return nativeDefaultValue();
        else {
            (void)nativeDefaultValue();
            throw std::logic_error("array elements cannot be copied");
        }
    }
    void capVisitResourceReferences(const void* ptr, const ResourceReferenceVisitor& visit) const {
        for (std::size_t i = 0; i < capElementCount(ptr); ++i)
            m_pElement->visitResourceReferences(capElementAddress(ptr, i), visit);
    }
    const CType* capElementType() const noexcept {
        return m_pElement.get();
    }
    bool equals(const CType& r) const noexcept override {
        auto p = object_cast<const CArrayType>(&r);
        return p && m_pElement->equals(*p->m_pElement);
    }
    std::vector<memory::any> capElements(const memory::any& a) const {
        auto& v = memory::any_cast<const Storage&>(a);
        std::vector<memory::any> result;
        auto n = capElementCount(&v);
        result.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
            result.push_back(m_pElement->copyValue(capElementAddress(&v, i)));
        return result;
    }
    Storage nativeCompose(const std::vector<memory::any>& values) const {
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
    memory::any capCompose(const std::vector<memory::any>& values) const {
        if constexpr (std::is_copy_constructible_v<T>)
            return nativeCompose(values);
        else {
            (void)nativeCompose(values);
            throw std::logic_error("array elements cannot be copied");
        }
    }
    std::optional<std::size_t> capFixedExtent() const noexcept {
        return N;
    }
    std::size_t capElementCount(const void*) const {
        return N;
    }
    const void* capElementAddress(const void* ptr, std::size_t i) const {
        return &static_cast<const std::array<T, N>*>(ptr)->at(i);
    }
    void* capElementAddress(void* ptr, std::size_t i) const {
        return &static_cast<std::array<T, N>*>(ptr)->at(i);
    }
    void requireReadReplacement(const void* ptr) const override {
        for (const auto& value : *static_cast<const Storage*>(ptr))
            m_pElement->requireReadReplacement(&value);
    }
    void validate(const void* ptr) const override {
        for (auto& x : *static_cast<const std::array<T, N>*>(ptr))
            m_pElement->validate(&x);
    }
    void write(std::ostream& s, const void* ptr, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        auto child = c.sequenceElement();
        validate(ptr);
        if (N > c.limits().m_maxCollection)
            throw serialization::CLegacyException("collection limit exceeded");
        serialization::detail::sequence_begin(s, f, N, c);
        std::size_t index = 0;
        for (auto& x : *static_cast<const std::array<T, N>*>(ptr)) {
            serialization::detail::sequence_item_begin(s, f, c, index++);
            m_pElement->write(s, &x, f, child);
            serialization::detail::sequence_item_end(s, f, c);
        }
        serialization::detail::sequence_end(s, f, c);
    }
    Storage nativeReadDefault(std::istream& s, const serialization::CFormat& f,
                              const serialization::CContext& c) const {
        auto child = c.sequenceElement();
        if (N > c.limits().m_maxCollection)
            throw serialization::CLegacyException("array size mismatch");
        auto sequence = serialization::detail::sequence_reader(s, f, N, c);
        std::vector<memory::any> values;
        values.reserve(N);
        for (std::size_t i = 0; i < N; ++i) {
            if (!sequence.next())
                throw serialization::CLegacyException("array size mismatch");
            sequence.beginItem();
            values.push_back(m_pElement->readDefault(s, f, child));
            sequence.item();
        }
        sequence.finish();
        return nativeCompose(values);
    }
    memory::any readDefault(std::istream& s, const serialization::CFormat& f,
                            const serialization::CContext& c) const override {
        if constexpr (std::is_copy_constructible_v<T>)
            return nativeReadDefault(s, f, c);
        else {
            (void)nativeReadDefault(s, f, c);
            throw std::logic_error("array elements cannot be copied");
        }
    }
    memory::any readValue(std::istream& s, const void* current_ptr, const serialization::CFormat& f,
                          const serialization::CContext& c) const override {
        if (current_ptr)
            requireReadReplacement(current_ptr);
        return readDefault(s, f, c);
    }
    void restoreValue(void* ptr, const memory::any& value) const override {
        auto& next = memory::any_cast<const std::array<T, N>&>(value);
        for (std::size_t i = 0; i < N; ++i)
            m_pElement->restoreNativeValue(capElementAddress(ptr, i), &next[i]);
    }
    void assignValue(void* ptr, const memory::any& value) const override {
        auto& next = memory::any_cast<const std::array<T, N>&>(value);
        validate(&next);
        auto before = this->copyValue(ptr);
        try {
            for (std::size_t i = 0; i < N; ++i)
                m_pElement->assignNativeValue(capElementAddress(ptr, i), &next[i]);
        } catch (...) {
            restoreValue(ptr, before);
            throw;
        }
    }
    void read(std::istream& s, void* ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        requireReadReplacement(ptr);
        auto value = readDefault(s, f, c);
        assignValue(ptr, value);
    }
};
template <class T, std::size_t N> TypedType<std::array<T, N>> array_type(TypedType<T> e) {
    return make_type<CArrayType<T, N>>(std::move(e));
}
} // namespace lo6rs
