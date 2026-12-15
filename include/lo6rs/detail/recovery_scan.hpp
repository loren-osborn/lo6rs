/** @file
 * @brief Shared structural recovery traversal and native-base constraint rules.
 */
#pragma once
#include <lo6rs/serialization/dynamic_fields.hpp>
#include <sstream>

namespace lo6rs::serialization::detail {
/// Inspect only structurally known collection children, not opaque custom values.
/// The caller owns pointer/embedded-object grammar and recursively handles the child.
template <class Visit>
void scan_collection_children(std::istream& in, const CType& type, const CFormat& f,
                              const CContext& c, Visit&& visit) {
    if (type.kind() == TypeKind::VARIANT) {
        if (c.limits().m_maxCollection < 2)
            throw CLegacyException("variant collection limit exceeded");
        auto child = c.sequenceElement();
        auto sequence = sequence_reader(in, f, 2, c);
        if (!sequence.next())
            throw CLegacyException("missing variant alternative index");
        sequence.beginItem();
        auto index =
            read_dispatch<std::uint32_t>(static_cast<ConfiguredFormats*>(nullptr), f, in, child);
        sequence.item();
        if (index >= type.alternativeCount() || !sequence.next())
            throw CLegacyException("invalid or missing variant alternative");
        sequence.beginItem();
        auto opaque_context = child;
        opaque_context.limits().m_maxString = c.limits().m_maxGraphBytes;
        auto value = f.m_pReadGeneric(in, opaque_context);
        sequence.item();
        sequence.finish();
        std::istringstream body(value.render());
        visit(body, *type.alternativeType(index), child);
    } else if (type.kind() == TypeKind::ASSOCIATIVE) {
        auto capture = [&](const CContext& child) {
            auto opaque = child;
            opaque.limits().m_maxString = c.limits().m_maxGraphBytes;
            return f.m_pReadGeneric(in, opaque);
        };
        read_associative(in, f, c, capture, capture, [&](CGenericValue, CGenericValue value) {
            std::istringstream body(value.render());
            visit(body, *type.mappedType(), c.sequenceElement().sequenceElement());
            return true;
        });
    } else if (type.elementType() &&
               (type.kind() == TypeKind::ARRAY || type.kind() == TypeKind::SEQUENCE ||
                type.kind() == TypeKind::OPTIONAL)) {
        auto child = c.sequenceElement();
        auto opaque_context = child;
        opaque_context.limits().m_maxString = c.limits().m_maxGraphBytes;
        auto sequence = sequence_reader(in, f,
                                        type.kind() == TypeKind::OPTIONAL
                                            ? std::min<std::size_t>(1, c.limits().m_maxCollection)
                                            : c.limits().m_maxCollection,
                                        c);
        while (sequence.next()) {
            sequence.beginItem();
            auto value = f.m_pReadGeneric(in, opaque_context);
            sequence.item();
            std::istringstream body(value.render());
            visit(body, *type.elementType(), child);
        }
        sequence.finish();
    }
}

/// Visit the structurally described dynamic entries without decoding native values.
template <class Visit>
void scan_dynamic_references(const CGenericValue& value, const CFormat& f, const CContext& c,
                             Visit&& visit) {
    std::istringstream body(value.render());
    auto opaque = c;
    opaque.limits().m_maxString = c.limits().m_maxGraphBytes;
    read_dynamic_entries(body, f, c, [&](auto&, auto&, const CType& type, const CContext& item) {
        auto captured = f.m_pReadGeneric(body, opaque);
        std::istringstream member(captured.render());
        visit(member, type, item);
    });
}
} // namespace lo6rs::serialization::detail
