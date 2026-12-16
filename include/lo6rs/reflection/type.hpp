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
    if (const auto accessor = g_pDescriptorClass<T>)
        return accessor();
    // GetClassInfo returns a reference. As for error_class, callers of this
    // mandatory interface must have initialized self-reflection.
#if LO6RS_HAS_EXCEPTIONS
    throw std::logic_error("include lo6rs/self_reflection.hpp and initialize self-reflection");
#else
    std::terminate();
#endif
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

#if LO6RS_HAS_EXCEPTIONS
    // Only the original throwing facade needs the historical logic_error.
    // A table may implement only some operations, so check the slot as well.
    /// @exceptionsonly
    template <class C, class F> F legacyOperation(F C::* slot, const char* message) const {
        const auto operation = tryOperation(slot);
        if (operation.encounteredError())
            throw std::logic_error(message);
        return operation.value();
    }
#endif

public:
    CType() : CObject(ReflectionAccess::DEFINITION) {}
    /// Runtime discovery for erased descriptors; typed callers use concepts.
    template <class C> bool hasCapability() const noexcept {
        return capability<C>() != nullptr;
    }

    /// Borrow the immutable table for this descriptor, if provided.
    template <class C> [[nodiscard]] CResult<const C*> tryCapability() const {
        if (const auto* table_ptr = capability<C>())
            return table_ptr;
        CCallStackDebugContext ctx;
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "descriptor does not provide this capability"));
    }
    /// Resolve a function pointer without invoking a potentially legacy operation.
    template <class C, class F> [[nodiscard]] CResult<F> tryOperation(F C::* slot) const {
        const auto table = tryCapability<C>();
        if (table.encounteredError())
            return CResult<F>::propagateFailure(table);
        if (slot && table.value()->*slot)
            return table.value()->*slot;
        CCallStackDebugContext ctx;
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "descriptor does not provide this operation"));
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
    /// Check optional descriptor reflection before using the reference API.
    [[nodiscard]] static CResult<const CClassInfo*> tryStaticClassInfo() {
        if (const auto accessor = detail::g_pDescriptorClass<CType>)
            return std::addressof(accessor());
        CCallStackDebugContext ctx;
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "type self-reflection is not initialized"));
    }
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
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    memory::any bitfieldGet(const memory::any& value, std::string_view name) const {
        return legacyOperation(&CBitfieldCapability::m_pBitfieldGet, "not a bitfield")(*this, value,
                                                                                       name);
    }
    /// @exceptionsonly
    memory::any bitfieldSet(const memory::any& value, std::string_view name,
                            const memory::any& next) const {
        return legacyOperation(&CBitfieldCapability::m_pBitfieldSet, "not a bitfield")(*this, value,
                                                                                       name, next);
    }
    /// @exceptionsonly
    const CBitfieldMember& bitfieldMember(std::string_view name) const {
        for (auto& member : bitfieldMembers())
            if (member.m_name.m_programmatic == name)
                return member;
        throw std::out_of_range("unknown bitfield member");
    }
#endif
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
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    AssociativeEntries entries(const memory::any& value) const {
        return legacyOperation(&CAssociativeCapability::m_pEntries,
                               "not an associative collection")(*this, value);
    }
    /// @exceptionsonly
    memory::any composeEntries(const AssociativeEntries& entries) const {
        return legacyOperation(&CAssociativeCapability::m_pComposeEntries,
                               "not an associative collection")(*this, entries);
    }
    /// @exceptionsonly
    memory::any mapSet(const memory::any& current, const memory::any& key,
                       const memory::any& value) const {
        return legacyOperation(&CAssociativeCapability::m_pMapSet,
                               "not an associative collection")(*this, current, key, value);
    }
    /// @exceptionsonly
    memory::any mapErase(const memory::any& current, const memory::any& key) const {
        return legacyOperation(&CAssociativeCapability::m_pMapErase,
                               "not an associative collection")(*this, current, key);
    }
    /// @exceptionsonly
    memory::any mapRename(const memory::any& current, const memory::any& old_key,
                          const memory::any& new_key) const {
        return legacyOperation(&CAssociativeCapability::m_pMapRename,
                               "not an associative collection")(*this, current, old_key, new_key);
    }
    // Visit only mutable mapped storage, never immutable native keys.
    /// @exceptionsonly
    void visitMappedValues(void* storage_ptr, const std::function<void(void*)>& visit) const {
        return legacyOperation(&CAssociativeCapability::m_pVisitMappedValues,
                               "not an associative collection")(*this, storage_ptr, visit);
    }
