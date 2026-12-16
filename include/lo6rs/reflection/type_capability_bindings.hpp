/** @file
 * @brief Compile-time generation of erased descriptor capability tables.
 */
#pragma once
#include <lo6rs/reflection/type.hpp>

namespace lo6rs::detail {
// The expression's return type participates in substitution; an absent
// operation is never instantiated. Exact return and noexcept requirements
// match the erased contract (including the overloaded address/list operations).
template <class D, class R, class... A, class F>
constexpr void bind_operation(R (*&slot)(const CType&, A...), F) {
    if constexpr (requires(const D& descriptor, A... args) {
                      { F{}(descriptor, std::forward<A>(args)...) } -> std::same_as<R>;
                  }) {
        slot = [](const CType& descriptor, A... args) -> R {
            return F{}(static_cast<const D&>(descriptor), std::forward<A>(args)...);
        };
    }
}
template <class D, class R, class... A, class F>
constexpr void bind_noexcept_operation(R (*&slot)(const CType&, A...) noexcept, F) {
    if constexpr (requires(const D& descriptor, A... args) {
                      { F{}(descriptor, std::forward<A>(args)...) } noexcept -> std::same_as<R>;
                  }) {
        slot = [](const CType& descriptor, A... args) noexcept -> R {
            return F{}(static_cast<const D&>(descriptor), std::forward<A>(args)...);
        };
    }
}

// Distinct binder names avoid MSVC's ambiguous deduction of otherwise
// identical throwing and noexcept function-pointer overloads. The exact
// return type and noexcept contract still apply to each declared slot.
// One expression adapter handles all signatures; undefine the macros below.
#define LO6RS_BIND_OPERATION_WITH(binder, slot, method)                                            \
    binder<D>(result.slot,                                                                         \
              []<class E, class... A>(const E& descriptor, A&&... args) noexcept(                  \
                  noexcept(descriptor.method(std::forward<A>(args)...)))                           \
                  -> decltype(descriptor.method(std::forward<A>(args)...)) {                       \
                  return descriptor.method(std::forward<A>(args)...);                              \
              })
#define LO6RS_BIND_OPERATION(slot, method) LO6RS_BIND_OPERATION_WITH(bind_operation, slot, method)
#define LO6RS_BIND_NOEXCEPT_OPERATION(slot, method)                                                \
    LO6RS_BIND_OPERATION_WITH(bind_noexcept_operation, slot, method)

template <class D> constexpr CSemanticCapability bind_semantic_capability() {
    CSemanticCapability result;
    LO6RS_BIND_NOEXCEPT_OPERATION(m_pSemanticKind, capSemanticKind);
    return result;
}
template <class D>
inline constexpr auto bind_semantic_capability_table = bind_semantic_capability<D>();
template <class D> constexpr const CSemanticCapability* bind_semantic_capability_pointer() {
    constexpr auto& table = bind_semantic_capability_table<D>;
    if constexpr (table.m_pSemanticKind)
        return &table;
    else
        return nullptr;
}

template <class D> constexpr CNumericCapability bind_numeric_capability() {
    CNumericCapability result;
    LO6RS_BIND_NOEXCEPT_OPERATION(m_pNumericBounds, capNumericBounds);
    return result;
}
template <class D>
inline constexpr auto bind_numeric_capability_table = bind_numeric_capability<D>();
template <class D> constexpr const CNumericCapability* bind_numeric_capability_pointer() {
    constexpr auto& table = bind_numeric_capability_table<D>;
    if constexpr (table.m_pNumericBounds)
        return &table;
    else
        return nullptr;
}

template <class D> constexpr CEnumerationCapability bind_enumeration_capability() {
    CEnumerationCapability result;
    LO6RS_BIND_OPERATION(m_pChoices, capChoices);
    LO6RS_BIND_OPERATION(m_pEnumNameImpl, capEnumNameImpl);
    LO6RS_BIND_OPERATION(m_pEnumValueImpl, capEnumValueImpl);
    return result;
}
template <class D>
inline constexpr auto bind_enumeration_capability_table = bind_enumeration_capability<D>();
template <class D> constexpr const CEnumerationCapability* bind_enumeration_capability_pointer() {
    constexpr auto& table = bind_enumeration_capability_table<D>;
    if constexpr (table.m_pChoices || table.m_pEnumNameImpl || table.m_pEnumValueImpl)
        return &table;
    else
        return nullptr;
}

template <class D> constexpr CBitfieldCapability bind_bitfield_capability() {
    CBitfieldCapability result;
    LO6RS_BIND_NOEXCEPT_OPERATION(m_pBitfieldMembers, capBitfieldMembers);
    LO6RS_BIND_OPERATION(m_pBitfieldGet, capBitfieldGet);
    LO6RS_BIND_OPERATION(m_pBitfieldSet, capBitfieldSet);
    LO6RS_BIND_OPERATION(m_pBitfieldGetImpl, capBitfieldGetImpl);
    LO6RS_BIND_OPERATION(m_pBitfieldSetImpl, capBitfieldSetImpl);
    return result;
}
template <class D>
inline constexpr auto bind_bitfield_capability_table = bind_bitfield_capability<D>();
template <class D> constexpr const CBitfieldCapability* bind_bitfield_capability_pointer() {
    constexpr auto& table = bind_bitfield_capability_table<D>;
    if constexpr (table.m_pBitfieldMembers || table.m_pBitfieldGet || table.m_pBitfieldSet ||
                  table.m_pBitfieldGetImpl || table.m_pBitfieldSetImpl)
        return &table;
    else
        return nullptr;
}

template <class D> constexpr CElementTypeCapability bind_element_type_capability() {
    CElementTypeCapability result;
    LO6RS_BIND_NOEXCEPT_OPERATION(m_pElementType, capElementType);
    return result;
}
template <class D>
inline constexpr auto bind_element_type_capability_table = bind_element_type_capability<D>();
template <class D> constexpr const CElementTypeCapability* bind_element_type_capability_pointer() {
    constexpr auto& table = bind_element_type_capability_table<D>;
    if constexpr (table.m_pElementType)
        return &table;
    else
        return nullptr;
}

template <class D> constexpr CCollectionCapability bind_collection_capability() {
    CCollectionCapability result;
    LO6RS_BIND_NOEXCEPT_OPERATION(m_pFixedExtent, capFixedExtent);
    LO6RS_BIND_OPERATION(m_pElements, capElements);
    LO6RS_BIND_OPERATION(m_pCompose, capCompose);
    LO6RS_BIND_OPERATION(m_pElementCount, capElementCount);
    LO6RS_BIND_OPERATION(m_pConstElementAddress, capElementAddress);
    LO6RS_BIND_OPERATION(m_pMutableElementAddress, capElementAddress);
    LO6RS_BIND_OPERATION(m_pElementsImpl, capElementsImpl);
    LO6RS_BIND_OPERATION(m_pComposeImpl, capComposeImpl);
    LO6RS_BIND_OPERATION(m_pElementCountImpl, capElementCountImpl);
    LO6RS_BIND_OPERATION(m_pConstElementAddressImpl, capElementAddressImpl);
    LO6RS_BIND_OPERATION(m_pMutableElementAddressImpl, capElementAddressImpl);
    return result;
}
template <class D>
inline constexpr auto bind_collection_capability_table = bind_collection_capability<D>();
template <class D> constexpr const CCollectionCapability* bind_collection_capability_pointer() {
    constexpr auto& table = bind_collection_capability_table<D>;
    if constexpr (table.m_pFixedExtent || table.m_pElements || table.m_pCompose ||
                  table.m_pElementCount || table.m_pConstElementAddress ||
                  table.m_pMutableElementAddress || table.m_pElementsImpl || table.m_pComposeImpl ||
                  table.m_pElementCountImpl || table.m_pConstElementAddressImpl ||
                  table.m_pMutableElementAddressImpl)
        return &table;
    else
        return nullptr;
}

template <class D> constexpr CAssociativeCapability bind_associative_capability() {
    CAssociativeCapability result;
    LO6RS_BIND_NOEXCEPT_OPERATION(m_pKeyType, capKeyType);
    LO6RS_BIND_NOEXCEPT_OPERATION(m_pMappedType, capMappedType);
    LO6RS_BIND_NOEXCEPT_OPERATION(m_pOrderedKeys, capOrderedKeys);
    LO6RS_BIND_OPERATION(m_pEntries, capEntries);
    LO6RS_BIND_OPERATION(m_pComposeEntries, capComposeEntries);
    LO6RS_BIND_OPERATION(m_pMapSet, capMapSet);
    LO6RS_BIND_OPERATION(m_pMapErase, capMapErase);
    LO6RS_BIND_OPERATION(m_pMapRename, capMapRename);
    LO6RS_BIND_OPERATION(m_pVisitMappedValues, capVisitMappedValues);
    LO6RS_BIND_OPERATION(m_pEntriesImpl, capEntriesImpl);
    LO6RS_BIND_OPERATION(m_pComposeEntriesImpl, capComposeEntriesImpl);
    LO6RS_BIND_OPERATION(m_pMapSetImpl, capMapSetImpl);
    LO6RS_BIND_OPERATION(m_pMapEraseImpl, capMapEraseImpl);
    LO6RS_BIND_OPERATION(m_pMapRenameImpl, capMapRenameImpl);
    return result;
}
template <class D>
inline constexpr auto bind_associative_capability_table = bind_associative_capability<D>();
template <class D> constexpr const CAssociativeCapability* bind_associative_capability_pointer() {
    constexpr auto& table = bind_associative_capability_table<D>;
    if constexpr (table.m_pKeyType || table.m_pMappedType || table.m_pOrderedKeys ||
                  table.m_pEntries || table.m_pComposeEntries || table.m_pMapSet ||
                  table.m_pMapErase || table.m_pMapRename || table.m_pVisitMappedValues ||
                  table.m_pEntriesImpl || table.m_pComposeEntriesImpl || table.m_pMapSetImpl ||
                  table.m_pMapEraseImpl || table.m_pMapRenameImpl)
        return &table;
    else
        return nullptr;
}

template <class D> constexpr CObjectCapability bind_object_capability() {
    CObjectCapability result;
    LO6RS_BIND_NOEXCEPT_OPERATION(m_pObjectReferenceKind, capObjectReferenceKind);
    LO6RS_BIND_NOEXCEPT_OPERATION(m_pClassAccessor, capClassAccessor);
    LO6RS_BIND_OPERATION(m_pObjectTarget, capObjectTarget);
    LO6RS_BIND_NOEXCEPT_OPERATION(m_pCanFollowUnboundObject, capCanFollowUnboundObject);
    LO6RS_BIND_OPERATION(m_pObjectFromValue, capObjectFromValue);
    LO6RS_BIND_OPERATION(m_pObjectValue, capObjectValue);
    LO6RS_BIND_OPERATION(m_pObjectFromValueImpl, capObjectFromValueImpl);
    LO6RS_BIND_OPERATION(m_pObjectValueImpl, capObjectValueImpl);
    return result;
}
template <class D> inline constexpr auto bind_object_capability_table = bind_object_capability<D>();
template <class D> constexpr const CObjectCapability* bind_object_capability_pointer() {
    constexpr auto& table = bind_object_capability_table<D>;
    if constexpr (table.m_pObjectReferenceKind || table.m_pClassAccessor || table.m_pObjectTarget ||
                  table.m_pCanFollowUnboundObject || table.m_pObjectFromValue ||
                  table.m_pObjectValue || table.m_pObjectFromValueImpl || table.m_pObjectValueImpl)
        return &table;
    else
        return nullptr;
}

template <class D> constexpr CListCapability bind_list_capability() {
    CListCapability result;
    LO6RS_BIND_OPERATION(m_pTargetList, capTargetList);
    LO6RS_BIND_OPERATION(m_pTargetListFor, capTargetListFor);
    LO6RS_BIND_OPERATION(m_pContextTargetList, capTargetList);
    LO6RS_BIND_OPERATION(m_pListValueLike, capListValueLike);
    LO6RS_BIND_OPERATION(m_pListIndex, capListIndex);
    LO6RS_BIND_OPERATION(m_pListValue, capListValue);
    return result;
}
template <class D> inline constexpr auto bind_list_capability_table = bind_list_capability<D>();
template <class D> constexpr const CListCapability* bind_list_capability_pointer() {
    constexpr auto& table = bind_list_capability_table<D>;
    if constexpr (table.m_pTargetList || table.m_pTargetListFor || table.m_pContextTargetList ||
                  table.m_pListValueLike || table.m_pListIndex || table.m_pListValue)
        return &table;
    else
        return nullptr;
}

template <class D> constexpr CReferenceCapability bind_reference_capability() {
    CReferenceCapability result;
    LO6RS_BIND_NOEXCEPT_OPERATION(m_pPointeeConst, capPointeeConst);
    LO6RS_BIND_OPERATION(m_pDereference, capDereference);
    return result;
}
template <class D>
inline constexpr auto bind_reference_capability_table = bind_reference_capability<D>();
template <class D> constexpr const CReferenceCapability* bind_reference_capability_pointer() {
    constexpr auto& table = bind_reference_capability_table<D>;
    if constexpr (table.m_pPointeeConst || table.m_pDereference)
        return &table;
    else
        return nullptr;
}

template <class D> constexpr CNullableCapability bind_nullable_capability() {
    CNullableCapability result;
    LO6RS_BIND_NOEXCEPT_OPERATION(m_pNullable, capNullable);
    return result;
}
template <class D>
inline constexpr auto bind_nullable_capability_table = bind_nullable_capability<D>();
template <class D> constexpr const CNullableCapability* bind_nullable_capability_pointer() {
    constexpr auto& table = bind_nullable_capability_table<D>;
    if constexpr (table.m_pNullable)
        return &table;
    else
        return nullptr;
}

template <class D> constexpr CResourceTraversalCapability bind_resource_traversal_capability() {
    CResourceTraversalCapability result;
    LO6RS_BIND_OPERATION(m_pVisitResourceReferences, capVisitResourceReferences);
    return result;
}
template <class D>
inline constexpr auto bind_resource_traversal_capability_table =
    bind_resource_traversal_capability<D>();
template <class D>
constexpr const CResourceTraversalCapability* bind_resource_traversal_capability_pointer() {
    constexpr auto& table = bind_resource_traversal_capability_table<D>;
    if constexpr (table.m_pVisitResourceReferences)
        return &table;
    else
        return nullptr;
}

template <class D> constexpr CVariantCapability bind_variant_capability() {
    CVariantCapability result;
    LO6RS_BIND_NOEXCEPT_OPERATION(m_pAlternativeCount, capAlternativeCount);
    LO6RS_BIND_OPERATION(m_pAlternativeType, capAlternativeType);
    LO6RS_BIND_OPERATION(m_pActiveAlternative, capActiveAlternative);
    LO6RS_BIND_OPERATION(m_pAlternativeIndex, capAlternativeIndex);
    LO6RS_BIND_OPERATION(m_pAlternativeValue, capAlternativeValue);
    LO6RS_BIND_OPERATION(m_pComposeAlternative, capComposeAlternative);
    LO6RS_BIND_OPERATION(m_pAlternativeAddress, capAlternativeAddress);
    LO6RS_BIND_OPERATION(m_pAlternativeTypeImpl, capAlternativeTypeImpl);
    LO6RS_BIND_OPERATION(m_pActiveAlternativeImpl, capActiveAlternativeImpl);
    LO6RS_BIND_OPERATION(m_pAlternativeIndexImpl, capAlternativeIndexImpl);
    LO6RS_BIND_OPERATION(m_pAlternativeValueImpl, capAlternativeValueImpl);
    LO6RS_BIND_OPERATION(m_pComposeAlternativeImpl, capComposeAlternativeImpl);
    LO6RS_BIND_OPERATION(m_pAlternativeAddressImpl, capAlternativeAddressImpl);
    return result;
}
template <class D>
inline constexpr auto bind_variant_capability_table = bind_variant_capability<D>();
template <class D> constexpr const CVariantCapability* bind_variant_capability_pointer() {
    if constexpr (VariantDescriptor<D>)
        return &bind_variant_capability_table<D>;
    else
        return nullptr;
}

template <class D> constexpr CFallbackStorageCapability bind_fallback_storage() {
    CFallbackStorageCapability result;
    LO6RS_BIND_OPERATION(m_pToDouble, capFallbackDouble);
    LO6RS_BIND_OPERATION(m_pFromDouble, capFallbackFromDouble);
    LO6RS_BIND_OPERATION(m_pToWord, capFallbackWord);
    LO6RS_BIND_OPERATION(m_pFromWord, capFallbackFromWord);
    LO6RS_BIND_OPERATION(m_pToObject, capFallbackObject);
    LO6RS_BIND_OPERATION(m_pFromObject, capFallbackFromObject);
    return result;
}
template <class D> inline constexpr auto bind_fallback_storage_table = bind_fallback_storage<D>();
template <class D> constexpr const CFallbackStorageCapability* bind_fallback_storage_pointer() {
    constexpr auto& table = bind_fallback_storage_table<D>;
    if constexpr ((table.m_pToDouble && table.m_pFromDouble) ||
                  (table.m_pToWord && table.m_pFromWord) ||
                  (table.m_pToObject && table.m_pFromObject))
        return &table;
    else
        return nullptr;
}

template <class D> constexpr CBinaryLayoutCapability bind_binary_layout_capability() {
    CBinaryLayoutCapability result;
    LO6RS_BIND_OPERATION(m_pBinaryTypeLayout, capBinaryTypeLayout);
    return result;
}
template <class D>
inline constexpr auto bind_binary_layout_capability_table = bind_binary_layout_capability<D>();
template <class D>
constexpr const CBinaryLayoutCapability* bind_binary_layout_capability_pointer() {
    constexpr auto& table = bind_binary_layout_capability_table<D>;
    if constexpr (table.m_pBinaryTypeLayout)
        return &table;
    else
        return nullptr;
}

#undef LO6RS_BIND_NOEXCEPT_OPERATION
#undef LO6RS_BIND_OPERATION
#undef LO6RS_BIND_OPERATION_WITH

template <class D>
inline constexpr CTypeCapabilities descriptor_capabilities{
    bind_semantic_capability_pointer<D>(),     bind_numeric_capability_pointer<D>(),
    bind_enumeration_capability_pointer<D>(),  bind_bitfield_capability_pointer<D>(),
    bind_element_type_capability_pointer<D>(), bind_collection_capability_pointer<D>(),
    bind_associative_capability_pointer<D>(),  bind_object_capability_pointer<D>(),
    bind_list_capability_pointer<D>(),         bind_reference_capability_pointer<D>(),
    bind_nullable_capability_pointer<D>(),     bind_resource_traversal_capability_pointer<D>(),
    bind_variant_capability_pointer<D>(),      bind_fallback_storage_pointer<D>(),
    bind_binary_layout_capability_pointer<D>()};
} // namespace lo6rs::detail

