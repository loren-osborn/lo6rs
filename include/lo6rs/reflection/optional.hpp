/** @file
 * @brief Optional native values and compositional reconstruction.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs {
template <class T> class COptionalType final : public CNativeType<std::optional<T>> {
    TypedType<T> m_pElement;
    using Value = std::optional<T>;

public:
    explicit COptionalType(TypedType<T> e) : m_pElement(std::move(e)) {
        if (!m_pElement)
            throw std::invalid_argument("null optional element type");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::OPTIONAL;
    }
    void visitResourceReferences(const void* p_ptr,
                                   const ResourceReferenceVisitor& visit) const override {
        for (std::size_t i = 0; i < elementCount(p_ptr); ++i)
            m_pElement->visitResourceReferences(elementAddress(p_ptr, i), visit);
    }
    const CType* elementType() const noexcept override {
        return m_pElement.get();
    }
    bool nullable() const noexcept override {
        return true;
    }
    bool equals(const CType& rhs) const noexcept override {
        auto p = dynamic_cast<const COptionalType*>(&rhs);
        return p && m_pElement->equals(*p->m_pElement);
    }
    std::vector<memory::any> elements(const memory::any& a) const override {
        using Storage = std::optional<T>;
        auto& v = memory::any_cast<const Storage&>(a);
        std::vector<memory::any> result;
        auto n = elementCount(&v);
        result.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
            result.push_back(m_pElement->copyValue(elementAddress(&v, i)));
        return result;
    }
    memory::any compose(const std::vector<memory::any>& values) const override {
        using Storage = std::optional<T>;
        if (values.size() > 1)
            throw std::invalid_argument("optional size mismatch");
        if (values.empty())
            return Storage{};
        auto& v = memory::any_cast<const T&>(values.front());
        m_pElement->validate(&v);
        return Storage{v};
    }
    std::size_t elementCount(const void* p_ptr) const override {
        return static_cast<const Value*>(p_ptr)->has_value() ? 1 : 0;
    }
    const void* elementAddress(const void* p_ptr, std::size_t i) const override {
        if (i)
            throw std::out_of_range("optional index");
        return &static_cast<const Value*>(p_ptr)->value();
    }
    void* elementAddress(void* p_ptr, std::size_t i) const override {
        if (i)
            throw std::out_of_range("optional index");
        return &static_cast<Value*>(p_ptr)->value();
    }
    void validate(const void* p_ptr) const override {
        auto& v = *static_cast<const Value*>(p_ptr);
        if (v)
            m_pElement->validate(&*v);
    }
    void write(std::ostream& s, const void* p_ptr, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        auto child = c.sequenceElement();
        auto& v = *static_cast<const Value*>(p_ptr);
        validate(p_ptr);
        if (v && !c.m_maxCollection)
            throw serialization::CError("collection limit exceeded");
        serialization::detail::sequence_begin(s, f, v ? 1 : 0, c);
        if (v) {
            serialization::detail::sequence_item_begin(s, f, c, 0);
            m_pElement->write(s, &*v, f, child);
            serialization::detail::sequence_item_end(s, f, c);
        }
        serialization::detail::sequence_end(s, f, c);
    }
    memory::any readDefault(std::istream& s, const serialization::CFormat& f,
                             const serialization::CContext& c) const override {
        auto child = c.sequenceElement();
        auto sequence = serialization::detail::sequence_reader(s, f, c.m_maxCollection ? 1 : 0, c);
        Value next;
        if (sequence.next()) {
            sequence.beginItem();
            next.emplace(memory::any_cast<T>(m_pElement->readDefault(s, f, child)));
            sequence.item();
        }
        sequence.finish();
        validate(&next);
        return next;
    }
    memory::any readValue(std::istream& s, const void*, const serialization::CFormat& f,
                           const serialization::CContext& c) const override {
        return readDefault(s, f, c);
    }
    void restoreValue(void* p_ptr, const memory::any& a) const override {
        auto& next = memory::any_cast<const Value&>(a);
        auto& target = *static_cast<Value*>(p_ptr);
        if constexpr (detail::CSafeCopyAssignment<Value>::value)
            target = next;
        else if constexpr (std::is_nothrow_move_constructible_v<T>) {
            Value staged(next);
            target.reset();
            if (staged)
                target.emplace(std::move(*staged));
        } else
            throw std::logic_error("optional element requires safe replacement");
    }
    void assignValue(void* p_ptr, const memory::any& a) const override {
        validate(&memory::any_cast<const Value&>(a));
        restoreValue(p_ptr, a);
    }
    void read(std::istream& s, void* p_ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        auto next = readDefault(s, f, c);
        assignValue(p_ptr, next);
    }
};
template <class T> TypedType<std::optional<T>> optional_type(TypedType<T> e) {
    return make_type<COptionalType<T>>(std::move(e));
}
} // namespace lo6rs
