/** @file
 * @brief Replacement preflight for privately reconstructed structural trees.
 */
#pragma once
#include <lo6rs/serialization/metadata_coverage.hpp>
#include <lo6rs/reflection/class_info.hpp>

namespace lo6rs::serialization::detail {
// Existing owned subtrees are replaced, not patched. Refuse to discard
// attached metadata or traverse unsupported ownership/collection shapes.
inline CResult<std::monostate>
replaceable_record_value_impl(const CType& type, const void* storage_ptr, const CContext& c,
                              memory::UnorderedSet<const CObject*>& seen,
                              CCallStackDebugContext& ctx) {
    using Status = CResult<std::monostate>;
    if (type.kind() == TypeKind::OBJECT ||
        type.objectReferenceKind() == ObjectReferenceKind::SHARED) {
        const auto* object_ptr = type.objectTarget(storage_ptr);
        if (!object_ptr) {
            if (type.kind() == TypeKind::OBJECT)
                LO6RS_FAIL(ctx, CError("uninspectable object in replaced structural tree"));
            return std::monostate{};
        }
        if (!seen.insert(object_ptr).second)
            LO6RS_FAIL(ctx, CError("repeated object identity in replaced structural tree"));
        auto child = c.nestedImpl(ctx);
        if (child.encounteredError())
            return Status::propagateFailure(child);
        auto coverage =
            CObjectMetadataCoverage::fixedFields().validateSupportedImpl(*object_ptr, ctx);
        if (coverage.encounteredError())
            return coverage;
        if (object_ptr->definitionObject() ||
            !child.value().classVisible(object_ptr->GetClassInfo()))
            LO6RS_FAIL(ctx, CError("unavailable object in replaced structural tree"));
        for (const auto* property_ptr : object_ptr->GetClassInfo().properties()) {
            auto address = property_ptr->addressImpl(*object_ptr, ctx);
            if (address.encounteredError())
                return Status::propagateFailure(address);
            auto valid = replaceable_record_value_impl(property_ptr->type(), address.value(),
                                                       child.value(), seen, ctx);
            if (valid.encounteredError())
                return valid;
        }
    } else if (type.kind() == TypeKind::ARRAY || type.kind() == TypeKind::SEQUENCE ||
               type.kind() == TypeKind::OPTIONAL) {
        const auto* element_ptr = type.elementType();
        if (!element_ptr)
            LO6RS_FAIL(ctx, CError("uninspectable collection in replaced structural tree"));
        const auto available = type.tryCapability<CCollectionCapability>();
        const auto* collection = available.hasValue() ? available.value() : nullptr;
        auto count = [&]() -> CResult<std::size_t> {
#if LO6RS_HAS_EXCEPTIONS
            if (!collection || !collection->m_pElementCountImpl)
                return type.elementCount(storage_ptr);
#endif
            return type.elementCountImpl(storage_ptr, ctx);
        }();
        if (count.encounteredError())
            return Status::propagateFailure(count);
        if (count.value() > c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("replaced structural tree collection exceeds limit"));
        auto child = c.nestedImpl(ctx);
        if (child.encounteredError())
            return Status::propagateFailure(child);
        for (std::size_t i = 0; i < count.value(); ++i) {
            auto address = [&]() -> CResult<const void*> {
#if LO6RS_HAS_EXCEPTIONS
                if (!collection || !collection->m_pConstElementAddressImpl)
                    return type.elementAddress(storage_ptr, i);
#endif
                return type.elementAddressImpl(storage_ptr, i, ctx);
            }();
            if (address.encounteredError())
                return Status::propagateFailure(address);
            auto valid = replaceable_record_value_impl(*element_ptr, address.value(), child.value(),
                                                       seen, ctx);
            if (valid.encounteredError())
                return valid;
        }
    } else if (type.objectReferenceKind() != ObjectReferenceKind::NONE ||
               type.kind() == TypeKind::ASSOCIATIVE || type.kind() == TypeKind::VARIANT) {
        LO6RS_FAIL(ctx, CError("unsupported relationship in replaced structural tree"));
    } else {
#if LO6RS_HAS_EXCEPTIONS
        if (!type.supportsResultValueOperations()) {
            type.requireReadReplacement(storage_ptr);
            return std::monostate{};
        }
#endif
        return type.requireReadReplacementImpl(storage_ptr, ctx);
    }
    return std::monostate{};
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline void require_replaceable_record_value(const CType& type, const void* storage_ptr,
                                             const CContext& c,
                                             memory::UnorderedSet<const CObject*>& seen) {
    CCallStackDebugContext ctx;
    (void)legacy_result_value(replaceable_record_value_impl(type, storage_ptr, c, seen, ctx));
}
#endif
} // namespace lo6rs::serialization::detail