#endif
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
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    memory::any listValueLike(std::int32_t id, const memory::any& value) const {
        if (auto* ops_ptr = capability<CListCapability>(); ops_ptr && ops_ptr->m_pListValueLike)
            return ops_ptr->m_pListValueLike(*this, id, value);
        return listValue(id);
    }
    /// @exceptionsonly
    std::int32_t listIndex(const memory::any& value) const {
        return legacyOperation(&CListCapability::m_pListIndex, "not a list item type")(*this,
                                                                                       value);
    }
    /// @exceptionsonly
    memory::any listValue(std::int32_t id) const {
        return legacyOperation(&CListCapability::m_pListValue, "not a list item type")(*this, id);
    }
#endif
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
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    const CObject* objectFromValue(const memory::any& value) const {
        return legacyOperation(&CObjectCapability::m_pObjectFromValue,
                               "not an object pointer type")(*this, value);
    }
    /// @exceptionsonly
    memory::any objectValue(const CObject* object_ptr, bool read_only_bool = false) const {
        return legacyOperation(&CObjectCapability::m_pObjectValue,
                               "not an object pointer type")(*this, object_ptr, read_only_bool);
    }
#endif
    bool pointeeConst() const noexcept {
        if (auto* ops_ptr = capability<CReferenceCapability>(); ops_ptr && ops_ptr->m_pPointeeConst)
            return ops_ptr->m_pPointeeConst(*this);
        return false;
    }
    /// Reject replacing initialized storage whose metadata cannot be retained
    /// by this descriptor. Independent of ordinary value validation: a read
    /// may correct an otherwise invalid scalar value. The address is non-null.
    virtual void requireReadReplacement(const void*) const {}
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    virtual memory::any readDefault(std::istream&, const serialization::CFormat&,
                                    const serialization::CContext&) const = 0;
    /// @exceptionsonly
    virtual void writeValue(std::ostream&, const memory::any&, const serialization::CFormat&,
                            const serialization::CContext&) const = 0;
    /// @exceptionsonly
    virtual memory::any readValue(std::istream&, const void*, const serialization::CFormat&,
                                  const serialization::CContext&) const = 0;
    /// @exceptionsonly
    const void* dereference(const void* storage_ptr) const {
        return legacyOperation(&CReferenceCapability::m_pDereference,
                               "not dereferenceable")(*this, storage_ptr);
    }
#endif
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
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    std::vector<memory::any> elements(const memory::any& value) const {
        return legacyOperation(&CCollectionCapability::m_pElements, "not a collection")(*this,
                                                                                        value);
    }
    /// @exceptionsonly
    memory::any compose(const std::vector<memory::any>& values) const {
        return legacyOperation(&CCollectionCapability::m_pCompose, "not a collection")(*this,
                                                                                       values);
    }
#endif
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
    /// @exceptionsonly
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
    /// @exceptionsonly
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
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    std::size_t elementCount(const void* storage_ptr) const {
        return legacyOperation(&CCollectionCapability::m_pElementCount,
                               "not a collection")(*this, storage_ptr);
    }
    /// @exceptionsonly
    const void* elementAddress(const void* storage_ptr, std::size_t index) const {
        return legacyOperation(&CCollectionCapability::m_pConstElementAddress,
                               "not a collection")(*this, storage_ptr, index);
    }
    /// @exceptionsonly
    void* elementAddress(void* storage_ptr, std::size_t index) const {
        return legacyOperation(&CCollectionCapability::m_pMutableElementAddress,
                               "not a collection")(*this, storage_ptr, index);
    }
#endif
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
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    const CType* alternativeType(std::size_t index) const {
        return legacyOperation(&CVariantCapability::m_pAlternativeType,
                               "not a variant type")(*this, index);
    }
    /// @exceptionsonly
    std::size_t activeAlternative(const memory::any& value) const {
        return legacyOperation(&CVariantCapability::m_pActiveAlternative,
                               "not a variant type")(*this, value);
    }
    /// @exceptionsonly
    std::size_t alternativeIndex(const void* storage_ptr) const {
        return legacyOperation(&CVariantCapability::m_pAlternativeIndex,
                               "not a variant type")(*this, storage_ptr);
    }
    /// @exceptionsonly
    memory::any alternativeValue(const memory::any& value) const {
        return legacyOperation(&CVariantCapability::m_pAlternativeValue,
                               "not a variant type")(*this, value);
    }
    /// @exceptionsonly
    memory::any composeAlternative(std::size_t index, const memory::any& value) const {
        return legacyOperation(&CVariantCapability::m_pComposeAlternative,
                               "not a variant type")(*this, index, value);
    }
    /// @exceptionsonly
    void* alternativeAddress(void* storage_ptr) const {
        return legacyOperation(&CVariantCapability::m_pAlternativeAddress,
                               "not a variant type")(*this, storage_ptr);
    }
