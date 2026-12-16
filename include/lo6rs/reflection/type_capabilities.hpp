/** @file
 * @brief Specialized semantic descriptor operations and capability concepts.
 */
#pragma once
#include <lo6rs/metadata_contract.hpp>
#include <lo6rs/reflection/class_reference.hpp>
#include <lo6rs/formats/contracts.hpp>
#include <lo6rs/binary/layouts.hpp>
#include <concepts>
#include <cstdint>
#include <functional>
#include <iosfwd>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace lo6rs {
namespace serialization {
struct CFormat;
struct CContext;
} // namespace serialization
class CClassInfo;
class CProperty;
class CObject;
class CListBase;
namespace resources {
class CResourceList;
}
using ResourceReferenceVisitor = std::function<void(const resources::CResourceList&, std::int32_t)>;
enum class ObjectReferenceKind { NONE, BORROWED, SHARED, WEAK };
enum class TypeKind {
    VALUE,
    INTEGER,
    FLOATING,
    POINTER,
    REFERENCE,
    ARRAY,
    SEQUENCE,
    LIST_ITEM,
    OBJECT,
    OPTIONAL,
    ENUMERATION,
    VOID_TYPE,
    BITFIELD,
    ASSOCIATIVE,
    BLOB,
    IMAGE,
    VARIANT
};
/// Semantic presentation identity, independent of structural kind and wire shape.
enum class SemanticKind { NONE, POINT, LINE, RECTANGLE, POLYGON, COLOR, LOCALIZED_STRING };
using AssociativeEntries = std::vector<std::pair<memory::any, memory::any>>;
struct CNumericBounds {
    long double m_minimum, m_maximum;
};
class CType;
struct CBitfieldMember {
    CName m_name;
    std::size_t m_offset, m_width;
    std::shared_ptr<const CType> m_pType;
};
// Runtime views are immutable per concrete descriptor class. Each operation
// receives the actual descriptor instance, never a cached property value.
// A null operation means that the concrete descriptor does not supply it.
struct CSemanticCapability {
    SemanticKind (*m_pSemanticKind)(const CType&) noexcept = nullptr;
};
struct CNumericCapability {
    std::optional<CNumericBounds> (*m_pNumericBounds)(const CType&) noexcept = nullptr;
};
struct CEnumerationCapability {
    std::vector<CName> (*m_pChoices)(const CType&) = nullptr;
    CResult<std::string> (*m_pEnumNameImpl)(const CType&, const memory::any&,
                                            CCallStackDebugContext&) = nullptr;
    CResult<memory::any> (*m_pEnumValueImpl)(const CType&, std::string_view,
                                             CCallStackDebugContext&) = nullptr;
};
struct CBitfieldCapability {
    std::span<const CBitfieldMember> (*m_pBitfieldMembers)(const CType&) noexcept = nullptr;
    memory::any (*m_pBitfieldGet)(const CType&, const memory::any&, std::string_view) = nullptr;
    memory::any (*m_pBitfieldSet)(const CType&, const memory::any&, std::string_view,
                                  const memory::any&) = nullptr;
    CResult<memory::any> (*m_pBitfieldGetImpl)(const CType&, const memory::any&, std::string_view,
                                               CCallStackDebugContext&) = nullptr;
    CResult<memory::any> (*m_pBitfieldSetImpl)(const CType&, const memory::any&, std::string_view,
                                               const memory::any&,
                                               CCallStackDebugContext&) = nullptr;
};
struct CElementTypeCapability {
    const CType* (*m_pElementType)(const CType&) noexcept = nullptr;
};
struct CCollectionCapability {
    std::optional<std::size_t> (*m_pFixedExtent)(const CType&) noexcept = nullptr;
    std::vector<memory::any> (*m_pElements)(const CType&, const memory::any&) = nullptr;
    memory::any (*m_pCompose)(const CType&, const std::vector<memory::any>&) = nullptr;
    std::size_t (*m_pElementCount)(const CType&, const void*) = nullptr;
    const void* (*m_pConstElementAddress)(const CType&, const void*, std::size_t) = nullptr;
    void* (*m_pMutableElementAddress)(const CType&, void*, std::size_t) = nullptr;
    CResult<std::vector<memory::any>> (*m_pElementsImpl)(const CType&, const memory::any&,
                                                         CCallStackDebugContext&) = nullptr;
    CResult<memory::any> (*m_pComposeImpl)(const CType&, const std::vector<memory::any>&,
                                           CCallStackDebugContext&) = nullptr;
    CResult<std::size_t> (*m_pElementCountImpl)(const CType&, const void*,
                                                CCallStackDebugContext&) = nullptr;
    CResult<const void*> (*m_pConstElementAddressImpl)(const CType&, const void*, std::size_t,
                                                       CCallStackDebugContext&) = nullptr;
    CResult<void*> (*m_pMutableElementAddressImpl)(const CType&, void*, std::size_t,
                                                   CCallStackDebugContext&) = nullptr;
};
struct CAssociativeCapability {
    const CType* (*m_pKeyType)(const CType&) noexcept = nullptr;
    const CType* (*m_pMappedType)(const CType&) noexcept = nullptr;
    bool (*m_pOrderedKeys)(const CType&) noexcept = nullptr;
    AssociativeEntries (*m_pEntries)(const CType&, const memory::any&) = nullptr;
    memory::any (*m_pComposeEntries)(const CType&, const AssociativeEntries&) = nullptr;
    memory::any (*m_pMapSet)(const CType&, const memory::any&, const memory::any&,
                             const memory::any&) = nullptr;
    memory::any (*m_pMapErase)(const CType&, const memory::any&, const memory::any&) = nullptr;
    memory::any (*m_pMapRename)(const CType&, const memory::any&, const memory::any&,
                                const memory::any&) = nullptr;
    void (*m_pVisitMappedValues)(const CType&, void*, const std::function<void(void*)>&) = nullptr;
    CResult<AssociativeEntries> (*m_pEntriesImpl)(const CType&, const memory::any&,
                                                  CCallStackDebugContext&) = nullptr;
    CResult<memory::any> (*m_pComposeEntriesImpl)(const CType&, const AssociativeEntries&,
                                                  CCallStackDebugContext&) = nullptr;
    CResult<memory::any> (*m_pMapSetImpl)(const CType&, const memory::any&, const memory::any&,
                                          const memory::any&, CCallStackDebugContext&) = nullptr;
    CResult<memory::any> (*m_pMapEraseImpl)(const CType&, const memory::any&, const memory::any&,
                                            CCallStackDebugContext&) = nullptr;
    CResult<memory::any> (*m_pMapRenameImpl)(const CType&, const memory::any&, const memory::any&,
                                             const memory::any&, CCallStackDebugContext&) = nullptr;
};
struct CObjectCapability {
    ObjectReferenceKind (*m_pObjectReferenceKind)(const CType&) noexcept = nullptr;
    ClassAccessor (*m_pClassAccessor)(const CType&) noexcept = nullptr;
    const CObject* (*m_pObjectTarget)(const CType&, const void*) = nullptr;
    bool (*m_pCanFollowUnboundObject)(const CType&) noexcept = nullptr;
    const CObject* (*m_pObjectFromValue)(const CType&, const memory::any&) = nullptr;
    memory::any (*m_pObjectValue)(const CType&, const CObject*, bool) = nullptr;
    CResult<const CObject*> (*m_pObjectFromValueImpl)(const CType&, const memory::any&,
                                                      CCallStackDebugContext&) = nullptr;
    CResult<memory::any> (*m_pObjectValueImpl)(const CType&, const CObject*, bool,
                                               CCallStackDebugContext&) = nullptr;
};
struct CListCapability {
    const CListBase* (*m_pTargetList)(const CType&) = nullptr;
    const CListBase* (*m_pTargetListFor)(const CType&, const memory::any&) = nullptr;
    const CListBase* (*m_pContextTargetList)(const CType&,
                                             const serialization::CContext&) = nullptr;
    memory::any (*m_pListValueLike)(const CType&, std::int32_t, const memory::any&) = nullptr;
    std::int32_t (*m_pListIndex)(const CType&, const memory::any&) = nullptr;
    memory::any (*m_pListValue)(const CType&, std::int32_t) = nullptr;
};
struct CReferenceCapability {
    bool (*m_pPointeeConst)(const CType&) noexcept = nullptr;
    const void* (*m_pDereference)(const CType&, const void*) = nullptr;
};
struct CNullableCapability {
    bool (*m_pNullable)(const CType&) noexcept = nullptr;
};
struct CVariantCapability {
    std::size_t (*m_pAlternativeCount)(const CType&) noexcept = nullptr;
    const CType* (*m_pAlternativeType)(const CType&, std::size_t) = nullptr;
    std::size_t (*m_pActiveAlternative)(const CType&, const memory::any&) = nullptr;
    std::size_t (*m_pAlternativeIndex)(const CType&, const void*) = nullptr;
    memory::any (*m_pAlternativeValue)(const CType&, const memory::any&) = nullptr;
    memory::any (*m_pComposeAlternative)(const CType&, std::size_t, const memory::any&) = nullptr;
    void* (*m_pAlternativeAddress)(const CType&, void*) = nullptr;
    CResult<const CType*> (*m_pAlternativeTypeImpl)(const CType&, std::size_t,
                                                    CCallStackDebugContext&) = nullptr;
    CResult<std::size_t> (*m_pActiveAlternativeImpl)(const CType&, const memory::any&,
                                                     CCallStackDebugContext&) = nullptr;
    CResult<std::size_t> (*m_pAlternativeIndexImpl)(const CType&, const void*,
                                                    CCallStackDebugContext&) = nullptr;
    CResult<memory::any> (*m_pAlternativeValueImpl)(const CType&, const memory::any&,
                                                    CCallStackDebugContext&) = nullptr;
    CResult<memory::any> (*m_pComposeAlternativeImpl)(const CType&, std::size_t, const memory::any&,
                                                      CCallStackDebugContext&) = nullptr;
    CResult<void*> (*m_pAlternativeAddressImpl)(const CType&, void*,
                                                CCallStackDebugContext&) = nullptr;
};
struct CResourceTraversalCapability {
    void (*m_pVisitResourceReferences)(const CType&, const void*,
                                       const ResourceReferenceVisitor&) = nullptr;
};
/// Lossless storage adapters generated from the concrete native type. These
/// do not change the descriptor's semantic identity or wire representation.
struct CFallbackStorageCapability {
    // A plain native descriptor's inherited adapters cannot silently opt a
    // custom lifetime implementation into compact storage.
    bool m_bRequiresDirectNativeStorage = false;
    std::optional<double> (*m_pToDouble)(const CType&, const memory::any&) = nullptr;
    memory::any (*m_pFromDouble)(const CType&, double) = nullptr;
    std::uint64_t (*m_pToWord)(const CType&, const memory::any&) = nullptr;
    memory::any (*m_pFromWord)(const CType&, std::uint64_t) = nullptr;
    std::shared_ptr<CObject> (*m_pToObject)(const CType&, const memory::any&) = nullptr;
    memory::any (*m_pFromObject)(const CType&, const std::shared_ptr<CObject>&) = nullptr;
};
/// Trusted native codec evidence, independent of native storage and semantic kind.
struct CBinaryLayoutCapability {
    std::optional<serialization::CBinaryTypeLayout> (*m_pBinaryTypeLayout)(const CType&) = nullptr;
};
/// Fixed tuple slots are resolved by C++ type at compile time. There is no
/// registry, hash lookup, allocation, RTTI or linear scan in runtime queries.
using CTypeCapabilities = std::tuple<
    const CSemanticCapability*, const CNumericCapability*, const CEnumerationCapability*,
    const CBitfieldCapability*, const CElementTypeCapability*, const CCollectionCapability*,
    const CAssociativeCapability*, const CObjectCapability*, const CListCapability*,
    const CReferenceCapability*, const CNullableCapability*, const CResourceTraversalCapability*,
    const CVariantCapability*, const CFallbackStorageCapability*, const CBinaryLayoutCapability*>;

