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
    if (type.kind() == TypeKind::ASSOCIATIVE) {
        auto capture = [&](const CContext& child) {
            auto opaque = child;
            opaque.max_string = c.max_graph_bytes;
            return f.read_generic(in, opaque);
        };
        read_associative(in, f, c, capture, capture, [&](CGenericValue, CGenericValue value) {
            std::istringstream body(value.render());
            visit(body, *type.mappedType(), c.sequence_element().sequence_element());
            return true;
        });
    } else if (type.elementType() &&
               (type.kind() == TypeKind::ARRAY || type.kind() == TypeKind::SEQUENCE ||
                type.kind() == TypeKind::OPTIONAL)) {
        auto child = c.sequence_element();
        auto opaque_context = child;
        opaque_context.max_string = c.max_graph_bytes;
        auto sequence = sequence_reader(in, f,
                                        type.kind() == TypeKind::OPTIONAL
                                            ? std::min<std::size_t>(1, c.max_collection)
                                            : c.max_collection,
                                        c);
        while (sequence.next()) {
            sequence.begin_item();
            auto value = f.read_generic(in, opaque_context);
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
    opaque.max_string = c.max_graph_bytes;
    read_dynamic_entries(body, f, c, [&](auto&, auto&, const CType& type, const CContext& item) {
        auto captured = f.read_generic(body, opaque);
        std::istringstream member(captured.render());
        visit(member, type, item);
    });
}
} // namespace lo6rs::serialization::detail
