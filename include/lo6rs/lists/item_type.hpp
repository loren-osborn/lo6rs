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
    List& (*accessor_)();
    bool nullable_;

public:
    CListItemType(List& (*accessor)(), bool nullable) : accessor_(accessor), nullable_(nullable) {
        if (!accessor_)
            throw std::invalid_argument("null list accessor");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::list_item;
    }
    bool nullable() const noexcept override {
        return nullable_;
    }
    const CListBase* target_list() const override {
        return &accessor_();
    }
    std::int32_t list_index(const memory::any& a) const override {
        auto v = memory::any_cast<Index>(a);
        validate(&v);
        return v.value();
    }
    memory::any list_value(std::int32_t id) const override {
        Index v{id};
        validate(&v);
        return v;
    }
    bool equals(const CType& rhs) const noexcept override {
        auto p = dynamic_cast<const CListItemType*>(&rhs);
        return p && p->accessor_ == accessor_ && p->nullable_ == nullable_;
    }
    void validate(const void* p) const override {
        auto index = *static_cast<const Index*>(p);
        if (index.is_null() && nullable_)
            return;
        if (!accessor_().valid(index))
            throw std::out_of_range("invalid list reference");
    }
    const void* dereference(const void* p) const override {
        validate(p);
        auto index = *static_cast<const Index*>(p);
        return index.is_null() ? nullptr : &accessor_().at(index);
    }
    void write(std::ostream& s, const void* p, const serialization::Format& f,
               const serialization::Context& c) const override {
        validate(p);
        auto index = *static_cast<const Index*>(p);
        std::string name;
        if (!index.is_null()) {
            auto& n = accessor_().item_name(index.value());
            name = f.human_readable ? n.human : n.programmatic;
        }
        if (f.type == typeid(serialization::Binary) && c.binary_document)
            c.binary_document->write_string(s, name, c,
                                            serialization::BinaryStringRole::resource_name);
        else
            serialization::write_dispatch(static_cast<serialization::ConfiguredFormats*>(nullptr),
                                          f, s, name, c);
    }
    void read(std::istream& s, void* p, const serialization::Format& f,
              const serialization::Context& c) const override {
        auto name = f.type == typeid(serialization::Binary) && c.binary_document
                        ? c.binary_document->read_string(
                              s, c, serialization::BinaryStringRole::resource_name)
                        : serialization::read_dispatch<std::string>(
                              static_cast<serialization::ConfiguredFormats*>(nullptr), f, s, c);
        Index index;
        if (!name.empty())
            index = Index{accessor_().find_id(name, f.human_readable)};
        validate(&index);
        *static_cast<Index*>(p) = index;
    }
};
template <class T, class Tag>
TypedType<CListIndex<Tag>> list_item_type(CList<T, Tag>& (*accessor)(), bool nullable = true) {
    return make_type<CListItemType<T, Tag>>(accessor, nullable);
}
} // namespace lo6rs
