/** @file
 * @brief Exact native inline-object codec and reflected object type descriptor.
 */
#pragma once
#include <lo6rs/serialization/object_read.hpp>
#include <lo6rs/serialization/object_write.hpp>

namespace lo6rs::serialization {
// Inline objects always serialize the exact declared class. Indirect object
// references instead use the identity table and permit compatible subclasses.
template <class T, class F>
    requires std::derived_from<T, CObject> && std::default_initializable<T> &&
             std::copy_constructible<T> && std::is_copy_assignable_v<T>
struct Codec<T, F> {
    static void write(std::ostream& s, const T& v, const Context& c) {
        if (typeid(v) != typeid(T))
            throw Error("inline object type mismatch");
        if (c.max_depth < 2)
            throw Error("object depth limit exceeded");
        auto child = c;
        --child.max_depth;
        if (child.write_object_edge) {
            if (child.write_object_edge(s, {&v, ObjectEdgeKind::embedded, &T::static_class_info},
                                        child))
                throw Error("embedded value cannot be represented by an object identity");
        } else
            write_object(s, v, format<F>(), child);
    }
    static T read(std::istream& s, const Context& c) {
        if (c.max_depth < 2)
            throw Error("object depth limit exceeded");
        auto child = c;
        --child.max_depth;
        T v;
        if (child.read_tree_value)
            child.read_tree_value(s, v, child);
        else if (child.read_graph_value)
            child.read_graph_value(s, v, child);
        else
            read_object(s, v, format<F>(), child);
        return v;
    }
};
// Explicit loading entry points; the original Context-based API remains
// available for compatibility, including ignore/delegate policies.
inline void read_object_strict(std::istream& s, CObject& object, const Format& f,
                               const Context& options = {}) {
    if (object.class_info().recovery_only() ||
        (object.generic_data() && object.generic_data()->unknown_class_name))
        throw Error("strict reconstruction requires an authoritative object class");
    read_object(s, object, f, detail::strict_read_options(options));
}
template <class... Bases>
void read_object_permissive(std::istream& s, CObject& object, const Format& f,
                            const Context& options = {}) {
    read_object(s, object, f, detail::permissive_read_options<Bases...>(options));
}
} // namespace lo6rs::serialization
namespace lo6rs {
template <class T>
    requires std::derived_from<T, CObject>
/** Native inline object descriptor. Unlike a pointer descriptor, it requires
 * an exact native class and traverses the embedded object for retained resources.
 */
class CObjectType final : public NativeType<T> {
public:
    void visit_resource_references(const void* p,
                                   const ResourceReferenceVisitor& visit) const override {
        visit_owned_resource_references(*static_cast<const T*>(p), visit);
    }
    TypeKind kind() const noexcept override {
        return TypeKind::object;
    }
    const CObject* object_target(const void* p) const override {
        return static_cast<const T*>(p);
    }
    bool can_follow_unbound_object() const noexcept override {
        return true;
    }
    ClassAccessor class_accessor() const noexcept override {
        return &T::static_class_info;
    }
    const CObject* object_reference_from_value(const std::any& a, bool constant) const override {
        if (constant)
            return &std::any_cast<std::reference_wrapper<const T>>(a).get();
        return &std::any_cast<std::reference_wrapper<T>>(a).get();
    }
    void validate(const void* p) const override {
        auto& object = *static_cast<const T*>(p);
        if (typeid(object) != typeid(T))
            throw std::invalid_argument("inline object must have exact type");
        for (auto prop : object.class_info().properties())
            prop->type().validate(prop->address(object));
    }
};
template <class T>
    requires std::derived_from<T, CObject>
TypedType<T> object_type() {
    return make_type<CObjectType<T>>();
}
} // namespace lo6rs
