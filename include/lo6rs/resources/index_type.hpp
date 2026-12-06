/** @file
 * @brief Reflected retaining resource-index descriptor.
 */
#pragma once
#include <lo6rs/resources/index_codec.hpp>
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs::resources {
template <class Ref> class CResourceIndexType final : public CNativeType<Ref> {
public:
    void visitResourceReferences(const void* p_ptr,
                                 const ResourceReferenceVisitor& visit) const override {
        auto& r = *static_cast<const Ref*>(p_ptr);
        if (r)
            visit(r.catalog(), r.index());
    }
    TypeKind kind() const noexcept override {
        return TypeKind::LIST_ITEM;
    }
    bool nullable() const noexcept override {
        return Ref::NULLABLE;
    }
    const CListBase* targetList() const override {
        auto owner_ptr = serialization::detail::construction_catalog<typename Ref::CatalogType>();
        return owner_ptr ? owner_ptr.get() : &Ref::ACCESSOR();
    }
    const CListBase* targetListFor(const memory::any& a) const override {
        return &memory::any_cast<const Ref&>(a).catalog();
    }
    const CListBase* targetList(const serialization::CContext& c) const override {
        auto owner_ptr = c.catalog<typename Ref::CatalogType>();
        return owner_ptr ? owner_ptr.get() : &Ref::ACCESSOR();
    }
    memory::any listValueLike(std::int32_t id, const memory::any& a) const override {
        return memory::any_cast<const Ref&>(a).withIndex(id);
    }
    void validate(const void* p_ptr) const override {
        const auto& ref = *static_cast<const Ref*>(p_ptr);
        auto i = ref.index();
        if (i == NULL_RESOURCE_INDEX && Ref::NULLABLE)
            return;
        if (!ref.catalog().validId(i))
            throw std::out_of_range("invalid resource reference");
    }
    std::int32_t listIndex(const memory::any& a) const override {
        auto& r = memory::any_cast<const Ref&>(a);
        validate(&r);
        return r.index();
    }
    memory::any listValue(std::int32_t i) const override {
        return Ref(i);
    }
    const void* dereference(const void* p_ptr) const override {
        auto& r = *static_cast<const Ref*>(p_ptr);
        validate(&r);
        return r ? &r.get() : nullptr;
    }
    // Nested collection values have no owning-property callback. Scalar native
    // members still require LO6RS_RESOURCE_PROPERTY's owner-aware setter.
    void restoreValue(void* p_ptr, const memory::any& a) const override {
        auto& value = memory::any_cast<const Ref&>(a);
        require_resource_change(static_cast<Ref*>(p_ptr)->trySet(value, [](auto&, auto, auto) {}));
    }
    void assignValue(void* p_ptr, const memory::any& a) const override {
        validate(&memory::any_cast<const Ref&>(a));
        restoreValue(p_ptr, a);
    }
    void read(std::istream& s, void* p_ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        assignValue(p_ptr, readDefault(s, f, c));
    }
    memory::any readDefault(std::istream& s, const serialization::CFormat& f,
                            const serialization::CContext& c) const override {
        return serialization::read_dispatch<Ref>(
            static_cast<serialization::ConfiguredFormats*>(nullptr), f, s, c);
    }
    memory::any readValue(std::istream& s, const void*, const serialization::CFormat& f,
                          const serialization::CContext& c) const override {
        return readDefault(s, f, c);
    }
};
template <class Ref> TypedType<Ref> resource_index_type() {
    return make_type<CResourceIndexType<Ref>>();
}
} // namespace lo6rs::resources
