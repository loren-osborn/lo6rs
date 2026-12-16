/** @file
 * @brief Semantic type descriptor and type-erased value/lifetime contract.
 */
#pragma once
#include <lo6rs/reflection/type_capabilities.hpp>
#include <lo6rs/failure_reporting.hpp>
#include <lo6rs/reflection/object_base.hpp>
#include <cstdint>
#include <functional>
#include <iosfwd>
#include <optional>
#include <span>
#include <stdexcept>
#include <ilcpl/type_identity.hpp>
#include <type_traits>
#include <vector>

namespace ilcpl {
class CNativeType;
}

namespace lo6rs {
namespace detail {
// Header-only value consumers need not link the class registry or metadata
// provider. The self-reflection layer installs these fixed accessors when used.
// No metaclass is constructed during native type construction.
template <class T> inline constinit const CClassInfo& (*g_pDescriptorClass)() = nullptr;
template <class T> const CClassInfo& descriptor_class() {
    if (!g_pDescriptorClass<T>)
        throw std::logic_error("include lo6rs/self_reflection.hpp and initialize self-reflection");
    return g_pDescriptorClass<T>();
}
} // namespace detail
/** Type-erased semantic contract for actual native C++ storage.
 * Validation, boxed snapshots, owned lifetimes and stream I/O are separate
 * operations. Unsupported optional capabilities must not be inferred from
 * native RTTI alone. Descriptors are shared as immutable values.
 */
class CType : public CObject {
protected:
    /// Default: no specialized operations. Concrete providers override this
    /// single hook with a compile-time-generated immutable table.
    virtual const CTypeCapabilities& capabilityTable() const noexcept {
        static constexpr CTypeCapabilities empty{};
        return empty;
    }

    template <class C> const C* capability() const noexcept {
        return std::get<const C*>(capabilityTable());
    }

public:
    CType() : CObject(ReflectionAccess::DEFINITION) {}
    /// Runtime discovery for erased descriptors; typed callers use concepts.
    template <class C> bool hasCapability() const noexcept {
        return capability<C>() != nullptr;
    }

    /// Borrow the immutable generated adapters; no registry lookup required.
    const CFallbackStorageCapability* fallbackStorageCapability() const noexcept {
        return capability<CFallbackStorageCapability>();
    }
    SemanticKind semanticKind() const noexcept {
        if (auto* ops_ptr = capability<CSemanticCapability>(); ops_ptr && ops_ptr->m_pSemanticKind)
            return ops_ptr->m_pSemanticKind(*this);
        return SemanticKind::NONE;
    }

