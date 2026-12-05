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

namespace lo6rs {
namespace serialization {
struct Format;
struct Context;
} // namespace serialization
class CClassInfo;
class CProperty;
class CObject;
class CListBase;
using ClassAccessor = const CClassInfo& (*)();
using ResourceReferenceVisitor = std::function<void(const CListBase&, std::int32_t)>;
enum class ObjectReferenceKind { none, borrowed, shared, weak };
enum class TypeKind {
    value,
    integer,
    floating,
    pointer,
    reference,
    array,
    sequence,
    list_item,
    object,
    optional,
    enumeration,
    void_type,
    bitfield,
    associative,
    blob,
    image
};
using AssociativeEntries = std::vector<std::pair<memory::any, memory::any>>;
struct CNumericBounds {
    long double minimum, maximum;
};
class CType;
struct CBitfieldMember {
    Name name;
    std::size_t offset, width;
    std::shared_ptr<const CType> type;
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
    virtual void visit_resource_references(const void*, const ResourceReferenceVisitor&) const {}
    virtual ~CType() = default;
    virtual std::optional<CNumericBounds> numeric_bounds() const noexcept {
        return std::nullopt;
    }
    virtual std::vector<Name> choices() const {
        return {};
    }
    virtual std::span<const CBitfieldMember> bitfield_members() const noexcept {
        return {};
    }
    virtual memory::any bitfield_get(const memory::any&, std::string_view) const {
        throw std::logic_error("not a bitfield");
    }
    virtual memory::any bitfield_set(const memory::any&, std::string_view,
                                     const memory::any&) const {
        throw std::logic_error("not a bitfield");
    }
    const CBitfieldMember& bitfield_member(std::string_view name) const {
        for (auto& member : bitfield_members())
            if (member.name.programmatic == name)
                return member;
        throw std::out_of_range("unknown bitfield member");
    }
    virtual TypeKind kind() const noexcept {
        return TypeKind::value;
    }
    virtual ObjectReferenceKind object_reference_kind() const noexcept {
        return ObjectReferenceKind::none;
    }
    virtual std::optional<std::size_t> fixed_extent() const noexcept {
        return std::nullopt;
    }
    virtual const CType* element_type() const noexcept {
        return nullptr;
    }
    virtual const CType* key_type() const noexcept {
        return nullptr;
    }
    virtual const CType* mapped_type() const noexcept {
        return nullptr;
    }
    virtual bool ordered_keys() const noexcept {
        return false;
    }
    virtual AssociativeEntries entries(const memory::any&) const {
        throw std::logic_error("not an associative collection");
    }
    virtual memory::any compose_entries(const AssociativeEntries&) const {
        throw std::logic_error("not an associative collection");
    }
    virtual memory::any map_set(const memory::any&, const memory::any&, const memory::any&) const {
        throw std::logic_error("not an associative collection");
    }
    virtual memory::any map_erase(const memory::any&, const memory::any&) const {
        throw std::logic_error("not an associative collection");
    }
    virtual memory::any map_rename(const memory::any&, const memory::any&,
                                   const memory::any&) const {
        throw std::logic_error("not an associative collection");
    }
    // Visit only mutable mapped storage, never immutable native keys.
    virtual void visit_mapped_values(void*, const std::function<void(void*)>&) const {
        throw std::logic_error("not an associative collection");
    }
    virtual ClassAccessor class_accessor() const noexcept {
        return nullptr;
    }
    const CClassInfo* referenced_class() const {
        auto f = class_accessor();
        return f ? &f() : nullptr;
    }
    virtual const CListBase* target_list() const {
        return nullptr;
    }
    virtual std::int32_t list_index(const memory::any&) const {
        throw std::logic_error("not a list item type");
    }
    virtual memory::any list_value(std::int32_t) const {
        throw std::logic_error("not a list item type");
    }
    virtual const CObject* object_target(const void*) const {
        return nullptr;
    }
    // Inline objects and smart pointers can be inspected without a separate
    // application binding. Raw pointers need a known live identity.
    virtual bool can_follow_unbound_object() const noexcept {
        return false;
    }
    virtual const CObject* object_from_value(const memory::any&) const {
        throw std::logic_error("not an object pointer type");
    }
    virtual memory::any object_value(const CObject*, bool = false) const {
        throw std::logic_error("not an object pointer type");
    }
    virtual const CObject* object_reference_from_value(const memory::any&, bool) const {
        throw std::logic_error("not an object reference type");
    }
    virtual bool pointee_const() const noexcept {
        return false;
    }
    virtual memory::any copy_reference(const memory::any&, bool) const = 0;
    virtual memory::any read_default(std::istream&, const serialization::Format&,
                                     const serialization::Context&) const = 0;
    virtual void write_value(std::ostream&, const memory::any&, const serialization::Format&,
                             const serialization::Context&) const = 0;
    virtual memory::any read_value(std::istream&, const void*, const serialization::Format&,
                                   const serialization::Context&) const = 0;
    virtual const void* dereference(const void*) const {
        throw std::logic_error("not dereferenceable");
    }
    virtual bool nullable() const noexcept {
        return false;
    }
    virtual bool is_const() const noexcept {
        return false;
    }
    virtual std::vector<memory::any> elements(const memory::any&) const {
        throw std::logic_error("not a collection");
    }
    virtual memory::any compose(const std::vector<memory::any>&) const {
        throw std::logic_error("not a collection");
    }
    virtual std::string enum_name(const memory::any&) const {
        throw std::logic_error("not an enumeration");
    }
    virtual memory::any enum_value(std::string_view) const {
        throw std::logic_error("not an enumeration");
    }
    virtual std::size_t element_count(const void*) const {
        throw std::logic_error("not a collection");
    }
    virtual const void* element_address(const void*, std::size_t) const {
        throw std::logic_error("not a collection");
    }
    virtual void* element_address(void*, std::size_t) const {
        throw std::logic_error("not a collection");
    }
    virtual std::type_index native_type() const noexcept = 0;
    virtual std::size_t size() const noexcept = 0;
    virtual std::size_t alignment() const noexcept = 0;
    virtual bool equals(const CType&) const noexcept = 0;
    virtual void validate(const void*) const = 0;
    virtual memory::any copy_value(const void*) const = 0;
    // A semantic default is distinct from an unvalidated deserialization scratch value.
    virtual memory::any default_value() const {
        throw std::logic_error("type has no context-independent default");
    }
    virtual void validate_boxed(const memory::any&) const {
        throw std::logic_error("type has no boxed validation");
    }
    void reset_value(void* initialized_storage) const {
        assign_value(initialized_storage, default_value());
    }
    // Type-directed copying of a boxed value lets stateful standard PMR
    // types retain provider-backed snapshots, rather than memory::any's default copy.
    virtual memory::any copy_boxed(const memory::any& value) const {
        return value;
    }
    // Optional lifetime contract for independently allocated runtime values.
    // Construction either starts one lifetime or throws without starting one.
    virtual bool supports_owned_value() const noexcept {
        return false;
    }
    virtual void construct_owned_value(void*, const memory::any&) const {
        throw std::logic_error("type does not support owned values");
    }
    // Construct the semantic default; custom descriptors retain their boxed hooks.
    virtual void construct_default_owned_value(void* destination) const {
        construct_owned_value(destination, default_value());
    }
    // Copy from initialized native storage into a new, independent lifetime.
    // The default preserves existing custom boxed-copy and construction hooks.
    virtual void copy_construct_owned_value(void* destination, const void* source) const {
        construct_owned_value(destination, copy_value(source));
    }
    virtual void destroy_owned_value(void*) const noexcept {
        std::terminate();
    }
    virtual void assign_value(void*, const memory::any&) const = 0;
    virtual void restore_value(void*, const memory::any&) const = 0;
    // Native assignment is optional. The default retains descriptor snapshot hooks.
    virtual bool supports_direct_native_assignment() const noexcept {
        return false;
    }
    virtual void assign_native_value(void* destination, const void* source) const {
        assign_value(destination, copy_value(source));
    }
    virtual void restore_native_value(void* destination, const void* source) const {
        restore_value(destination, copy_value(source));
    }
    virtual void write(std::ostream&, const void*, const serialization::Format&,
                       const serialization::Context&) const = 0;
    virtual void read(std::istream&, void*, const serialization::Format&,
                      const serialization::Context&) const = 0;
};
namespace detail {
/// Validate the common layout preconditions before accepting an owned value type.
/// The descriptor remains responsible for accurately describing and constructing storage.
inline bool valid_owned_value_layout(const TypePtr& type) noexcept {
    if (!type || !type->supports_owned_value() || !type->size())
        return false;
    const auto alignment = type->alignment();
    return alignment && !(alignment & (alignment - 1));
}
} // namespace detail
} // namespace lo6rs
