/** @file
 * @brief Wire identities and ownership-aware native object-reference codecs.
 */
#pragma once
#include <lo6rs/reflection/object.hpp>
#include <lo6rs/formats/registry.hpp>

namespace lo6rs {
namespace serialization {
namespace detail {
// Direct operations have an explicit borrowed identity namespace. Legacy
// traversal services must not be silently bypassed by the native path.
template <class F, class T>
    requires native_scalar_format<F>
CResult<std::monostate> write_bound_reference_impl(std::ostream& out, T* ptr, const CContext& c,
                                                   CCallStackDebugContext& ctx) {
    if (c.hasTraversalServices())
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "reference traversal not migrated"));
    std::string id;
    if (ptr) {
        const auto found = c.bindings().m_objectIds.find(ptr);
        if (found == c.bindings().m_objectIds.end() || found->second.empty())
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_OBJECT_IDENTITY,
                                   "unregistered or empty object reference"));
        id = found->second;
    }
    return write_object_identity_impl<F>(out, id, c, ctx);
}
template <class T, class F>
    requires native_scalar_format<F>
CResult<T*> read_bound_reference_impl(std::istream& in, const CContext& c,
                                      CCallStackDebugContext& ctx) {
    if (c.hasTraversalServices())
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "reference traversal not migrated"));
    const auto id = read_object_identity_impl<F>(in, c, ctx);
    if (id.encounteredError())
        return CResult<T*>::propagateFailure(id);
    if (id.value().empty())
        return static_cast<T*>(nullptr);
    const auto checked = [&](auto* object_ptr) -> CResult<T*> {
        auto* result_ptr = object_cast<T>(object_ptr);
        if (!result_ptr)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::INVALID_OBJECT_IDENTITY, "incompatible object reference"));
        return result_ptr;
    };
    if (auto i = c.bindings().m_objects.find(id.value()); i != c.bindings().m_objects.end())
        return checked(i->second);
    if constexpr (std::is_const_v<T>)
        if (auto i = c.bindings().m_constObjects.find(id.value());
            i != c.bindings().m_constObjects.end())
            return checked(i->second);
    LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_OBJECT_IDENTITY,
                           "unresolved or read-only object reference: " + id.value()));
}
template <class T, class F>
    requires native_scalar_format<F>
