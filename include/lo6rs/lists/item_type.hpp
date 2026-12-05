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
    bool m_nullable;

public:
    CListItemType(List& (*accessor)(), bool nullable) : m_pAccessor(accessor), m_nullable(nullable) {
        if (!m_pAccessor)
            throw std::invalid_argument("null list accessor");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::LIST_ITEM;
    }
    bool nullable() const noexcept override {
        return m_nullable;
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
        return p && p->m_pAccessor == m_pAccessor && p->m_nullable == m_nullable;
    }
    void validate(const void* pP) const override {
        auto index = *static_cast<const Index*>(pP);
        if (index.isNull() && m_nullable)
            return;
        if (!m_pAccessor().valid(index))
            throw std::out_of_range("invalid list reference");
    }
    const void* dereference(const void* pP) const override {
        validate(pP);
        auto index = *static_cast<const Index*>(pP);
        return index.isNull() ? nullptr : &m_pAccessor().at(index);
    }
    void write(std::ostream& s, const void* pP, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        validate(pP);
        auto index = *static_cast<const Index*>(pP);
        std::string name;
        if (!index.isNull()) {
            auto& n = m_pAccessor().itemName(index.value());
            name = f.m_humanReadable ? n.m_human : n.m_programmatic;
        }
        if (f.m_type == typeid(serialization::CBinary) && c.m_pBinaryDocument)
            c.m_pBinaryDocument->write_string(s, name, c,
                                            serialization::BinaryStringRole::RESOURCE_NAME);
        else
            serialization::write_dispatch(static_cast<serialization::ConfiguredFormats*>(nullptr),
                                          f, s, name, c);
    }
    void read(std::istream& s, void* pP, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        auto name = f.m_type == typeid(serialization::CBinary) && c.m_pBinaryDocument
                        ? c.m_pBinaryDocument->read_string(
                              s, c, serialization::BinaryStringRole::RESOURCE_NAME)
                        : serialization::read_dispatch<std::string>(
                              static_cast<serialization::ConfiguredFormats*>(nullptr), f, s, c);
        Index index;
        if (!name.empty())
            index = Index{m_pAccessor().findId(name, f.m_humanReadable)};
        validate(&index);
        *static_cast<Index*>(pP) = index;
    }
};
template <class T, class Tag>
TypedType<CListIndex<Tag>> list_item_type(CList<T, Tag>& (*pAccessor)(), bool nullable = true) {
    return make_type<CListItemType<T, Tag>>(pAccessor, nullable);
}
} // namespace lo6rs