namespace lo6rs {
/// CRTP bridge: the descriptor implements ordinary (nonvirtual) operations.
/// A concept-constrained caller uses those operations directly; an erased
/// caller uses the same operations through one shared table per Derived.
/// Base must have a single accessible nonvirtual CType base.
template <class Derived, class Base> class CCapabilityType : public Base {
    friend Derived;
    CCapabilityType() = default;
    CCapabilityType(const CCapabilityType&) = default;
    CCapabilityType(CCapabilityType&&) = default;
    CCapabilityType& operator=(const CCapabilityType&) = default;
    CCapabilityType& operator=(CCapabilityType&&) = default;
    template <class... A> explicit CCapabilityType(A&&... args) : Base(std::forward<A>(args)...) {}

public:
    // Optional native metaclass identity. A concrete descriptor without a
    // published metaclass truthfully reports its reflected base, never an
    // unrelated class. Its exact static accessor rejects absent registration.
    using Lo6rsDescriptorSelf = Derived;
    using Lo6rsNativeCastSelf = Derived;
    using Lo6rsParent = CType;
    static const CClassInfo& GetStaticClassInfo() {
        return detail::descriptor_class<Derived>();
    }
    const CClassInfo& GetClassInfo() const override {
        if (detail::g_pDescriptorClass<Derived>)
            return GetStaticClassInfo();
        return Base::GetClassInfo();
    }

protected:
    const void* nativeAddress(detail::CNativeClassId type) const noexcept override {
        if (type == detail::native_class_id<Derived>())
            return static_cast<const Derived*>(this);
        return Base::nativeAddress(type);
    }
    detail::CNativeClassId nativeExactClass() const noexcept override {
        return detail::native_class_id<Derived>();
    }
    const CTypeCapabilities& capabilityTable() const noexcept final {
        return detail::descriptor_capabilities<Derived>;
    }
};
} // namespace lo6rs
