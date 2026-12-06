/** @file
 * @brief Semantic type descriptor and type-erased value/lifetime contract.
 */
#pragma once
#include <lo6rs/metadata_contract.hpp>
#include <lo6rs/formats/contracts.hpp>
#include <cstdint>
#include <functional>
#include <iosfwd>
#include <optional>
#include <span>
#include <typeindex>
#include <vector>

namespace ilcpl {
class CNativeType;
}

namespace lo6rs {
namespace serialization {
struct CFormat;
struct CContext;
} // namespace serialization
class CClassInfo;
class CProperty;
class CObject;
class CListBase;
using ClassAccessor = const CClassInfo& (*)();
using ResourceReferenceVisitor = std::function<void(const CListBase&, std::int32_t)>;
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
    IMAGE
};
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
/** Type-erased semantic contract for actual native C++ storage.
 * Validation, boxed snapshots, owned lifetimes and stream I/O are separate
 * operations. Unsupported optional capabilities must not be inferred from
 * native RTTI alone. Descriptors are shared as immutable values.
 */
class CType {
public:
    // Only physically contained owning resource-index values, not arbitrary
    // object pointers, participate in automatic catalog edge discovery.
    virtual void visitResourceReferences(const void*, const ResourceReferenceVisitor&) const {}
    virtual ~CType() = default;
    virtual std::optional<CNumericBounds> numericBounds() const noexcept {
        return std::nullopt;
    }
    virtual std::vector<CName> choices() const {
        return {};
    }
    virtual std::span<const CBitfieldMember> bitfieldMembers() const noexcept {
        return {};
    }
    virtual memory::any bitfieldGet(const memory::any&, std::string_view) const {
        throw std::logic_error("not a bitfield");
    }
    virtual memory::any bitfieldSet(const memory::any&, std::string_view,
                                    const memory::any&) const {
        throw std::logic_error("not a bitfield");
    }
    const CBitfieldMember& bitfieldMember(std::string_view name) const {
        for (auto& member : bitfieldMembers())
            if (member.m_name.m_programmatic == name)
                return member;
        throw std::out_of_range("unknown bitfield member");
    }
    virtual TypeKind kind() const noexcept {
        return TypeKind::VALUE;
    }
    virtual ObjectReferenceKind objectReferenceKind() const noexcept {
        return ObjectReferenceKind::NONE;
    }
    virtual std::optional<std::size_t> fixedExtent() const noexcept {
        return std::nullopt;
    }
    virtual const CType* elementType() const noexcept {
        return nullptr;
    }
    virtual const CType* keyType() const noexcept {
        return nullptr;
    }
    virtual const CType* mappedType() const noexcept {
        return nullptr;
    }
    virtual bool orderedKeys() const noexcept {
        return false;
    }
    virtual AssociativeEntries entries(const memory::any&) const {
        throw std::logic_error("not an associative collection");
    }
    virtual memory::any composeEntries(const AssociativeEntries&) const {
        throw std::logic_error("not an associative collection");
    }
    virtual memory::any mapSet(const memory::any&, const memory::any&, const memory::any&) const {
        throw std::logic_error("not an associative collection");
    }
    virtual memory::any mapErase(const memory::any&, const memory::any&) const {
        throw std::logic_error("not an associative collection");
    }
    virtual memory::any mapRename(const memory::any&, const memory::any&,
                                  const memory::any&) const {
        throw std::logic_error("not an associative collection");
    }
    // Visit only mutable mapped storage, never immutable native keys.
    virtual void visitMappedValues(void*, const std::function<void(void*)>&) const {
        throw std::logic_error("not an associative collection");
    }
    virtual ClassAccessor classAccessor() const noexcept {
        return nullptr;
    }
    const CClassInfo* referencedClass() const {
        auto f_ptr = classAccessor();
        return f_ptr ? &f_ptr() : nullptr;
    }
    virtual const CListBase* targetList() const {
        return nullptr;
    }
    /// List identity can belong to an individual value or asset environment.
    virtual const CListBase* targetListFor(const memory::any&) const { return targetList(); }
    virtual const CListBase* targetList(const serialization::CContext&) const { return targetList(); }
    virtual memory::any listValueLike(std::int32_t id, const memory::any&) const { return listValue(id); }
    virtual std::int32_t listIndex(const memory::any&) const {
        throw std::logic_error("not a list item type");
    }
    virtual memory::any listValue(std::int32_t) const {
        throw std::logic_error("not a list item type");
    }
    virtual const CObject* objectTarget(const void*) const {
        return nullptr;
    }
    // Inline objects and smart pointers can be inspected without a separate
    // application binding. Raw pointers need a known live identity.
    virtual bool canFollowUnboundObject() const noexcept {
        return false;
    }
    virtual const CObject* objectFromValue(const memory::any&) const {
        throw std::logic_error("not an object pointer type");
    }
    virtual memory::any objectValue(const CObject*, bool = false) const {
        throw std::logic_error("not an object pointer type");
    }
    virtual const CObject* objectReferenceFromValue(const memory::any&, bool) const {
        throw std::logic_error("not an object reference type");
    }
    virtual bool pointeeConst() const noexcept {
        return false;
    }
    virtual memory::any copyReference(const memory::any&, bool) const = 0;
    virtual memory::any readDefault(std::istream&, const serialization::CFormat&,
                                    const serialization::CContext&) const = 0;
    virtual void writeValue(std::ostream&, const memory::any&, const serialization::CFormat&,
                            const serialization::CContext&) const = 0;
    virtual memory::any readValue(std::istream&, const void*, const serialization::CFormat&,
                                  const serialization::CContext&) const = 0;
    virtual const void* dereference(const void*) const {
        throw std::logic_error("not dereferenceable");
    }
    virtual bool nullable() const noexcept {
        return false;
    }
    virtual bool isConst() const noexcept {
        return false;
    }
    virtual std::vector<memory::any> elements(const memory::any&) const {
        throw std::logic_error("not a collection");
    }
    virtual memory::any compose(const std::vector<memory::any>&) const {
        throw std::logic_error("not a collection");
    }
    virtual std::string enumName(const memory::any&) const {
        throw std::logic_error("not an enumeration");
    }
    virtual memory::any enumValue(std::string_view) const {
        throw std::logic_error("not an enumeration");
    }
    virtual std::size_t elementCount(const void*) const {
        throw std::logic_error("not a collection");
    }
    virtual const void* elementAddress(const void*, std::size_t) const {
        throw std::logic_error("not a collection");
    }
    virtual void* elementAddress(void*, std::size_t) const {
        throw std::logic_error("not a collection");
    }
    virtual std::type_index nativeType() const noexcept = 0;
    /// Optional native identity for custom descriptors. Standard native storage
    /// descriptors override this; semantic equality and validation are separate.
    virtual const ilcpl::CNativeType* nativeDescriptor() const noexcept {
        return nullptr;
    }
    virtual std::size_t size() const noexcept = 0;
    virtual std::size_t alignment() const noexcept = 0;
    virtual bool equals(const CType&) const noexcept = 0;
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
