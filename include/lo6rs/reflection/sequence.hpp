/** @file
 * @brief Variable-length sequence descriptors.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs {
template <class T, class A = std::allocator<T>>
    requires(!std::same_as<T, bool>) && std::default_initializable<A> &&
            (std::allocator_traits<A>::is_always_equal::value || memory::is_pmr_allocator<A, T>)
class CSequenceType final : public CNativeType<std::vector<T, A>> {
    TypedType<T> m_pElement;

public:
    explicit CSequenceType(TypedType<T> e) : m_pElement(std::move(e)) {
        if (!m_pElement)
            throw std::invalid_argument("null element type");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::SEQUENCE;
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
        auto p = dynamic_cast<const CSequenceType*>(&r);
        return p && m_pElement->equals(*p->m_pElement);
    }
    std::vector<memory::any> elements(const memory::any& a) const override {
        using Storage = std::vector<T, A>;
        auto& v = memory::any_cast<const Storage&>(a);
        std::vector<memory::any> result;
        auto n = elementCount(&v);
        result.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
            result.push_back(m_pElement->copyValue(elementAddress(&v, i)));
        return result;
    }
    memory::any compose(const std::vector<memory::any>& values) const override {
        using Storage = std::vector<T, A>;
        Storage result = [] {
            if constexpr (memory::is_pmr_allocator<A, T>)
                return Storage(memory::resource());
            else
                return Storage{};
        }();
        result.reserve(values.size());
        for (auto& value : values) {
            auto& v = memory::any_cast<const T&>(value);
            m_pElement->validate(&v);
            result.push_back(v);
        }
        return result;
    }
    std::size_t elementCount(const void* pP) const override {
        return static_cast<const std::vector<T, A>*>(pP)->size();
    }
    const void* elementAddress(const void* pP, std::size_t i) const override {
        return &static_cast<const std::vector<T, A>*>(pP)->at(i);
    }
    void* elementAddress(void* pP, std::size_t i) const override {
        return &static_cast<std::vector<T, A>*>(pP)->at(i);
    }
    void validate(const void* pP) const override {
        for (auto& x : *static_cast<const std::vector<T, A>*>(pP))
            m_pElement->validate(&x);
    }
    void write(std::ostream& s, const void* pP, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        auto child = c.sequence_element();
        validate(pP);
        auto& v = *static_cast<const std::vector<T, A>*>(pP);
        if (v.size() > c.max_collection)
            throw serialization::CError("collection limit exceeded");
        serialization::detail::sequence_begin(s, f, v.size(), c);
        std::size_t index = 0;
        for (auto& x : v) {
            serialization::detail::sequence_item_begin(s, f, c, index++);
            m_pElement->write(s, &x, f, child);
            serialization::detail::sequence_item_end(s, f, c);
        }
        serialization::detail::sequence_end(s, f, c);
    }
    void read(std::istream& s, void* pP, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        auto child = c.sequence_element();
        auto sequence = serialization::detail::sequence_reader(s, f, c.max_collection, c);
        auto& target = *static_cast<std::vector<T, A>*>(pP);
        std::vector<T, A> next(target.get_allocator());
        next.reserve(sequence.reserve_hint());
        while (sequence.next()) {
            sequence.begin_item();
            next.emplace_back(memory::any_cast<T>(m_pElement->readDefault(s, f, child)));
            sequence.item();
        }
        sequence.finish();
        validate(&next);
        target.swap(next);
    }
};
template <class T, class A = std::allocator<T>>
    requires(!std::same_as<T, bool>) && std::default_initializable<A> &&
            (std::allocator_traits<A>::is_always_equal::value || memory::is_pmr_allocator<A, T>)
TypedType<std::vector<T, A>> sequence_type(TypedType<T> e) {
    return make_type<CSequenceType<T, A>>(std::move(e));
}
} // namespace lo6rs