    // Only physically contained owning resource-index values, not arbitrary
    // object pointers, participate in automatic catalog edge discovery.
    void visitResourceReferences(const void* storage_ptr,
                                 const ResourceReferenceVisitor& visit) const {
        if (auto* ops_ptr = capability<CResourceTraversalCapability>();
            ops_ptr && ops_ptr->m_pVisitResourceReferences)
            return ops_ptr->m_pVisitResourceReferences(*this, storage_ptr, visit);
    }
    ~CType() override = default;
    static const CClassInfo& GetStaticClassInfo() {
        return detail::descriptor_class<CType>();
    }
    LO6RS_DECLARE_NATIVE_CAST(CType, CObject);
    const CClassInfo& GetClassInfo() const override {
        return GetStaticClassInfo();
    }
    std::optional<CNumericBounds> numericBounds() const noexcept {
        if (auto* ops_ptr = capability<CNumericCapability>(); ops_ptr && ops_ptr->m_pNumericBounds)
            return ops_ptr->m_pNumericBounds(*this);
        return std::nullopt;
    }
    std::vector<CName> choices() const {
        if (auto* ops_ptr = capability<CEnumerationCapability>(); ops_ptr && ops_ptr->m_pChoices)
            return ops_ptr->m_pChoices(*this);
        return {};
    }
    std::span<const CBitfieldMember> bitfieldMembers() const noexcept {
        if (auto* ops_ptr = capability<CBitfieldCapability>();
            ops_ptr && ops_ptr->m_pBitfieldMembers)
            return ops_ptr->m_pBitfieldMembers(*this);
        return {};
    }
    CResult<memory::any> bitfieldGetImpl(const memory::any& value, std::string_view name,
                                         CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CBitfieldCapability>();
            ops_ptr && ops_ptr->m_pBitfieldGetImpl)
            return ops_ptr->m_pBitfieldGetImpl(*this, value, name, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "no result-native bitfield get"));
    }
    CResult<memory::any> bitfieldSetImpl(const memory::any& value, std::string_view name,
                                         const memory::any& next,
                                         CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CBitfieldCapability>();
            ops_ptr && ops_ptr->m_pBitfieldSetImpl)
            return ops_ptr->m_pBitfieldSetImpl(*this, value, name, next, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "no result-native bitfield set"));
    }
    CResult<const CBitfieldMember*> bitfieldMemberImpl(std::string_view name,
                                                       CCallStackDebugContext& ctx) const {
        for (const auto& member : bitfieldMembers())
            if (member.m_name.m_programmatic == name)
                return &member;
        LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "unknown bitfield member"));
    }
    memory::any bitfieldGet(const memory::any& value, std::string_view name) const {
        if (auto* ops_ptr = capability<CBitfieldCapability>(); ops_ptr && ops_ptr->m_pBitfieldGet)
            return ops_ptr->m_pBitfieldGet(*this, value, name);
        throw std::logic_error("not a bitfield");
    }
    memory::any bitfieldSet(const memory::any& value, std::string_view name,
                            const memory::any& next) const {
        if (auto* ops_ptr = capability<CBitfieldCapability>(); ops_ptr && ops_ptr->m_pBitfieldSet)
            return ops_ptr->m_pBitfieldSet(*this, value, name, next);
        throw std::logic_error("not a bitfield");
    }
    const CBitfieldMember& bitfieldMember(std::string_view name) const {
        for (auto& member : bitfieldMembers())
            if (member.m_name.m_programmatic == name)
                return member;
        throw std::out_of_range("unknown bitfield member");
    }
    /// Explicit physical evidence for the descriptor's own Binary codec.
    /// Not a declaration of compatibility or permission to accept input.
    std::optional<serialization::CBinaryTypeLayout> binaryTypeLayout() const {
        if (auto* ops_ptr = capability<CBinaryLayoutCapability>();
            ops_ptr && ops_ptr->m_pBinaryTypeLayout)
            return ops_ptr->m_pBinaryTypeLayout(*this);
        return std::nullopt;
    }
    virtual TypeKind kind() const noexcept {
        return TypeKind::VALUE;
    }
    ObjectReferenceKind objectReferenceKind() const noexcept {
        if (auto* ops_ptr = capability<CObjectCapability>();
            ops_ptr && ops_ptr->m_pObjectReferenceKind)
            return ops_ptr->m_pObjectReferenceKind(*this);
        return ObjectReferenceKind::NONE;
    }
    std::optional<std::size_t> fixedExtent() const noexcept {
        if (auto* ops_ptr = capability<CCollectionCapability>(); ops_ptr && ops_ptr->m_pFixedExtent)
            return ops_ptr->m_pFixedExtent(*this);
        return std::nullopt;
    }
    const CType* elementType() const noexcept {
        if (auto* ops_ptr = capability<CElementTypeCapability>();
            ops_ptr && ops_ptr->m_pElementType)
            return ops_ptr->m_pElementType(*this);
        return nullptr;
    }
    const CType* keyType() const noexcept {
        if (auto* ops_ptr = capability<CAssociativeCapability>(); ops_ptr && ops_ptr->m_pKeyType)
            return ops_ptr->m_pKeyType(*this);
        return nullptr;
    }
    const CType* mappedType() const noexcept {
        if (auto* ops_ptr = capability<CAssociativeCapability>(); ops_ptr && ops_ptr->m_pMappedType)
            return ops_ptr->m_pMappedType(*this);
        return nullptr;
    }
    bool orderedKeys() const noexcept {
        if (auto* ops_ptr = capability<CAssociativeCapability>();
            ops_ptr && ops_ptr->m_pOrderedKeys)
            return ops_ptr->m_pOrderedKeys(*this);
        return false;
    }
    CResult<AssociativeEntries> entriesImpl(const memory::any& value,
                                            CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CAssociativeCapability>();
            ops_ptr && ops_ptr->m_pEntriesImpl)
            return ops_ptr->m_pEntriesImpl(*this, value, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "no result-native associative operation"));
    }
    CResult<memory::any> composeEntriesImpl(const AssociativeEntries& entries,
                                            CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CAssociativeCapability>();
            ops_ptr && ops_ptr->m_pComposeEntriesImpl)
            return ops_ptr->m_pComposeEntriesImpl(*this, entries, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "no result-native associative operation"));
    }
    CResult<memory::any> mapSetImpl(const memory::any& current, const memory::any& key,
                                    const memory::any& value, CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CAssociativeCapability>(); ops_ptr && ops_ptr->m_pMapSetImpl)
            return ops_ptr->m_pMapSetImpl(*this, current, key, value, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "no result-native associative operation"));
    }
    CResult<memory::any> mapEraseImpl(const memory::any& current, const memory::any& key,
                                      CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CAssociativeCapability>();
            ops_ptr && ops_ptr->m_pMapEraseImpl)
            return ops_ptr->m_pMapEraseImpl(*this, current, key, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "no result-native associative operation"));
    }
    CResult<memory::any> mapRenameImpl(const memory::any& current, const memory::any& old_key,
                                       const memory::any& new_key,
                                       CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CAssociativeCapability>();
            ops_ptr && ops_ptr->m_pMapRenameImpl)
            return ops_ptr->m_pMapRenameImpl(*this, current, old_key, new_key, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "no result-native associative operation"));
    }
    AssociativeEntries entries(const memory::any& value) const {
        if (auto* ops_ptr = capability<CAssociativeCapability>(); ops_ptr && ops_ptr->m_pEntries)
            return ops_ptr->m_pEntries(*this, value);
        throw std::logic_error("not an associative collection");
    }
    memory::any composeEntries(const AssociativeEntries& entries) const {
        if (auto* ops_ptr = capability<CAssociativeCapability>();
            ops_ptr && ops_ptr->m_pComposeEntries)
            return ops_ptr->m_pComposeEntries(*this, entries);
        throw std::logic_error("not an associative collection");
    }
    memory::any mapSet(const memory::any& current, const memory::any& key,
                       const memory::any& value) const {
        if (auto* ops_ptr = capability<CAssociativeCapability>(); ops_ptr && ops_ptr->m_pMapSet)
            return ops_ptr->m_pMapSet(*this, current, key, value);
        throw std::logic_error("not an associative collection");
    }
    memory::any mapErase(const memory::any& current, const memory::any& key) const {
        if (auto* ops_ptr = capability<CAssociativeCapability>(); ops_ptr && ops_ptr->m_pMapErase)
            return ops_ptr->m_pMapErase(*this, current, key);
        throw std::logic_error("not an associative collection");
    }
    memory::any mapRename(const memory::any& current, const memory::any& old_key,
                          const memory::any& new_key) const {
        if (auto* ops_ptr = capability<CAssociativeCapability>(); ops_ptr && ops_ptr->m_pMapRename)
            return ops_ptr->m_pMapRename(*this, current, old_key, new_key);
        throw std::logic_error("not an associative collection");
    }
    // Visit only mutable mapped storage, never immutable native keys.
    void visitMappedValues(void* storage_ptr, const std::function<void(void*)>& visit) const {
        if (auto* ops_ptr = capability<CAssociativeCapability>();
            ops_ptr && ops_ptr->m_pVisitMappedValues)
            return ops_ptr->m_pVisitMappedValues(*this, storage_ptr, visit);
        throw std::logic_error("not an associative collection");
    }
    ClassAccessor classAccessor() const noexcept {
        if (auto* ops_ptr = capability<CObjectCapability>(); ops_ptr && ops_ptr->m_pClassAccessor)
            return ops_ptr->m_pClassAccessor(*this);
        return nullptr;
    }
    const CClassInfo* referencedClass() const {
        auto f_ptr = classAccessor();
        return f_ptr ? &f_ptr() : nullptr;
    }
    const CListBase* targetList() const {
        if (auto* ops_ptr = capability<CListCapability>(); ops_ptr && ops_ptr->m_pTargetList)
            return ops_ptr->m_pTargetList(*this);
        return nullptr;
    }
    /// List identity can belong to an individual value or asset environment.
    const CListBase* targetListFor(const memory::any& value) const {
        if (auto* ops_ptr = capability<CListCapability>(); ops_ptr && ops_ptr->m_pTargetListFor)
            return ops_ptr->m_pTargetListFor(*this, value);
        return targetList();
    }
    const CListBase* targetList(const serialization::CContext& context) const {
        if (auto* ops_ptr = capability<CListCapability>(); ops_ptr && ops_ptr->m_pContextTargetList)
            return ops_ptr->m_pContextTargetList(*this, context);
        return targetList();
    }
    memory::any listValueLike(std::int32_t id, const memory::any& value) const {
        if (auto* ops_ptr = capability<CListCapability>(); ops_ptr && ops_ptr->m_pListValueLike)
            return ops_ptr->m_pListValueLike(*this, id, value);
        return listValue(id);
    }
    std::int32_t listIndex(const memory::any& value) const {
        if (auto* ops_ptr = capability<CListCapability>(); ops_ptr && ops_ptr->m_pListIndex)
            return ops_ptr->m_pListIndex(*this, value);
        throw std::logic_error("not a list item type");
    }
    memory::any listValue(std::int32_t id) const {
        if (auto* ops_ptr = capability<CListCapability>(); ops_ptr && ops_ptr->m_pListValue)
            return ops_ptr->m_pListValue(*this, id);
        throw std::logic_error("not a list item type");
    }
    const CObject* objectTarget(const void* storage_ptr) const {
        if (auto* ops_ptr = capability<CObjectCapability>(); ops_ptr && ops_ptr->m_pObjectTarget)
            return ops_ptr->m_pObjectTarget(*this, storage_ptr);
        return nullptr;
    }
    // Inline objects and smart pointers can be inspected without a separate
    // application binding. Raw pointers need a known live identity.
    bool canFollowUnboundObject() const noexcept {
        if (auto* ops_ptr = capability<CObjectCapability>();
            ops_ptr && ops_ptr->m_pCanFollowUnboundObject)
            return ops_ptr->m_pCanFollowUnboundObject(*this);
        return false;
    }
    /// Checked reference inspection; null is a successful null observation.
    CResult<const CObject*> objectFromValueImpl(const memory::any& value,
                                                CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CObjectCapability>();
            ops_ptr && ops_ptr->m_pObjectFromValueImpl)
            return ops_ptr->m_pObjectFromValueImpl(*this, value, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "no result-native object reference inspection"));
    }
    /// Compose a borrowed, shared or weak value without manufacturing ownership.
    CResult<memory::any> objectValueImpl(const CObject* object_ptr, bool read_only_bool,
                                         CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CObjectCapability>(); ops_ptr && ops_ptr->m_pObjectValueImpl)
            return ops_ptr->m_pObjectValueImpl(*this, object_ptr, read_only_bool, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "no result-native object reference composition"));
    }
    const CObject* objectFromValue(const memory::any& value) const {
        if (auto* ops_ptr = capability<CObjectCapability>(); ops_ptr && ops_ptr->m_pObjectFromValue)
            return ops_ptr->m_pObjectFromValue(*this, value);
        throw std::logic_error("not an object pointer type");
    }
    memory::any objectValue(const CObject* object_ptr, bool read_only_bool = false) const {
        if (auto* ops_ptr = capability<CObjectCapability>(); ops_ptr && ops_ptr->m_pObjectValue)
            return ops_ptr->m_pObjectValue(*this, object_ptr, read_only_bool);
        throw std::logic_error("not an object pointer type");
    }
    bool pointeeConst() const noexcept {
        if (auto* ops_ptr = capability<CReferenceCapability>(); ops_ptr && ops_ptr->m_pPointeeConst)
            return ops_ptr->m_pPointeeConst(*this);
        return false;
    }
    /// Reject replacing initialized storage whose metadata cannot be retained
    /// by this descriptor. Independent of ordinary value validation: a read
    /// may correct an otherwise invalid scalar value. The address is non-null.
    virtual void requireReadReplacement(const void*) const {}
    virtual memory::any readDefault(std::istream&, const serialization::CFormat&,
                                    const serialization::CContext&) const = 0;
    virtual void writeValue(std::ostream&, const memory::any&, const serialization::CFormat&,
                            const serialization::CContext&) const = 0;
    virtual memory::any readValue(std::istream&, const void*, const serialization::CFormat&,
                                  const serialization::CContext&) const = 0;
    const void* dereference(const void* storage_ptr) const {
        if (auto* ops_ptr = capability<CReferenceCapability>(); ops_ptr && ops_ptr->m_pDereference)
            return ops_ptr->m_pDereference(*this, storage_ptr);
        throw std::logic_error("not dereferenceable");
    }
    bool nullable() const noexcept {
        if (auto* ops_ptr = capability<CNullableCapability>(); ops_ptr && ops_ptr->m_pNullable)
            return ops_ptr->m_pNullable(*this);
        return false;
    }

    CResult<std::vector<memory::any>> elementsImpl(const memory::any& value,
                                                   CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CCollectionCapability>();
            ops_ptr && ops_ptr->m_pElementsImpl)
            return ops_ptr->m_pElementsImpl(*this, value, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "no result-native collection operation"));
    }
    CResult<memory::any> composeImpl(const std::vector<memory::any>& values,
                                     CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CCollectionCapability>(); ops_ptr && ops_ptr->m_pComposeImpl)
            return ops_ptr->m_pComposeImpl(*this, values, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "no result-native collection operation"));
    }
    CResult<std::size_t> elementCountImpl(const void* storage_ptr,
                                          CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CCollectionCapability>();
            ops_ptr && ops_ptr->m_pElementCountImpl)
            return ops_ptr->m_pElementCountImpl(*this, storage_ptr, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "no result-native collection operation"));
    }
    CResult<const void*> elementAddressImpl(const void* storage_ptr, std::size_t index,
                                            CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CCollectionCapability>();
            ops_ptr && ops_ptr->m_pConstElementAddressImpl)
            return ops_ptr->m_pConstElementAddressImpl(*this, storage_ptr, index, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "no result-native collection operation"));
    }
    CResult<void*> elementAddressImpl(void* storage_ptr, std::size_t index,
                                      CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CCollectionCapability>();
            ops_ptr && ops_ptr->m_pMutableElementAddressImpl)
            return ops_ptr->m_pMutableElementAddressImpl(*this, storage_ptr, index, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "no result-native collection operation"));
    }
    std::vector<memory::any> elements(const memory::any& value) const {
        if (auto* ops_ptr = capability<CCollectionCapability>(); ops_ptr && ops_ptr->m_pElements)
            return ops_ptr->m_pElements(*this, value);
        throw std::logic_error("not a collection");
    }
    memory::any compose(const std::vector<memory::any>& values) const {
        if (auto* ops_ptr = capability<CCollectionCapability>(); ops_ptr && ops_ptr->m_pCompose)
            return ops_ptr->m_pCompose(*this, values);
        throw std::logic_error("not a collection");
    }
    /// Convert between boxed enum values and canonical programmatic names.
    CResult<std::string> enumNameImpl(const memory::any& value, CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CEnumerationCapability>();
            ops_ptr && ops_ptr->m_pEnumNameImpl)
            return ops_ptr->m_pEnumNameImpl(*this, value, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "not an enumeration"));
    }
    CResult<memory::any> enumValueImpl(std::string_view name, CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CEnumerationCapability>();
            ops_ptr && ops_ptr->m_pEnumValueImpl)
            return ops_ptr->m_pEnumValueImpl(*this, name, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "not an enumeration"));
    }
