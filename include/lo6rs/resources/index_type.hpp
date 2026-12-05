/** @file
 * @brief Reflected retaining resource-index descriptor.
 */
#pragma once
#include <lo6rs/resources/index_codec.hpp>
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs::resources {
template <class Ref> class ResourceIndexType final : public CNativeType<Ref> {
public:
    void visit_resource_references(const void* p,
                                   const ResourceReferenceVisitor& visit) const override {
        auto& r = *static_cast<const Ref*>(p);
        if (r)
            visit(Ref::accessor(), r.index());
    }
    TypeKind kind() const noexcept override {
        return TypeKind::LIST_ITEM;
    }
    bool nullable() const noexcept override {
        return Ref::nullable;
    }
    const CListBase* target_list() const override {
        return &Ref::accessor();
    }
    void validate(const void* p) const override {
        auto i = static_cast<const Ref*>(p)->index();
        if (i == null_resource_index && Ref::nullable)
            return;
        if (!Ref::accessor().valid_id(i))
            throw std::out_of_range("invalid resource reference");
    }
    std::int32_t list_index(const memory::any& a) const override {
        auto& r = memory::any_cast<const Ref&>(a);
        validate(&r);
        return r.index();
    }
    memory::any list_value(std::int32_t i) const override {
        return Ref(i);
    }
    const void* dereference(const void* p) const override {
        auto& r = *static_cast<const Ref*>(p);
        validate(&r);
        return r ? &r.get() : nullptr;
    }
    // Nested collection values have no owning-property callback. Scalar native
    // members still require LO6RS_RESOURCE_PROPERTY's owner-aware setter.
    void restore_value(void* p, const memory::any& a) const override {
        auto& value = memory::any_cast<const Ref&>(a);
        require_resource_change(static_cast<Ref*>(p)->try_set(value, [](auto&, auto, auto) {}));
    }
    void assign_value(void* p, const memory::any& a) const override {
        validate(&memory::any_cast<const Ref&>(a));
        restore_value(p, a);
    }
    void read(std::istream& s, void* p, const serialization::Format& f,
              const serialization::Context& c) const override {
        assign_value(p, read_default(s, f, c));
    }
    memory::any read_default(std::istream& s, const serialization::Format& f,
                             const serialization::Context& c) const override {
        return serialization::read_dispatch<Ref>(
            static_cast<serialization::ConfiguredFormats*>(nullptr), f, s, c);
    }
    memory::any read_value(std::istream& s, const void*, const serialization::Format& f,
                           const serialization::Context& c) const override {
        return read_default(s, f, c);
    }
};
template <class Ref> TypedType<Ref> resource_index_type() {
    return make_type<ResourceIndexType<Ref>>();
}
} // namespace lo6rs::resources