CResult<std::shared_ptr<T>> read_bound_owner_impl(std::istream& in, const CContext& c,
                                                  CCallStackDebugContext& ctx) {
    const auto target = read_bound_reference_impl<T, F>(in, c, ctx);
    if (target.encounteredError())
        return CResult<std::shared_ptr<T>>::propagateFailure(target);
    if (!target.value())
        return std::shared_ptr<T>{};
    auto owner = target.value()->weak_from_this().lock();
    if (!owner)
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_OBJECT_IDENTITY,
                               "shared reference target has no shared owner"));
    return std::shared_ptr<T>(std::move(owner), target.value());
}
// A reference codec describes ownership; the traversal service decides whether
// to emit a body, write an existing identity, or reject the relationship.
template <class F, class T>
void write_reference(std::ostream& s, T* ptr, ObjectEdgeKind kind, const CContext& c) {
    if (lo6rs::serialization::detail::context_execution(c).m_writeObjectEdge) {
        auto id = lo6rs::serialization::detail::context_execution(c).m_writeObjectEdge(
            s, {ptr, kind, &std::remove_const_t<T>::GetStaticClassInfo}, c);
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
    return resolve_reference<T>(id, c, &std::remove_const_t<T>::GetStaticClassInfo);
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
    auto expected_class = &std::remove_const_t<T>::GetStaticClassInfo;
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
    static constexpr bool RESULT_DIRECT_BINDINGS_ONLY = true;
    static CResult<std::monostate> writeImpl(std::ostream& out, T* const& ptr, const CContext& c,
                                             CCallStackDebugContext& ctx)
        requires native_scalar_format<F>
    {
        return detail::write_bound_reference_impl<F>(out, ptr, c, ctx);
    }
    static CResult<T*> readImpl(std::istream& in, const CContext& c, CCallStackDebugContext& ctx)
        requires native_scalar_format<F>
    {
        return detail::read_bound_reference_impl<T, F>(in, c, ctx);
    }
    static void write(std::ostream& s, T* const& p, const CContext& c) {
        if constexpr (native_scalar_format<F>) {
            if (!c.hasTraversalServices()) {
                CCallStackDebugContext ctx;
                (void)detail::legacy_result_value(writeImpl(s, p, c, ctx));
                return;
            }
        }
        detail::write_reference<F>(s, p, ObjectEdgeKind::BORROWED, c);
    }
    static T* read(std::istream& s, const CContext& c) {
        if constexpr (native_scalar_format<F>) {
            if (!c.hasTraversalServices()) {
                CCallStackDebugContext ctx;
                return detail::legacy_result_value(readImpl(s, c, ctx));
            }
        }
        if (lo6rs::serialization::detail::context_execution(c).m_readObjectEdge)
            return detail::read_reference_owner<T, F>(s, ObjectEdgeKind::BORROWED, c).get();
        return detail::read_bound_reference<T, F>(s, c);
    }
};
template <class T, class F>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
struct CCodec<std::shared_ptr<T>, F> {
    static constexpr bool RESULT_DIRECT_BINDINGS_ONLY = true;
    static CResult<std::monostate> writeImpl(std::ostream& out, const std::shared_ptr<T>& ptr,
                                             const CContext& c, CCallStackDebugContext& ctx)
        requires native_scalar_format<F>
    {
        return detail::write_bound_reference_impl<F>(out, ptr.get(), c, ctx);
    }
    static CResult<std::shared_ptr<T>> readImpl(std::istream& in, const CContext& c,
                                                CCallStackDebugContext& ctx)
        requires native_scalar_format<F>
    {
        return detail::read_bound_owner_impl<T, F>(in, c, ctx);
    }
    static void write(std::ostream& s, const std::shared_ptr<T>& p, const CContext& c) {
        if constexpr (native_scalar_format<F>) {
            if (!c.hasTraversalServices()) {
                CCallStackDebugContext ctx;
                (void)detail::legacy_result_value(writeImpl(s, p, c, ctx));
                return;
            }
        }
        detail::write_reference<F>(s, p.get(), ObjectEdgeKind::SHARED, c);
    }
    static std::shared_ptr<T> read(std::istream& s, const CContext& c) {
        if constexpr (native_scalar_format<F>) {
            if (!c.hasTraversalServices()) {
                CCallStackDebugContext ctx;
                return detail::legacy_result_value(readImpl(s, c, ctx));
            }
        }
        return detail::read_reference_owner<T, F>(s, ObjectEdgeKind::SHARED, c);
    }
};
template <class T, class F>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
struct CCodec<std::weak_ptr<T>, F> {
    static constexpr bool RESULT_DIRECT_BINDINGS_ONLY = true;
    static CResult<std::monostate> writeImpl(std::ostream& out, const std::weak_ptr<T>& ptr,
                                             const CContext& c, CCallStackDebugContext& ctx)
        requires native_scalar_format<F>
    {
        auto owner = ptr.lock();
        return detail::write_bound_reference_impl<F>(out, owner.get(), c, ctx);
    }
    static CResult<std::weak_ptr<T>> readImpl(std::istream& in, const CContext& c,
                                              CCallStackDebugContext& ctx)
        requires native_scalar_format<F>
    {
        const auto owner = detail::read_bound_owner_impl<T, F>(in, c, ctx);
        if (owner.encounteredError())
            return CResult<std::weak_ptr<T>>::propagateFailure(owner);
        return std::weak_ptr<T>(owner.value());
    }
    static void write(std::ostream& s, const std::weak_ptr<T>& p, const CContext& c) {
        if constexpr (native_scalar_format<F>) {
            if (!c.hasTraversalServices()) {
                CCallStackDebugContext ctx;
                (void)detail::legacy_result_value(writeImpl(s, p, c, ctx));
                return;
            }
        }
        auto owner = p.lock();
        detail::write_reference<F>(s, owner.get(), ObjectEdgeKind::WEAK, c);
    }
    static std::weak_ptr<T> read(std::istream& s, const CContext& c) {
        if constexpr (native_scalar_format<F>) {
            if (!c.hasTraversalServices()) {
                CCallStackDebugContext ctx;
                return detail::legacy_result_value(readImpl(s, c, ctx));
            }
        }
        return detail::read_reference_owner<T, F>(s, ObjectEdgeKind::WEAK, c);
    }
};

} // namespace serialization
} // namespace lo6rs
