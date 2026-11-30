/** @file
 * @brief Wire identities and ownership-aware native object-reference codecs.
 */
#pragma once
#include <lo6rs/reflection/object.hpp>
#include <lo6rs/formats/registry.hpp>

namespace lo6rs {
namespace serialization {
namespace detail {
// A reference codec describes ownership; the traversal service decides whether
// to emit a body, write an existing identity, or reject the relationship.
template <class F, class T>
void write_reference(std::ostream& s, T* p, ObjectEdgeKind kind, const Context& c) {
    if (c.write_object_edge) {
        auto id = c.write_object_edge(s, {p, kind, &std::remove_const_t<T>::static_class_info}, c);
        if (id) {
            if (p && id->empty())
                throw Error("empty nonnull object identity");
            write_object_identity<F>(s, *id, c);
        }
        return;
    }
    // Direct-object operations can use explicitly bound external identities.
    std::string id;
    if (p) {
        auto i = c.object_ids.find(p);
        if (i != c.object_ids.end())
            id = i->second;
        else if (c.discover_object)
            id = c.discover_object(*p);
        else
            throw Error("unregistered object reference");
    }
    if (p && id.empty())
        throw Error("empty nonnull object identity");
    write_object_identity<F>(s, id, c);
}
// Direct-object bindings may be borrowed or const. Do not require a shared
// control block unless the destination is a smart pointer. Document readers
// provide their own scoped reconstruction service.
template <class T>
T* resolve_reference(const std::string& id, const Context& c,
                     const CClassInfo& (*expected)()) {
    if (id.empty())
        return nullptr;
    auto checked = [](auto* object) {
        auto p = dynamic_cast<T*>(object);
        if (!p)
            throw Error("incompatible object reference");
        return p;
    };
    if (auto i = c.objects.find(id); i != c.objects.end())
        return checked(i->second);
    if constexpr (std::is_const_v<T>)
        if (auto i = c.const_objects.find(id); i != c.const_objects.end())
            return checked(i->second);
    if (c.resolve_object)
        return checked(c.resolve_object(id, expected()));
    throw Error("unresolved or read-only object reference: " + id);
}

template <class T, class F>
T* read_bound_reference(std::istream& s, const Context& c) {
    auto id = c.read_graph_reference ? c.read_graph_reference(s, c)
                                     : read_object_identity<F>(s, c);
    return resolve_reference<T>(id, c, &std::remove_const_t<T>::static_class_info);
}

template <class T> std::shared_ptr<T> reference_owner(T* target) {
    if (!target)
        return {};
    auto owner = target->weak_from_this().lock();
    if (!owner)
        throw Error("shared reference target has no shared owner");
    return std::shared_ptr<T>(std::move(owner), target);
}

// Document readers own their reconstructed population (or return an owning
// inline definition). Pointer codecs only select the destination handle.
template <class T, class F>
std::shared_ptr<T> read_reference_owner(std::istream& s, ObjectEdgeKind kind, const Context& c) {
    auto expected = &std::remove_const_t<T>::static_class_info;
    if (c.read_object_edge) {
        auto owner = c.read_object_edge(s, {kind, expected, &format<F>, &read_object_identity<F>}, c);
        auto result = std::dynamic_pointer_cast<T>(owner);
        if (owner && !result)
            throw Error("incompatible object reference");
        return result;
    }
    return reference_owner(read_bound_reference<T, F>(s, c));
}
} // namespace detail
template <class T, class F>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
struct Codec<T*, F> {
    static void write(std::ostream& s, T* const& p, const Context& c) {
        detail::write_reference<F>(s, p, ObjectEdgeKind::borrowed, c);
    }
    static T* read(std::istream& s, const Context& c) {
        if (c.read_object_edge)
            return detail::read_reference_owner<T, F>(s, ObjectEdgeKind::borrowed, c).get();
        return detail::read_bound_reference<T, F>(s, c);
    }
};
template <class T, class F>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
struct Codec<std::shared_ptr<T>, F> {
    static void write(std::ostream& s, const std::shared_ptr<T>& p, const Context& c) {
        detail::write_reference<F>(s, p.get(), ObjectEdgeKind::shared, c);
    }
    static std::shared_ptr<T> read(std::istream& s, const Context& c) {
        return detail::read_reference_owner<T, F>(s, ObjectEdgeKind::shared, c);
    }
};
template <class T, class F>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
struct Codec<std::weak_ptr<T>, F> {
    static void write(std::ostream& s, const std::weak_ptr<T>& p, const Context& c) {
        auto owner = p.lock();
        detail::write_reference<F>(s, owner.get(), ObjectEdgeKind::weak, c);
    }
    static std::weak_ptr<T> read(std::istream& s, const Context& c) {
        return detail::read_reference_owner<T, F>(s, ObjectEdgeKind::weak, c);
    }
};

} // namespace serialization
} // namespace lo6rs
