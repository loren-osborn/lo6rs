/** @file
 * @brief Variable-length sequence descriptors.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs {
template <class T, class A = std::allocator<T>, SemanticKind Semantic = SemanticKind::NONE>
    requires(!std::same_as<T, bool>) && std::default_initializable<A> &&
            (std::allocator_traits<A>::is_always_equal::value || memory::is_pmr_allocator<A, T>)
class CSequenceType final
    : public CCapabilityType<CSequenceType<T, A, Semantic>, CNativeTypeBase<std::vector<T, A>>> {
    TypedType<T> m_pElement;

public:
    explicit CSequenceType(TypedType<T> e) : m_pElement(std::move(e)) {
        if (!m_pElement)
            throw std::invalid_argument("null element type");
    }
    SemanticKind capSemanticKind() const noexcept
        requires(Semantic != SemanticKind::NONE)
    {
        return Semantic;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::SEQUENCE;
    }
    void capVisitResourceReferences(const void* ptr, const ResourceReferenceVisitor& visit) const {
        for (std::size_t i = 0; i < capElementCount(ptr); ++i)
            m_pElement->visitResourceReferences(capElementAddress(ptr, i), visit);
    }
    const CType* capElementType() const noexcept {
        return m_pElement.get();
    }
    bool equals(const CType& r) const noexcept override {
        auto p = object_cast<const CSequenceType>(&r);
        return p && m_pElement->equals(*p->m_pElement);
    }
    std::vector<memory::any> capElements(const memory::any& a) const {
        using Storage = std::vector<T, A>;
        auto& v = memory::any_cast<const Storage&>(a);
        std::vector<memory::any> result;
        auto n = capElementCount(&v);
        result.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
            result.push_back(m_pElement->copyValue(capElementAddress(&v, i)));
        return result;
    }
    memory::any capCompose(const std::vector<memory::any>& values) const {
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
    std::size_t capElementCount(const void* ptr) const {
        return static_cast<const std::vector<T, A>*>(ptr)->size();
    }
    const void* capElementAddress(const void* ptr, std::size_t i) const {
        return &static_cast<const std::vector<T, A>*>(ptr)->at(i);
    }
    void* capElementAddress(void* ptr, std::size_t i) const {
        return &static_cast<std::vector<T, A>*>(ptr)->at(i);
    }
    void requireReadReplacement(const void* ptr) const override {
        for (const auto& value : *static_cast<const std::vector<T, A>*>(ptr))
            m_pElement->requireReadReplacement(&value);
    }
    void validate(const void* ptr) const override {
        for (auto& x : *static_cast<const std::vector<T, A>*>(ptr))
            m_pElement->validate(&x);
    }
    void write(std::ostream& s, const void* ptr, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        auto child = c.sequenceElement();
        validate(ptr);
        auto& v = *static_cast<const std::vector<T, A>*>(ptr);
        if (v.size() > c.limits().m_maxCollection)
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
    void read(std::istream& s, void* ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        requireReadReplacement(ptr);
        auto child = c.sequenceElement();
        auto sequence = serialization::detail::sequence_reader(s, f, c.limits().m_maxCollection, c);
        auto& target = *static_cast<std::vector<T, A>*>(ptr);
        std::vector<T, A> next(target.get_allocator());
        next.reserve(sequence.reserveHint());
        while (sequence.next()) {
            sequence.beginItem();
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
