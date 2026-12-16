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
struct CCodec<T, F> {
    static void write(std::ostream& s, const T& v, const CContext& c) {
        if (!::lo6rs::detail::has_exact_native_class<T>(v))
            throw CLegacyException("inline object type mismatch");
        if (c.limits().m_maxDepth < 2)
            throw CLegacyException("object depth limit exceeded");
        auto child = c;
        --child.limits().m_maxDepth;
        detail::require_binary_inline_format(format<F>(), child);
        if (lo6rs::serialization::detail::context_execution(child).m_pBinaryInlineBodies &&
            lo6rs::serialization::detail::context_execution(child).m_pBinaryInlineBodies->write(
                s, v, child))
            return;
        if (lo6rs::serialization::detail::context_execution(child).m_writeObjectEdge) {
            if (lo6rs::serialization::detail::context_execution(child).m_writeObjectEdge(
                    s, {&v, ObjectEdgeKind::EMBEDDED, &T::GetStaticClassInfo}, child))
                throw CLegacyException(
                    "embedded value cannot be represented by an object identity");
        } else
            write_object(s, v, format<F>(), child);
    }
    static T read(std::istream& s, const CContext& c) {
        if (c.limits().m_maxDepth < 2)
            throw CLegacyException("object depth limit exceeded");
        auto child = c;
        --child.limits().m_maxDepth;
        T v;
        detail::require_binary_inline_format(format<F>(), child);
        if (lo6rs::serialization::detail::context_execution(child).m_pBinaryInlineBodies &&
            lo6rs::serialization::detail::context_execution(child).m_pBinaryInlineBodies->read(
                s, v, child))
            return v;
        if (lo6rs::serialization::detail::context_execution(child).m_readObjectValue)
            lo6rs::serialization::detail::context_execution(child).m_readObjectValue(s, v, child);
        else {
            if constexpr (std::same_as<F, CText>)
                if (lo6rs::serialization::detail::context_execution(child).m_pTextClassBodies)
                    detail::read_known_text_class_name(s, v.GetClassInfo().name().m_programmatic,
                                                       v.GetClassInfo().name().m_human, child);
            read_object(s, v, format<F>(), child);
        }
        return v;
    }
};
// Explicit loading entry points; the original Context-based API remains
// available for compatibility, including ignore/delegate policies.
inline void read_object_strict(std::istream& s, CObject& object, const CFormat& f,
                               const CContext& options = {}) {
    if (object.GetClassInfo().recoveryOnly() ||
        (object.genericData() && object.genericData()->m_unknownClassName))
        throw CLegacyException("strict reconstruction requires an authoritative object class");
    read_object(s, object, f, detail::strict_read_options(options));
}
template <class... Bases>
void read_object_permissive(std::istream& s, CObject& object, const CFormat& f,
                            const CContext& options = {}) {
    read_object(s, object, f, detail::permissive_read_options<Bases...>(options));
}
} // namespace lo6rs::serialization
namespace lo6rs {
template <class T>
    requires std::derived_from<T, CObject>
/** Native inline object descriptor. Unlike a pointer descriptor, it requires
 * an exact native class and traverses the embedded object for retained resources.
 */
class CObjectType final : public CCapabilityType<CObjectType<T>, CNativeTypeBase<T>> {
public:
    bool equals(const CType& rhs) const noexcept override {
        return object_cast<const CObjectType>(&rhs) != nullptr;
    }
    void capVisitResourceReferences(const void* ptr, const ResourceReferenceVisitor& visit) const {
        visit_owned_resource_references(*static_cast<const T*>(ptr), visit);
    }
    TypeKind kind() const noexcept override {
        return TypeKind::OBJECT;
    }
    const CObject* capObjectTarget(const void* ptr) const {
        return static_cast<const T*>(ptr);
    }
    bool capCanFollowUnboundObject() const noexcept {
        return true;
    }
    ClassAccessor capClassAccessor() const noexcept {
        return &T::GetStaticClassInfo;
    }

    void validate(const void* ptr) const override {
        auto& object = *static_cast<const T*>(ptr);
        if (!detail::has_exact_native_class<T>(object))
            throw std::invalid_argument("inline object must have exact type");
        for (auto prop : object.GetClassInfo().properties())
            prop->validate(object);
    }
};
template <class T>
    requires std::derived_from<T, CObject>
TypedType<T> object_type() {
    return make_type<CObjectType<T>>();
}
} // namespace lo6rs
