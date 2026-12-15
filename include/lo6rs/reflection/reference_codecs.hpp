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
void write_reference(std::ostream& s, T* ptr, ObjectEdgeKind kind, const CContext& c) {
    if (lo6rs::serialization::detail::context_execution(c).m_writeObjectEdge) {
        auto id = lo6rs::serialization::detail::context_execution(c).m_writeObjectEdge(
            s, {ptr, kind, &std::remove_const_t<T>::staticClassInfo}, c);
        if (id) {
            if (ptr && id->empty())
                throw CLegacyException("empty nonnull object identity");
            write_object_identity<F>(s, *id, c);
        }
        return;
    }
    // Direct-object operations can use explicitly bound external identities.
    std::string id;
    if (ptr) {
        auto i = c.bindings().m_objectIds.find(ptr);
        if (i != c.bindings().m_objectIds.end())
            id = i->second;
        else if (c.bindings().m_discoverObject)
            id = c.bindings().m_discoverObject(*ptr);
        else
            throw CLegacyException("unregistered object reference");
    }
    if (ptr && id.empty())
        throw CLegacyException("empty nonnull object identity");
    write_object_identity<F>(s, id, c);
}
// Direct-object bindings may be borrowed or const. Do not require a shared
// control block unless the destination is a smart pointer. Document readers
// provide their own scoped reconstruction service.
template <class T>
T* resolve_reference(const std::string& id, const CContext& c,
                     const CClassInfo& (*expected_ptr)()) {
    if (id.empty())
        return nullptr;
    auto checked = [](auto* object_ptr) {
        auto result_ptr = object_cast<T>(object_ptr);
        if (!result_ptr)
            throw CLegacyException("incompatible object reference");
        return result_ptr;
    };
    if (auto i = c.bindings().m_objects.find(id); i != c.bindings().m_objects.end())
        return checked(i->second);
    if constexpr (std::is_const_v<T>)
        if (auto i = c.bindings().m_constObjects.find(id); i != c.bindings().m_constObjects.end())
            return checked(i->second);
    if (c.bindings().m_resolveObject)
        return checked(c.bindings().m_resolveObject(id, expected_ptr()));
    throw CLegacyException("unresolved or read-only object reference: " + id);
}

template <class T, class F> T* read_bound_reference(std::istream& s, const CContext& c) {
    auto id = lo6rs::serialization::detail::context_execution(c).m_readGraphReference
                  ? lo6rs::serialization::detail::context_execution(c).m_readGraphReference(s, c)
                  : read_object_identity<F>(s, c);
    return resolve_reference<T>(id, c, &std::remove_const_t<T>::staticClassInfo);
}

template <class T> std::shared_ptr<T> reference_owner(T* target_ptr) {
    if (!target_ptr)
        return {};
    auto owner = target_ptr->weak_from_this().lock();
    if (!owner)
        throw CLegacyException("shared reference target has no shared owner");
    return std::shared_ptr<T>(std::move(owner), target_ptr);
}

// Document readers own their reconstructed population (or return an owning
// inline definition). Pointer codecs only select the destination handle.
template <class T, class F>
std::shared_ptr<T> read_reference_owner(std::istream& s, ObjectEdgeKind kind, const CContext& c) {
    auto expected_class = &std::remove_const_t<T>::staticClassInfo;
    if (lo6rs::serialization::detail::context_execution(c).m_readObjectEdge) {
        auto owner = lo6rs::serialization::detail::context_execution(c).m_readObjectEdge(
            s, {kind, expected_class, &format<F>, &read_object_identity<F>}, c);
        auto result = shared_object_cast<T>(owner);
        if (owner && !result)
            throw CLegacyException("incompatible object reference");
        return result;
    }
    return reference_owner(read_bound_reference<T, F>(s, c));
}
} // namespace detail
template <class T, class F>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
struct CCodec<T*, F> {
    static void write(std::ostream& s, T* const& p, const CContext& c) {
        detail::write_reference<F>(s, p, ObjectEdgeKind::BORROWED, c);
    }
    static T* read(std::istream& s, const CContext& c) {
        if (lo6rs::serialization::detail::context_execution(c).m_readObjectEdge)
            return detail::read_reference_owner<T, F>(s, ObjectEdgeKind::BORROWED, c).get();
        return detail::read_bound_reference<T, F>(s, c);
    }
};
template <class T, class F>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
struct CCodec<std::shared_ptr<T>, F> {
    static void write(std::ostream& s, const std::shared_ptr<T>& p, const CContext& c) {
        detail::write_reference<F>(s, p.get(), ObjectEdgeKind::SHARED, c);
    }
    static std::shared_ptr<T> read(std::istream& s, const CContext& c) {
        return detail::read_reference_owner<T, F>(s, ObjectEdgeKind::SHARED, c);
    }
};
template <class T, class F>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
struct CCodec<std::weak_ptr<T>, F> {
    static void write(std::ostream& s, const std::weak_ptr<T>& p, const CContext& c) {
        auto owner = p.lock();
        detail::write_reference<F>(s, owner.get(), ObjectEdgeKind::WEAK, c);
    }
    static std::weak_ptr<T> read(std::istream& s, const CContext& c) {
        return detail::read_reference_owner<T, F>(s, ObjectEdgeKind::WEAK, c);
    }
};

} // namespace serialization
} // namespace lo6rs
