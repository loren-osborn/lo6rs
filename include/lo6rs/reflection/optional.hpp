/** @file
 * @brief Optional native values and compositional reconstruction.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs {
template <class T>
class COptionalType final
    : public CCapabilityType<COptionalType<T>, CNativeTypeBase<std::optional<T>>> {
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
    void capVisitResourceReferences(const void* ptr, const ResourceReferenceVisitor& visit) const {
        for (std::size_t i = 0; i < capElementCount(ptr); ++i)
            m_pElement->visitResourceReferences(capElementAddress(ptr, i), visit);
    }
    const CType* capElementType() const noexcept {
        return m_pElement.get();
    }
    bool capNullable() const noexcept {
        return true;
    }
    bool equals(const CType& rhs) const noexcept override {
        auto p = object_cast<const COptionalType>(&rhs);
        return p && m_pElement->equals(*p->m_pElement);
    }
    std::vector<memory::any> capElements(const memory::any& a) const {
        using Storage = std::optional<T>;
        auto& v = memory::any_cast<const Storage&>(a);
        std::vector<memory::any> result;
        auto n = capElementCount(&v);
        result.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
            result.push_back(m_pElement->copyValue(capElementAddress(&v, i)));
        return result;
    }
    memory::any capCompose(const std::vector<memory::any>& values) const {
        using Storage = std::optional<T>;
        if (values.size() > 1)
            throw std::invalid_argument("optional size mismatch");
        if (values.empty())
            return Storage{};
        auto& v = memory::any_cast<const T&>(values.front());
        m_pElement->validate(&v);
        return Storage{v};
    }
    std::size_t capElementCount(const void* ptr) const {
        return static_cast<const Value*>(ptr)->has_value() ? 1 : 0;
    }
    const void* capElementAddress(const void* ptr, std::size_t i) const {
        if (i)
            throw std::out_of_range("optional index");
        return &static_cast<const Value*>(ptr)->value();
    }
    void* capElementAddress(void* ptr, std::size_t i) const {
        if (i)
            throw std::out_of_range("optional index");
        return &static_cast<Value*>(ptr)->value();
    }
    void requireReadReplacement(const void* ptr) const override {
        const auto& value = *static_cast<const Value*>(ptr);
        if (value)
            m_pElement->requireReadReplacement(&*value);
    }
    void validate(const void* ptr) const override {
        auto& v = *static_cast<const Value*>(ptr);
        if (v)
            m_pElement->validate(&*v);
    }
    void write(std::ostream& s, const void* ptr, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        auto child = c.sequenceElement();
        auto& v = *static_cast<const Value*>(ptr);
        validate(ptr);
        if (v && !c.limits().m_maxCollection)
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
        auto sequence =
            serialization::detail::sequence_reader(s, f, c.limits().m_maxCollection ? 1 : 0, c);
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
    memory::any readValue(std::istream& s, const void* current_ptr, const serialization::CFormat& f,
                          const serialization::CContext& c) const override {
        if (current_ptr)
            requireReadReplacement(current_ptr);
        return readDefault(s, f, c);
    }
    void restoreValue(void* ptr, const memory::any& a) const override {
        auto& next = memory::any_cast<const Value&>(a);
        auto& target = *static_cast<Value*>(ptr);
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
    void assignValue(void* ptr, const memory::any& a) const override {
        validate(&memory::any_cast<const Value&>(a));
        restoreValue(ptr, a);
    }
    void read(std::istream& s, void* ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        requireReadReplacement(ptr);
        auto next = readDefault(s, f, c);
        assignValue(ptr, next);
    }
};
template <class T> TypedType<std::optional<T>> optional_type(TypedType<T> e) {
    return make_type<COptionalType<T>>(std::move(e));
}
} // namespace lo6rs
