/** @file
 * @brief Native Text object identification around prepared structural bodies.
 */
#pragma once
#include <lo6rs/serialization/modes.hpp>

namespace lo6rs::serialization {
namespace detail {
inline void require_text_object_layout(const CReflectedRecordLayout& layout,
                                       const CObject& object) {
    if (!layout.textFramed() || &layout.targetClass() != &object.GetClassInfo())
        throw CLegacyException("Text object envelope requires its exact framed class body");
}
} // namespace detail

/// Encode a definite-type object with an independently chosen Text class-name
/// envelope. The byte budget includes the optional identifier. No stream is
/// published before the complete body succeeds.
inline std::string encode_text_object(const CReflectedRecordLayout& layout, const CObject& object,
                                      const CTextKnownClassName& identity = {},
                                      const CContext& c = {}) {
    detail::require_text_object_layout(layout, object);
    std::ostringstream prefix;
    auto remaining = c.limits().m_maxGraphBytes;
    detail::CLimitedOutput bounded(prefix.rdbuf(), remaining);
    std::ostream out(&bounded);
    identity.write(out, layout.targetClass(), c);
    auto child = c;
    child.limits().m_maxGraphBytes = remaining;
    return prefix.str() + layout.encodeObject(object, child);
}
/// Deserialize into an already-known native value. A supplied class name must
/// match exactly; no factory dispatch or replacement of object identity occurs.
/// The enclosing operation supplies the complete byte extent, not a terminator.
inline void read_text_object(const CReflectedRecordLayout& layout, std::istream& in,
                             std::size_t size, CObject& object,
                             const CTextKnownClassName& identity = {}, const CContext& c = {}) {
    detail::require_text_object_layout(layout, object);
    if (!in || size > c.limits().m_maxGraphBytes)
        throw CLegacyException("Text object extent exceeds budget or source is unreadable");
    detail::CLimitedInput bounded(in.rdbuf(), size);
    std::istream source(&bounded);
    identity.read(source, layout.targetClass(), c);
    layout.readObject(source, bounded.remaining(), object, c);
}
namespace detail {
inline void require_text_definition_context(const CContext& c) {
    if (detail::context_execution(c).m_pBinaryInlineBodies ||
        detail::context_execution(c).m_pTextClassBodies || c.hasTraversalServices() ||
        c.hasIdentityBindings() || c.hasRepresentationServices() ||
        detail::context_execution(c).m_observeObjectLayout || !c.limits().m_maxDepth ||
        !c.limits().m_maxCollection)
        throw CLegacyException("Text definition requires a standalone direct operation");
}
// Exact canonical names only. Contextual definitions shadow native definitions
// consistently with the document class lookup; no implicit short-name aliases.
inline const CClassInfo* structural_text_class(std::string_view name, const CContext& c) {
    const CClassInfo* result_ptr = nullptr;
    auto consider = [&](const CClassInfo& cls) {
        if (c.classVisible(cls) && cls.name().m_programmatic == name) {
            if (result_ptr && result_ptr != &cls)
                throw CLegacyException("ambiguous canonical Text class name");
            result_ptr = &cls;
        }
    };
    for (const auto& cls_ptr : c.contextualClasses())
        consider(*cls_ptr);
    if (!result_ptr)
        for (auto cls_ptr : class_registry())
            consider(*cls_ptr);
    return result_ptr;
}
} // namespace detail

/// A new standalone object definition, rather than a known embedded value.
/// The actual canonical class identifier is mandatory. The selected layout must
/// be a framed native Text structural body. Not a graph identity envelope.
inline std::string encode_text_definition(const CObject& object,
                                          const CSerializationRegistry& registry, unsigned int mode,
                                          const CContext& c = {}) {
    detail::require_text_definition_context(c);
    if (detail::has_selected_profile(object.GetClassInfo(), c) ||
        detail::structural_text_class(object.GetClassInfo().name().m_programmatic, c) !=
            &object.GetClassInfo())
        throw CLegacyException("Text definition requires an unshimmed visible canonical class");
    const auto layout_ptr = registry.selectInlineLayout(object, mode);
    return encode_text_object(*layout_ptr, object, {{}, true}, c);
}
/// Resolve the required name and declared base before construction. Decode into
/// a privately owned instance and publish only after the exact body succeeds.
/// Selection must be independent of unread values. Graph aliases, nulls,
/// reference identities and recovery placeholders belong to other envelopes.
inline std::unique_ptr<CObject>
read_text_definition(std::istream& in, std::size_t size, const CSerializationRegistry& registry,
                     unsigned int mode, const CClassInfo& expected = CObject::GetStaticClassInfo(),
                     const CContext& c = {}) {
    detail::require_text_definition_context(c);
    if (!in || size > c.limits().m_maxGraphBytes)
        throw CLegacyException("Text definition extent exceeds budget or source is unreadable");
    detail::CAssetReadScope scope(c);
    const auto& active = scope.options();
    detail::CLimitedInput bounded(in.rdbuf(), size);
    std::istream source(&bounded);
    const auto name = detail::required_text_name(source, active.limits().m_maxString);
    const auto* cls_ptr = detail::structural_text_class(name, active);
    if (!cls_ptr || !cls_ptr->isA(expected) || !cls_ptr->constructible() ||
        detail::has_selected_profile(*cls_ptr, active) ||
        (active.policy().m_allowGraphClass && !active.policy().m_allowGraphClass(*cls_ptr)))
        throw CLegacyException("unknown, incompatible or rejected Text definition class: " + name);
    auto object_ptr = cls_ptr->create();
    const auto layout_ptr = registry.selectInlineLayout(*object_ptr, mode);
    detail::require_text_object_layout(*layout_ptr, *object_ptr);
    layout_ptr->readObject(source, bounded.remaining(), *object_ptr, active);
    scope.commit();
    return object_ptr;
}
} // namespace lo6rs::serialization
