/** @file
 * @brief Reflection adapters for LO6RS positional value lists.
 */
#pragma once
#include <lo6rs/lists/positional_list.hpp>

namespace lo6rs {
/// Exposes the existing array/vector semantic capabilities and physical grammar
/// for a CPositionalList. The instance and property element descriptors must agree.
template <class Storage>
class CPositionalListType final
    : public CCapabilityType<CPositionalListType<Storage>,
                             CNativeTypeBase<CPositionalList<Storage>>> {
    using List = CPositionalList<Storage>;
    using T = typename List::Value;
    using Traits = detail::CPositionalListStorage<Storage>;
    TypedType<T> m_pElement;
    TypedType<Storage> m_pStorage;

    const List& checked(const void* ptr) const {
        const auto& list = *static_cast<const List*>(ptr);
        if (!m_pElement->equals(list.elementType()))
            throw std::invalid_argument("list element descriptor mismatch");
        return list;
    }
    List& checked(void* ptr) const {
        return const_cast<List&>(checked(static_cast<const void*>(ptr)));
    }
    List wrap(memory::any value) const {
        return List(m_pElement, memory::any_cast<Storage>(std::move(value)));
    }

public:
    explicit CPositionalListType(TypedType<T> element_ptr)
        : m_pElement(std::move(element_ptr)), m_pStorage(Traits::descriptor(m_pElement)) {}
    TypeKind kind() const noexcept override {
        return m_pStorage->kind();
    }
    bool equals(const CType& rhs) const noexcept override {
        const auto* other_ptr = object_cast<const CPositionalListType>(&rhs);
        return other_ptr && m_pStorage->equals(*other_ptr->m_pStorage);
    }
    const CType* capElementType() const noexcept {
        return m_pElement.get();
    }
    std::optional<std::size_t> capFixedExtent() const noexcept {
        return m_pStorage->fixedExtent();
    }
    std::size_t capElementCount(const void* ptr) const {
        return checked(ptr).size();
    }
    const void* capElementAddress(const void* ptr, std::size_t index) const {
        return m_pStorage->elementAddress(&checked(ptr).m_values, index);
    }
    void* capElementAddress(void* ptr, std::size_t index) const {
        return m_pStorage->elementAddress(&checked(ptr).m_values, index);
    }
    void capVisitResourceReferences(const void* ptr, const ResourceReferenceVisitor& visit) const {
        m_pStorage->visitResourceReferences(&checked(ptr).m_values, visit);
    }
    std::vector<memory::any> capElements(const memory::any& value) const {
        const auto& list = memory::any_cast<const List&>(value);
        (void)checked(&list);
        std::vector<memory::any> result;
        result.reserve(list.size());
        for (const auto& element : list.values())
            result.push_back(m_pElement->copyValue(&element));
        return result;
    }
    memory::any capCompose(const std::vector<memory::any>& values) const {
        if (values.size() > static_cast<std::size_t>(INT32_MAX))
            throw std::overflow_error("list index exhausted");
        return wrap(m_pStorage->compose(values));
    }
    memory::any defaultValue() const override {
        return wrap(m_pStorage->defaultValue());
    }
    void requireReadReplacement(const void* ptr) const override {
        m_pStorage->requireReadReplacement(&checked(ptr).m_values);
    }
    void validate(const void* ptr) const override {
        const auto& list = checked(ptr);
        if (list.size() > static_cast<std::size_t>(INT32_MAX))
            throw std::overflow_error("list index exhausted");
        m_pStorage->validate(&list.m_values);
    }
    void assignValue(void* ptr, const memory::any& value) const override {
        const auto& next = memory::any_cast<const List&>(value);
        validate(&next);
        m_pStorage->assignNativeValue(&checked(ptr).m_values, &next.m_values);
    }
    void restoreValue(void* ptr, const memory::any& value) const override {
        const auto& next = memory::any_cast<const List&>(value);
        m_pStorage->restoreNativeValue(&checked(ptr).m_values, &checked(&next).m_values);
    }
    void write(std::ostream& out, const void* ptr, const serialization::CFormat& format,
               const serialization::CContext& context) const override {
        validate(ptr);
        m_pStorage->write(out, &checked(ptr).m_values, format, context);
    }
    memory::any readDefault(std::istream& in, const serialization::CFormat& format,
                            const serialization::CContext& context) const override {
        auto bounded = context;
        bounded.limits().m_maxCollection =
            std::min(context.limits().m_maxCollection, static_cast<std::size_t>(INT32_MAX));
        return wrap(m_pStorage->readDefault(in, format, bounded));
    }
    void read(std::istream& in, void* ptr, const serialization::CFormat& format,
              const serialization::CContext& context) const override {
        requireReadReplacement(ptr);
        assignValue(ptr, readDefault(in, format, context));
    }
};
template <class T, std::size_t N>
TypedType<CFixedList<T, N>> fixed_list_type(TypedType<T> element_ptr) {
    return make_type<CPositionalListType<std::array<T, N>>>(std::move(element_ptr));
}
template <class T> TypedType<CVariableList<T>> variable_list_type(TypedType<T> element_ptr) {
    return make_type<CPositionalListType<memory::Vector<T>>>(std::move(element_ptr));
}
} // namespace lo6rs