#endif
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
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    virtual void validate(const void*) const = 0;
    /// @exceptionsonly
    virtual memory::any copyValue(const void*) const = 0;
    // A semantic default is distinct from an unvalidated deserialization scratch value.
    /// @exceptionsonly
    virtual memory::any defaultValue() const {
        throw std::logic_error("type has no context-independent default");
    }
    /// @exceptionsonly
    virtual void validateBoxed(const memory::any&) const {
        throw std::logic_error("type has no boxed validation");
    }
    /// @exceptionsonly
    void resetValue(void* initialized_storage_ptr) const {
        assignValue(initialized_storage_ptr, defaultValue());
    }
    // Type-directed copying of a boxed value lets stateful standard PMR
    // types retain provider-backed snapshots, rather than memory::any's default copy.
    /// @exceptionsonly
    virtual memory::any copyBoxed(const memory::any& value) const {
        return value;
    }
#endif
    // Optional lifetime contract for independently allocated runtime values.
    // Construction either starts one lifetime or throws without starting one.
    virtual bool supportsOwnedValue() const noexcept {
        return false;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    virtual void constructOwnedValue(void*, const memory::any&) const {
        throw std::logic_error("type does not support owned values");
    }
    // Construct the semantic default; custom descriptors retain their boxed hooks.
    /// @exceptionsonly
    virtual void constructDefaultOwnedValue(void* destination_ptr) const {
        constructOwnedValue(destination_ptr, defaultValue());
    }
    // Copy from initialized native storage into a new, independent lifetime.
    // The default preserves existing custom boxed-copy and construction hooks.
    /// @exceptionsonly
    virtual void copyConstructOwnedValue(void* destination_ptr, const void* source_ptr) const {
        constructOwnedValue(destination_ptr, copyValue(source_ptr));
    }
#endif
    virtual void destroyOwnedValue(void*) const noexcept {
        std::terminate();
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    virtual void assignValue(void*, const memory::any&) const = 0;
    /// @exceptionsonly
    virtual void restoreValue(void*, const memory::any&) const = 0;
#endif
    /// Checked assignment between initialized values of this descriptor.
    /// The default preserves semantic snapshot and validation hooks.
    virtual OperationResult assignNativeValueImpl(void* destination_ptr, const void* source_ptr,
                                                  CCallStackDebugContext& ctx) const {
        auto value = copyValueImpl(source_ptr, ctx);
        if (value.encounteredError())
            return OperationResult::propagateFailure(value);
        return assignValueImpl(destination_ptr, value.value(), ctx);
    }
    /// Restore an already captured native value without revalidating its semantics.
    virtual OperationResult restoreNativeValueImpl(void* destination_ptr, const void* source_ptr,
                                                   CCallStackDebugContext& ctx) const {
        auto value = copyValueImpl(source_ptr, ctx);
        if (value.encounteredError())
            return OperationResult::propagateFailure(value);
        return restoreValueImpl(destination_ptr, value.value(), ctx);
    }
    // Native assignment is optional. The default retains descriptor snapshot hooks.
    virtual bool supportsDirectNativeAssignment() const noexcept {
        return false;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    virtual void assignNativeValue(void* destination_ptr, const void* source_ptr) const {
        assignValue(destination_ptr, copyValue(source_ptr));
    }
    /// @exceptionsonly
    virtual void restoreNativeValue(void* destination_ptr, const void* source_ptr) const {
        restoreValue(destination_ptr, copyValue(source_ptr));
    }
    /// @exceptionsonly
    virtual void write(std::ostream&, const void*, const serialization::CFormat&,
                       const serialization::CContext&) const = 0;
    /// @exceptionsonly
    virtual void read(std::istream&, void*, const serialization::CFormat&,
                      const serialization::CContext&) const = 0;
#endif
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