template <class D>
concept NumericDescriptor = requires(const D& descriptor) {
    { descriptor.capNumericBounds() } noexcept -> std::same_as<std::optional<CNumericBounds>>;
};
template <class D>
concept EnumerationDescriptor = requires(const D& descriptor) {
    { descriptor.capChoices() } -> std::same_as<std::vector<CName>>;
    {
        descriptor.capEnumNameImpl(std::declval<const memory::any&>(),
                                   std::declval<CCallStackDebugContext&>())
    } -> std::same_as<CResult<std::string>>;
    {
        descriptor.capEnumValueImpl(std::declval<std::string_view>(),
                                    std::declval<CCallStackDebugContext&>())
    } -> std::same_as<CResult<memory::any>>;
};
template <class D>
concept BitfieldDescriptor = requires(const D& descriptor) {
    { descriptor.capBitfieldMembers() } noexcept -> std::same_as<std::span<const CBitfieldMember>>;
    {
        descriptor.capBitfieldGet(std::declval<const memory::any&>(),
                                  std::declval<std::string_view>())
    } -> std::same_as<memory::any>;
    {
        descriptor.capBitfieldSet(std::declval<const memory::any&>(),
                                  std::declval<std::string_view>(),
                                  std::declval<const memory::any&>())
    } -> std::same_as<memory::any>;
};
template <class D>
concept CollectionDescriptor = requires(const D& descriptor) {
    {
        descriptor.capElements(std::declval<const memory::any&>())
    } -> std::same_as<std::vector<memory::any>>;
    {
        descriptor.capCompose(std::declval<const std::vector<memory::any>&>())
    } -> std::same_as<memory::any>;
    { descriptor.capElementCount(std::declval<const void*>()) } -> std::same_as<std::size_t>;
    {
        descriptor.capElementAddress(std::declval<const void*>(), std::declval<std::size_t>())
    } -> std::same_as<const void*>;
    {
        descriptor.capElementAddress(std::declval<void*>(), std::declval<std::size_t>())
    } -> std::same_as<void*>;
};
template <class D>
concept AssociativeDescriptor = requires(const D& descriptor) {
    { descriptor.capKeyType() } noexcept -> std::same_as<const CType*>;
    { descriptor.capMappedType() } noexcept -> std::same_as<const CType*>;
    {
        descriptor.capEntries(std::declval<const memory::any&>())
    } -> std::same_as<AssociativeEntries>;
    {
        descriptor.capComposeEntries(std::declval<const AssociativeEntries&>())
    } -> std::same_as<memory::any>;
    {
        descriptor.capMapSet(std::declval<const memory::any&>(), std::declval<const memory::any&>(),
                             std::declval<const memory::any&>())
    } -> std::same_as<memory::any>;
    {
        descriptor.capMapErase(std::declval<const memory::any&>(),
                               std::declval<const memory::any&>())
    } -> std::same_as<memory::any>;
    {
        descriptor.capMapRename(std::declval<const memory::any&>(),
                                std::declval<const memory::any&>(),
                                std::declval<const memory::any&>())
    } -> std::same_as<memory::any>;
    {
        descriptor.capVisitMappedValues(std::declval<void*>(),
                                        std::declval<const std::function<void(void*)>&>())
    } -> std::same_as<void>;
};
template <class D>
concept ListDescriptor = requires(const D& descriptor) {
    { descriptor.capTargetList() } -> std::same_as<const CListBase*>;
    { descriptor.capListIndex(std::declval<const memory::any&>()) } -> std::same_as<std::int32_t>;
    { descriptor.capListValue(std::declval<std::int32_t>()) } -> std::same_as<memory::any>;
};
template <class D>
concept ResourceTraversingDescriptor = requires(const D& descriptor) {
    {
        descriptor.capVisitResourceReferences(std::declval<const void*>(),
                                              std::declval<const ResourceReferenceVisitor&>())
    } -> std::same_as<void>;
};
template <class D>
concept VariantDescriptor =
    requires(const D& descriptor, const memory::any& value, std::size_t index, void* storage_ptr) {
        { descriptor.capAlternativeCount() } noexcept -> std::same_as<std::size_t>;
        { descriptor.capAlternativeType(index) } -> std::same_as<const CType*>;
        { descriptor.capActiveAlternative(value) } -> std::same_as<std::size_t>;
        { descriptor.capAlternativeIndex(storage_ptr) } -> std::same_as<std::size_t>;
        { descriptor.capAlternativeValue(value) } -> std::same_as<memory::any>;
        { descriptor.capComposeAlternative(index, value) } -> std::same_as<memory::any>;
        { descriptor.capAlternativeAddress(storage_ptr) } -> std::same_as<void*>;
    };
/// The storage and semantic categories deliberately overlap, rather than
/// requiring an integer/enum/Boolean descriptor inheritance hierarchy.
template <class T>
concept PackedFieldStorage = std::integral<T> || std::is_enum_v<T>;
template <class D>
concept PackedFieldDescriptor =
    requires { typename D::Native; } && PackedFieldStorage<typename D::Native> &&
    (std::same_as<typename D::Native, bool> || EnumerationDescriptor<D> ||
     (std::integral<typename D::Native> && NumericDescriptor<D>));
} // namespace lo6rs
