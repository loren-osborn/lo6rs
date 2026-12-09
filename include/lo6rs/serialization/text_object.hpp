/** @file
 * @brief Native Text object identification around prepared structural bodies.
 */
#pragma once
#include <lo6rs/serialization/record_layout.hpp>

namespace lo6rs::serialization {
namespace detail {
inline void require_text_object_layout(const CReflectedRecordLayout& layout, const CObject& object) {
    if (!layout.textFramed() || &layout.targetClass() != &object.classInfo())
        throw CError("Text object envelope requires its exact framed class body");
}
} // namespace detail

/// Encode a definite-type object with an independently chosen Text class-name
/// envelope. The byte budget includes the optional identifier. No stream is
/// published before the complete body succeeds.
inline std::string encode_text_object(const CReflectedRecordLayout& layout, const CObject& object,
                                      const CTextKnownClassName& identity = {}, const CContext& c = {}) {
    detail::require_text_object_layout(layout, object);
    std::ostringstream prefix;
    auto remaining = c.m_maxGraphBytes;
    detail::CLimitedOutput bounded(prefix.rdbuf(), remaining);
    std::ostream out(&bounded);
    identity.write(out, layout.targetClass(), c);
    auto child = c;
    child.m_maxGraphBytes = remaining;
    return prefix.str() + layout.encodeObject(object, child);
}
/// Deserialize into an already-known native value. A supplied class name must
/// match exactly; no factory dispatch or replacement of object identity occurs.
/// The enclosing operation supplies the complete byte extent, not a terminator.
inline void read_text_object(const CReflectedRecordLayout& layout, std::istream& in, std::size_t size,
                             CObject& object, const CTextKnownClassName& identity = {},
                             const CContext& c = {}) {
    detail::require_text_object_layout(layout, object);
    if (!in || size > c.m_maxGraphBytes)
        throw CError("Text object extent exceeds budget or source is unreadable");
    detail::CLimitedInput bounded(in.rdbuf(), size);
    std::istream source(&bounded);
    identity.read(source, layout.targetClass(), c);
    layout.readObject(source, bounded.remaining(), object, c);
}
} // namespace lo6rs::serialization
