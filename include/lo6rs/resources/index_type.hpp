/** @file
 * @brief Reflected retaining resource-index descriptor.
 */
#pragma once
#include <lo6rs/resources/index_codec.hpp>
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs::resources {
template <class Ref> class CResourceIndexType final : public CNativeType<Ref> {
public:
    void visitResourceReferences(const void* pP,
                                   const ResourceReferenceVisitor& visit) const override {
        auto& r = *static_cast<const Ref*>(pP);
        if (r)
            visit(Ref::accessor(), r.index());
    }
    TypeKind kind() const noexcept override {
        return TypeKind::LIST_ITEM;
    }
    bool nullable() const noexcept override {
        return Ref::nullable;
    }
    const CListBase* targetList() const override {
        return &Ref::accessor();
    }
    void validate(const void* pP) const override {
        auto i = static_cast<const Ref*>(pP)->index();
        if (i == null_resource_index && Ref::nullable)
            return;
        if (!Ref::accessor().valid_id(i))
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
    const void* dereference(const void* pP) const override {
        auto& r = *static_cast<const Ref*>(pP);
        validate(&r);
        return r ? &r.get() : nullptr;
    }
    // Nested collection values have no owning-property callback. Scalar native
    // members still require LO6RS_RESOURCE_PROPERTY's owner-aware setter.
    void restoreValue(void* pP, const memory::any& a) const override {
        auto& value = memory::any_cast<const Ref&>(a);
        require_resource_change(static_cast<Ref*>(pP)->try_set(value, [](auto&, auto, auto) {}));
    }
    void assignValue(void* pP, const memory::any& a) const override {
        validate(&memory::any_cast<const Ref&>(a));
        restoreValue(pP, a);
    }
    void read(std::istream& s, void* pP, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        assignValue(pP, readDefault(s, f, c));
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
