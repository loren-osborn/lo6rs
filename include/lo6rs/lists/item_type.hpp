/** @file
 * @brief Named identity descriptors for ordinary list references.
 */
#pragma once
#include <lo6rs/lists/value_list.hpp>

namespace lo6rs {
/// A persistent ordinary list reference, written by name rather than local index.
template <class T, class Tag, class Index = CListIndex<Tag>>
class CListItemType final
    : public CCapabilityType<CListItemType<T, Tag, Index>, CNativeTypeBase<Index>> {
    using List = CList<T, Tag>;
    List& (*m_pAccessor)();
    bool m_bNullable;
    static constexpr bool CONTEXTUAL = std::same_as<Index, CContextListIndex<Tag>>;
    const CListBase& listFor(const Index& index) const {
        if constexpr (CONTEXTUAL) {
            if (index.owner()) {
                const auto* list_ptr = index.owner().get();
                if (!list_ptr->matchesNamedList(ilcpl::type_id<T>(), ilcpl::type_id<Tag>()))
                    throw std::invalid_argument("incompatible contextual named list");
                return *list_ptr;
            }
        }
        return m_pAccessor();
    }
    Index makeIndex(std::int32_t value, std::shared_ptr<List> list_ptr) const {
        if constexpr (CONTEXTUAL)
            return Index{value, std::move(list_ptr)};
        else {
            if (list_ptr)
                throw serialization::CLegacyException("compact list index cannot retain an asset catalog");
            return Index{value};
        }
    }

public:
    CListItemType(List& (*accessor_ptr)(), bool nullable_bool)
        : m_pAccessor(accessor_ptr), m_bNullable(nullable_bool) {
        if (!m_pAccessor)
            throw std::invalid_argument("null list accessor");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::LIST_ITEM;
    }
    bool capNullable() const noexcept {
        return m_bNullable;
    }
    const CListBase* capTargetList() const {
        return &m_pAccessor();
    }
    const CListBase* capTargetListFor(const memory::any& a) const {
        return &listFor(memory::any_cast<const Index&>(a));
    }
    const CListBase* capTargetList(const serialization::CContext& c) const {
        auto owner_ptr = c.catalog<List>();
        if constexpr (!CONTEXTUAL)
            if (owner_ptr)
                throw serialization::CLegacyException("compact list index cannot retain an asset catalog");
        return owner_ptr ? owner_ptr.get() : &m_pAccessor();
    }
    memory::any capListValueLike(std::int32_t id, const memory::any& a) const {
        if constexpr (CONTEXTUAL) {
            const auto& current = memory::any_cast<const Index&>(a);
            Index v{id, current.owner()};
            validate(&v);
            return v;
        } else
            return capListValue(id);
    }
    std::int32_t capListIndex(const memory::any& a) const {
        auto v = memory::any_cast<Index>(a);
        validate(&v);
        return v.value();
    }
    memory::any capListValue(std::int32_t id) const {
        Index v{id};
        validate(&v);
        return v;
    }
    bool equals(const CType& rhs) const noexcept override {
        auto p = object_cast<const CListItemType>(&rhs);
        return p && p->m_pAccessor == m_pAccessor && p->m_bNullable == m_bNullable;
    }
    void validate(const void* ptr) const override {
        auto index = *static_cast<const Index*>(ptr);
        if (index.isNull() && m_bNullable)
            return;
        if (!listFor(index).validId(index.value()))
            throw std::out_of_range("invalid list reference");
    }
    const void* capDereference(const void* ptr) const {
        validate(ptr);
        auto index = *static_cast<const Index*>(ptr);
        return index.isNull() ? nullptr : listFor(index).itemAddress(index.value());
    }
    void write(std::ostream& s, const void* ptr, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        validate(ptr);
        auto index = *static_cast<const Index*>(ptr);
        if (c.knowledge().m_pAssetContext && !index.isNull() && &listFor(index) != capTargetList(c))
            throw serialization::CLegacyException(
                "named list reference belongs to a different asset catalog");
        std::string name;
        if (!index.isNull()) {
            auto& n = listFor(index).itemName(index.value());
            name = f.m_bHumanReadable ? n.m_human : n.m_programmatic;
        }
        if (f.m_type == ilcpl::type_id<serialization::CBinary>() &&
            lo6rs::serialization::detail::context_execution(c).m_pBinaryDocument)
            lo6rs::serialization::detail::context_execution(c).m_pBinaryDocument->writeResourceName(
                s, listFor(index).name().m_programmatic, name, c);
        else
            serialization::write_dispatch(static_cast<serialization::ConfiguredFormats*>(nullptr),
                                          f, s, name, c);
    }
    void read(std::istream& s, void* ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        auto owner_ptr = c.catalog<List>();
        const auto& list = owner_ptr ? *owner_ptr : m_pAccessor();
        auto name = f.m_type == ilcpl::type_id<serialization::CBinary>() &&
                            lo6rs::serialization::detail::context_execution(c).m_pBinaryDocument
                        ? lo6rs::serialization::detail::context_execution(c)
                              .m_pBinaryDocument->readResourceName(s, list.name().m_programmatic, c)
                        : serialization::read_dispatch<std::string>(
                              static_cast<serialization::ConfiguredFormats*>(nullptr), f, s, c);
        auto index = makeIndex(name.empty() ? -1 : list.findId(name, f.m_bHumanReadable),
                               std::move(owner_ptr));
        validate(&index);
        *static_cast<Index*>(ptr) = index;
    }
};
template <class T, class Tag>
TypedType<CListIndex<Tag>> list_item_type(CList<T, Tag>& (*accessor_ptr)(),
                                          bool nullable_bool = true) {
    return make_type<CListItemType<T, Tag>>(accessor_ptr, nullable_bool);
}
template <class T, class Tag>
TypedType<CContextListIndex<Tag>> contextual_list_item_type(CList<T, Tag>& (*accessor_ptr)(),
                                                            bool nullable_bool = true) {
    return make_type<CListItemType<T, Tag, CContextListIndex<Tag>>>(accessor_ptr, nullable_bool);
}
} // namespace lo6rs
