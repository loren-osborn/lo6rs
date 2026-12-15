/** @file
 * @brief Replacement preflight for privately reconstructed structural trees.
 */
#pragma once
#include <lo6rs/serialization/metadata_coverage.hpp>
#include <lo6rs/reflection/class_info.hpp>

namespace lo6rs::serialization::detail {
// Existing owned subtrees are replaced, not patched. Refuse to discard
// attached metadata or traverse unsupported ownership/collection shapes.
inline void require_replaceable_record_value(const CType& type, const void* storage_ptr,
                                             const CContext& c,
                                             memory::UnorderedSet<const CObject*>& seen) {
    if (type.kind() == TypeKind::OBJECT ||
        type.objectReferenceKind() == ObjectReferenceKind::SHARED) {
        const auto* object_ptr = type.objectTarget(storage_ptr);
        if (!object_ptr) {
            if (type.kind() == TypeKind::OBJECT)
                throw CLegacyException("uninspectable object in replaced structural tree");
            return;
        }
        if (!seen.insert(object_ptr).second)
            throw CLegacyException("repeated object identity in replaced structural tree");
        const auto child = c.nested();
        CObjectMetadataCoverage::fixedFields().requireSupported(*object_ptr);
        if (object_ptr->definitionObject() || !child.classVisible(object_ptr->GetClassInfo()))
            throw CLegacyException("unavailable object in replaced structural tree");
        for (const auto* property_ptr : object_ptr->GetClassInfo().properties())
            require_replaceable_record_value(property_ptr->type(),
                                             property_ptr->address(*object_ptr), child, seen);
    } else if (type.kind() == TypeKind::ARRAY || type.kind() == TypeKind::SEQUENCE ||
               type.kind() == TypeKind::OPTIONAL) {
        const auto* element_ptr = type.elementType();
        if (!element_ptr)
            throw CLegacyException("uninspectable collection in replaced structural tree");
        const auto size = type.elementCount(storage_ptr);
        if (size > c.limits().m_maxCollection)
            throw CLegacyException("replaced structural tree collection exceeds limit");
        const auto child = c.nested();
        for (std::size_t i = 0; i < size; ++i)
            require_replaceable_record_value(*element_ptr, type.elementAddress(storage_ptr, i),
                                             child, seen);
    } else if (type.objectReferenceKind() != ObjectReferenceKind::NONE ||
               type.kind() == TypeKind::ASSOCIATIVE || type.kind() == TypeKind::VARIANT) {
        throw CLegacyException("unsupported relationship in replaced structural tree");
    } else {
        type.requireReadReplacement(storage_ptr);
    }
}
} // namespace lo6rs::serialization::detail
