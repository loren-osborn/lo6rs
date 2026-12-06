/** @file
 * @brief Named identity descriptors for ordinary list references.
 */
#pragma once
#include <lo6rs/lists/value_list.hpp>

namespace lo6rs {
/// A persistent ordinary list reference, written by name rather than local index.
template <class T, class Tag> class CListItemType final : public CNativeType<CListIndex<Tag>> {
    using Index = CListIndex<Tag>;
    using List = CList<T, Tag>;
    List& (*m_pAccessor)();
    bool m_bNullable;

public:
    CListItemType(List& (*accessor_ptr)(), bool nullable_bool)
        : m_pAccessor(accessor_ptr), m_bNullable(nullable_bool) {
        if (!m_pAccessor)
            throw std::invalid_argument("null list accessor");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::LIST_ITEM;
    }
    bool nullable() const noexcept override {
        return m_bNullable;
    }
    const CListBase* targetList() const override {
        return &m_pAccessor();
    }
    std::int32_t listIndex(const memory::any& a) const override {
        auto v = memory::any_cast<Index>(a);
        validate(&v);
        return v.value();
    }
    memory::any listValue(std::int32_t id) const override {
        Index v{id};
        validate(&v);
        return v;
    }
    bool equals(const CType& rhs) const noexcept override {
        auto p = dynamic_cast<const CListItemType*>(&rhs);
        return p && p->m_pAccessor == m_pAccessor && p->m_bNullable == m_bNullable;
    }
    void validate(const void* p_ptr) const override {
        auto index = *static_cast<const Index*>(p_ptr);
        if (index.isNull() && m_bNullable)
            return;
        if (!m_pAccessor().valid(index))
            throw std::out_of_range("invalid list reference");
    }
    const void* dereference(const void* p_ptr) const override {
        validate(p_ptr);
        auto index = *static_cast<const Index*>(p_ptr);
        return index.isNull() ? nullptr : &m_pAccessor().at(index);
    }
    void write(std::ostream& s, const void* p_ptr, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        validate(p_ptr);
        auto index = *static_cast<const Index*>(p_ptr);
        std::string name;
        if (!index.isNull()) {
            auto& n = m_pAccessor().itemName(index.value());
            name = f.m_bHumanReadable ? n.m_human : n.m_programmatic;
        }
        if (f.m_type == typeid(serialization::CBinary) && c.m_pBinaryDocument)
            c.m_pBinaryDocument->writeString(s, name, c,
                                             serialization::BinaryStringRole::RESOURCE_NAME);
        else
            serialization::write_dispatch(static_cast<serialization::ConfiguredFormats*>(nullptr),
                                          f, s, name, c);
    }
    void read(std::istream& s, void* p_ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        auto name = f.m_type == typeid(serialization::CBinary) && c.m_pBinaryDocument
                        ? c.m_pBinaryDocument->readString(
                              s, c, serialization::BinaryStringRole::RESOURCE_NAME)
                        : serialization::read_dispatch<std::string>(
                              static_cast<serialization::ConfiguredFormats*>(nullptr), f, s, c);
        Index index;
        if (!name.empty())
            index = Index{m_pAccessor().findId(name, f.m_bHumanReadable)};
        validate(&index);
        *static_cast<Index*>(p_ptr) = index;
    }
};
template <class T, class Tag>
TypedType<CListIndex<Tag>> list_item_type(CList<T, Tag>& (*accessor_ptr)(),
                                          bool nullable_bool = true) {
    return make_type<CListItemType<T, Tag>>(accessor_ptr, nullable_bool);
}
} // namespace lo6rs