#if LO6RS_HAS_EXCEPTIONS
    // Temporary source-compatible adapters for legacy layout/editor/script consumers.
    std::string enumName(const memory::any& value) const {
        CCallStackDebugContext ctx;
        auto result = enumNameImpl(value, ctx);
        if (auto* error_ptr = result.getError()) {
            if (error_ptr->code() == ErrorCode::INVALID_BOXED_PROPERTY_TYPE)
                throw memory::bad_any_cast();
            if (error_ptr->code() == ErrorCode::UNSUPPORTED_PROPERTY_OPERATION)
                throw std::logic_error(error_ptr->what());
            throw std::out_of_range(error_ptr->what());
        }
        return result.value();
    }
    memory::any enumValue(std::string_view name) const {
        CCallStackDebugContext ctx;
        auto result = enumValueImpl(name, ctx);
        if (auto* error_ptr = result.getError()) {
            if (error_ptr->code() == ErrorCode::UNSUPPORTED_PROPERTY_OPERATION)
                throw std::logic_error(error_ptr->what());
            throw std::out_of_range(error_ptr->what());
        }
        return result.value();
    }
#endif
    std::size_t elementCount(const void* storage_ptr) const {
        if (auto* ops_ptr = capability<CCollectionCapability>();
            ops_ptr && ops_ptr->m_pElementCount)
            return ops_ptr->m_pElementCount(*this, storage_ptr);
        throw std::logic_error("not a collection");
    }
    const void* elementAddress(const void* storage_ptr, std::size_t index) const {
        if (auto* ops_ptr = capability<CCollectionCapability>();
            ops_ptr && ops_ptr->m_pConstElementAddress)
            return ops_ptr->m_pConstElementAddress(*this, storage_ptr, index);
        throw std::logic_error("not a collection");
    }
    void* elementAddress(void* storage_ptr, std::size_t index) const {
        if (auto* ops_ptr = capability<CCollectionCapability>();
            ops_ptr && ops_ptr->m_pMutableElementAddress)
            return ops_ptr->m_pMutableElementAddress(*this, storage_ptr, index);
        throw std::logic_error("not a collection");
    }
    std::size_t alternativeCount() const noexcept {
        if (auto* ops_ptr = capability<CVariantCapability>())
            return ops_ptr->m_pAlternativeCount(*this);
        return 0;
    }
    CResult<const CType*> alternativeTypeImpl(std::size_t index,
                                              CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CVariantCapability>();
            ops_ptr && ops_ptr->m_pAlternativeTypeImpl)
            return ops_ptr->m_pAlternativeTypeImpl(*this, index, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "no result-native variant operation"));
    }
    CResult<std::size_t> activeAlternativeImpl(const memory::any& value,
                                               CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CVariantCapability>();
            ops_ptr && ops_ptr->m_pActiveAlternativeImpl)
            return ops_ptr->m_pActiveAlternativeImpl(*this, value, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "no result-native variant operation"));
    }
    CResult<std::size_t> alternativeIndexImpl(const void* storage_ptr,
                                              CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CVariantCapability>();
            ops_ptr && ops_ptr->m_pAlternativeIndexImpl)
            return ops_ptr->m_pAlternativeIndexImpl(*this, storage_ptr, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "no result-native variant operation"));
    }
    CResult<memory::any> alternativeValueImpl(const memory::any& value,
                                              CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CVariantCapability>();
            ops_ptr && ops_ptr->m_pAlternativeValueImpl)
            return ops_ptr->m_pAlternativeValueImpl(*this, value, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "no result-native variant operation"));
    }
    CResult<memory::any> composeAlternativeImpl(std::size_t index, const memory::any& value,
                                                CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CVariantCapability>();
            ops_ptr && ops_ptr->m_pComposeAlternativeImpl)
            return ops_ptr->m_pComposeAlternativeImpl(*this, index, value, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "no result-native variant operation"));
    }
    CResult<void*> alternativeAddressImpl(void* storage_ptr, CCallStackDebugContext& ctx) const {
        if (auto* ops_ptr = capability<CVariantCapability>();
            ops_ptr && ops_ptr->m_pAlternativeAddressImpl)
            return ops_ptr->m_pAlternativeAddressImpl(*this, storage_ptr, ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "no result-native variant operation"));
    }
    const CType* alternativeType(std::size_t index) const {
        if (auto* ops_ptr = capability<CVariantCapability>())
            return ops_ptr->m_pAlternativeType(*this, index);
        throw std::logic_error("not a variant type");
    }
    std::size_t activeAlternative(const memory::any& value) const {
        if (auto* ops_ptr = capability<CVariantCapability>())
            return ops_ptr->m_pActiveAlternative(*this, value);
        throw std::logic_error("not a variant type");
    }
    std::size_t alternativeIndex(const void* storage_ptr) const {
        if (auto* ops_ptr = capability<CVariantCapability>())
            return ops_ptr->m_pAlternativeIndex(*this, storage_ptr);
        throw std::logic_error("not a variant type");
    }
    memory::any alternativeValue(const memory::any& value) const {
        if (auto* ops_ptr = capability<CVariantCapability>())
            return ops_ptr->m_pAlternativeValue(*this, value);
        throw std::logic_error("not a variant type");
    }
    memory::any composeAlternative(std::size_t index, const memory::any& value) const {
        if (auto* ops_ptr = capability<CVariantCapability>())
            return ops_ptr->m_pComposeAlternative(*this, index, value);
        throw std::logic_error("not a variant type");
    }
    void* alternativeAddress(void* storage_ptr) const {
        if (auto* ops_ptr = capability<CVariantCapability>())
            return ops_ptr->m_pAlternativeAddress(*this, storage_ptr);
        throw std::logic_error("not a variant type");
    }
    /// Native storage identity, ignoring top-level cv/ref qualifiers.
    virtual ilcpl::CTypeId nativeType() const noexcept = 0;
    /// Optional native identity for custom descriptors. Standard native storage
    /// descriptors override this; semantic equality and validation are separate.
    virtual const ilcpl::CNativeType* nativeDescriptor() const noexcept {
        return nullptr;
    }
    virtual std::size_t size() const noexcept = 0;
    virtual std::size_t alignment() const noexcept = 0;
    virtual bool equals(const CType&) const noexcept = 0;
    // Result operations are opt-in: a legacy descriptor must never acquire a
    // native implementation that bypasses its semantic overrides.
    using OperationResult = CResult<std::monostate>;
    virtual bool supportsResultValueOperations() const noexcept {
        return false;
    }
    virtual bool supportsResultIO(const serialization::CFormat&,
                                  const serialization::CContext&) const noexcept {
        return false;
    }
    virtual OperationResult validateImpl(const void*, CCallStackDebugContext& ctx) const {
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "validation not migrated"));
    }
    virtual OperationResult validateBoxedImpl(const memory::any&,
                                              CCallStackDebugContext& ctx) const {
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "boxed validation not migrated"));
    }
    virtual CResult<memory::any> copyValueImpl(const void*, CCallStackDebugContext& ctx) const {
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "copy not migrated"));
    }
    /// Snapshot a boxed value using the descriptor's allocator/lifetime contract.
    virtual CResult<memory::any> copyBoxedImpl(const memory::any&,
                                               CCallStackDebugContext& ctx) const {
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "boxed copy not migrated"));
    }
    /// A semantic default is explicitly supplied by each migrated descriptor.
    /// Never infer it from native storage identity or a legacy default hook.
    virtual CResult<memory::any> defaultValueImpl(CCallStackDebugContext& ctx) const {
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "semantic default not migrated"));
    }
    OperationResult resetValueImpl(void* ptr, CCallStackDebugContext& ctx) const {
        auto value = defaultValueImpl(ctx);
        if (value.encounteredError())
            return OperationResult::propagateFailure(value);
        return assignValueImpl(ptr, value.value(), ctx);
    }
    virtual OperationResult constructDefaultOwnedValueImpl(void* ptr,
                                                           CCallStackDebugContext& ctx) const {
        auto value = defaultValueImpl(ctx);
        if (value.encounteredError())
            return OperationResult::propagateFailure(value);
        return constructOwnedValueImpl(ptr, value.value(), ctx);
    }
    virtual OperationResult copyConstructOwnedValueImpl(void* destination_ptr,
                                                        const void* source_ptr,
                                                        CCallStackDebugContext& ctx) const {
        auto value = copyValueImpl(source_ptr, ctx);
        if (value.encounteredError())
            return OperationResult::propagateFailure(value);
        return constructOwnedValueImpl(destination_ptr, value.value(), ctx);
    }
    virtual OperationResult constructOwnedValueImpl(void*, const memory::any&,
                                                    CCallStackDebugContext& ctx) const {
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "construction not migrated"));
    }
    virtual OperationResult assignValueImpl(void*, const memory::any&,
                                            CCallStackDebugContext& ctx) const {
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "assignment not migrated"));
    }
    virtual OperationResult restoreValueImpl(void*, const memory::any&,
                                             CCallStackDebugContext& ctx) const {
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "restoration not migrated"));
    }
    virtual CResult<memory::any> readDefaultImpl(std::istream&, const serialization::CFormat&,
                                                 const serialization::CContext&,
                                                 CCallStackDebugContext& ctx) const {
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "read not migrated"));
    }
    virtual OperationResult requireReadReplacementImpl(const void*,
                                                       CCallStackDebugContext& ctx) const {
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "replacement not migrated"));
    }
    virtual CResult<memory::any> readValueImpl(std::istream& in, const void* current_ptr,
                                               const serialization::CFormat& f,
                                               const serialization::CContext& c,
                                               CCallStackDebugContext& ctx) const {
        const auto replacement = requireReadReplacementImpl(current_ptr, ctx);
        if (replacement.encounteredError())
            return CResult<memory::any>::propagateFailure(replacement);
        return readDefaultImpl(in, f, c, ctx);
    }
    virtual OperationResult writeImpl(std::ostream&, const void*, const serialization::CFormat&,
                                      const serialization::CContext&,
                                      CCallStackDebugContext& ctx) const {
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "write not migrated"));
    }
    virtual OperationResult readImpl(std::istream& in, void* ptr, const serialization::CFormat& f,
                                     const serialization::CContext& c,
                                     CCallStackDebugContext& ctx) const {
        const auto value = readValueImpl(in, ptr, f, c, ctx);
        if (value.encounteredError())
            return OperationResult::propagateFailure(value);
        return assignValueImpl(ptr, value.value(), ctx);
    }
    virtual void validate(const void*) const = 0;
    virtual memory::any copyValue(const void*) const = 0;
    // A semantic default is distinct from an unvalidated deserialization scratch value.
    virtual memory::any defaultValue() const {
        throw std::logic_error("type has no context-independent default");
    }
    virtual void validateBoxed(const memory::any&) const {
        throw std::logic_error("type has no boxed validation");
    }
    void resetValue(void* initialized_storage_ptr) const {
        assignValue(initialized_storage_ptr, defaultValue());
    }
    // Type-directed copying of a boxed value lets stateful standard PMR
    // types retain provider-backed snapshots, rather than memory::any's default copy.
    virtual memory::any copyBoxed(const memory::any& value) const {
        return value;
    }
    // Optional lifetime contract for independently allocated runtime values.
    // Construction either starts one lifetime or throws without starting one.
    virtual bool supportsOwnedValue() const noexcept {
        return false;
    }
    virtual void constructOwnedValue(void*, const memory::any&) const {
        throw std::logic_error("type does not support owned values");
    }
    // Construct the semantic default; custom descriptors retain their boxed hooks.
    virtual void constructDefaultOwnedValue(void* destination_ptr) const {
        constructOwnedValue(destination_ptr, defaultValue());
    }
    // Copy from initialized native storage into a new, independent lifetime.
    // The default preserves existing custom boxed-copy and construction hooks.
    virtual void copyConstructOwnedValue(void* destination_ptr, const void* source_ptr) const {
        constructOwnedValue(destination_ptr, copyValue(source_ptr));
    }
    virtual void destroyOwnedValue(void*) const noexcept {
        std::terminate();
    }
    virtual void assignValue(void*, const memory::any&) const = 0;
    virtual void restoreValue(void*, const memory::any&) const = 0;
    // Native assignment is optional. The default retains descriptor snapshot hooks.
    virtual bool supportsDirectNativeAssignment() const noexcept {
        return false;
    }
    virtual void assignNativeValue(void* destination_ptr, const void* source_ptr) const {
        assignValue(destination_ptr, copyValue(source_ptr));
    }
    virtual void restoreNativeValue(void* destination_ptr, const void* source_ptr) const {
        restoreValue(destination_ptr, copyValue(source_ptr));
    }
    virtual void write(std::ostream&, const void*, const serialization::CFormat&,
                       const serialization::CContext&) const = 0;
    virtual void read(std::istream&, void*, const serialization::CFormat&,
                      const serialization::CContext&) const = 0;
};
namespace detail {
/// Validate the common layout preconditions before accepting an owned value type.
/// The descriptor remains responsible for accurately describing and constructing storage.
inline bool valid_owned_value_layout(const TypePtr& type) noexcept {
    if (!type || !type->supportsOwnedValue() || !type->size())
        return false;
    const auto alignment = type->alignment();
    return alignment && !(alignment & (alignment - 1));
}
} // namespace detail
} // namespace lo6rs
