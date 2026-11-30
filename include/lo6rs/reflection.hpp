/** @file
 * @brief Native classes, properties, methods and semantic type descriptors.
 *
 * Reflection describes ordinary C++ storage and does not replace native class
 * layout with a parallel object model. Declaration macros define extension
 * points consumed by the inline registry implementation.
 */
#pragma once
#include <lo6rs/formats.hpp>
#include <lo6rs/metadata_contract.hpp>
#include <cstdio>
#include <algorithm>
#include <any>
#include <span>
#include <concepts>
#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <typeindex>
#include <type_traits>
#include <utility>
#include <vector>

namespace lo6rs {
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
using AssociativeEntries = std::vector<std::pair<std::any, std::any>>;
struct NumericBounds {
    long double minimum, maximum;
};
class CType;
struct BitfieldMember {
    Name name;
    std::size_t offset, width;
    std::shared_ptr<const CType> type;
};
class CType {
public:
    // Only physically contained owning resource-index values, not arbitrary
    // object pointers, participate in automatic catalog edge discovery.
    virtual void visit_resource_references(const void*, const ResourceReferenceVisitor&) const {}
    virtual ~CType() = default;
    virtual std::optional<NumericBounds> numeric_bounds() const noexcept {
        return std::nullopt;
    }
    virtual std::vector<Name> choices() const {
        return {};
    }
    virtual std::span<const BitfieldMember> bitfield_members() const noexcept {
        return {};
    }
    virtual std::any bitfield_get(const std::any&, std::string_view) const {
        throw std::logic_error("not a bitfield");
    }
    virtual std::any bitfield_set(const std::any&, std::string_view, const std::any&) const {
        throw std::logic_error("not a bitfield");
    }
    const BitfieldMember& bitfield_member(std::string_view name) const {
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
    virtual AssociativeEntries entries(const std::any&) const {
        throw std::logic_error("not an associative collection");
    }
    virtual std::any compose_entries(const AssociativeEntries&) const {
        throw std::logic_error("not an associative collection");
    }
    virtual std::any map_set(const std::any&, const std::any&, const std::any&) const {
        throw std::logic_error("not an associative collection");
    }
    virtual std::any map_erase(const std::any&, const std::any&) const {
        throw std::logic_error("not an associative collection");
    }
    virtual std::any map_rename(const std::any&, const std::any&, const std::any&) const {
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
    virtual std::int32_t list_index(const std::any&) const {
        throw std::logic_error("not a list item type");
    }
    virtual std::any list_value(std::int32_t) const {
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
    virtual const CObject* object_from_value(const std::any&) const {
        throw std::logic_error("not an object pointer type");
    }
    virtual std::any object_value(const CObject*, bool = false) const {
        throw std::logic_error("not an object pointer type");
    }
    virtual const CObject* object_reference_from_value(const std::any&, bool) const {
        throw std::logic_error("not an object reference type");
    }
    virtual bool pointee_const() const noexcept {
        return false;
    }
    virtual std::any copy_reference(const std::any&, bool) const = 0;
    virtual std::any read_default(std::istream&, const serialization::Format&,
                                  const serialization::Context&) const = 0;
    virtual void write_value(std::ostream&, const std::any&, const serialization::Format&,
                             const serialization::Context&) const = 0;
    virtual std::any read_value(std::istream&, const void*, const serialization::Format&,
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
    virtual std::vector<std::any> elements(const std::any&) const {
        throw std::logic_error("not a collection");
    }
    virtual std::any compose(const std::vector<std::any>&) const {
        throw std::logic_error("not a collection");
    }
    virtual std::string enum_name(const std::any&) const {
        throw std::logic_error("not an enumeration");
    }
    virtual std::any enum_value(std::string_view) const {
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
    virtual std::any copy_value(const void*) const = 0;
    // A semantic default is distinct from an unvalidated deserialization scratch value.
    virtual std::any default_value() const {
        throw std::logic_error("type has no context-independent default");
    }
    virtual void validate_boxed(const std::any&) const {
        throw std::logic_error("type has no boxed validation");
    }
    void reset_value(void* initialized_storage) const {
        assign_value(initialized_storage, default_value());
    }
    // Type-directed copying of a boxed value lets stateful standard PMR
    // types retain provider-backed snapshots, rather than std::any's default copy.
    virtual std::any copy_boxed(const std::any& value) const {
        return value;
    }
    // Optional lifetime contract for independently allocated runtime values.
    // Construction either starts one lifetime or throws without starting one.
    virtual bool supports_owned_value() const noexcept {
        return false;
    }
    virtual void construct_owned_value(void*, const std::any&) const {
        throw std::logic_error("type does not support owned values");
    }
    virtual void destroy_owned_value(void*) const noexcept {
        std::terminate();
    }
    virtual void assign_value(void*, const std::any&) const = 0;
    virtual void restore_value(void*, const std::any&) const = 0;
    virtual void write(std::ostream&, const void*, const serialization::Format&,
                       const serialization::Context&) const = 0;
    virtual void read(std::istream&, void*, const serialization::Format&,
                      const serialization::Context&) const = 0;
};
// Validate only completed descriptors; values remain distinguishable from absence.
inline void validate_metadata(MetadataValues& values, MetadataTarget target, std::string_view owner,
                              bool require_keys = true) {
    const auto& schema = metadata_schema();
    for (auto& value : values) {
        auto definition = schema.find(value.key, target);
        const auto prefix = std::string(owner) + " metadata '" + std::string(value.key) + "': ";
        if (!definition)
            throw std::invalid_argument(prefix + "undeclared key or wrong target");
        try {
            definition->type->validate_boxed(value.value);
            value.value = definition->type->copy_boxed(value.value);
            value.type = definition->type;
        } catch (const std::bad_alloc&) {
            throw;
        } catch (const std::exception& error) {
            throw std::invalid_argument(prefix + error.what());
        }
    }
    for (const auto& definition : schema.definitions())
        if (require_keys && definition.required && metadata_applies(definition.target, target) &&
            !find_metadata_value(values, definition.name.programmatic))
            throw std::invalid_argument(std::string(owner) + " metadata '" +
                                        std::string(definition.name.programmatic) +
                                        "': required key missing");
}
namespace detail {
template <class T> struct IsVector : std::false_type {};
template <class T, class A> struct IsVector<std::vector<T, A>> : std::true_type {};
template <class T> struct IsAssociativeContainer : std::false_type {};
template <class K, class V, class C, class A>
struct IsAssociativeContainer<std::map<K, V, C, A>> : std::true_type {};
template <class K, class V, class H, class E, class A>
struct IsAssociativeContainer<std::unordered_map<K, V, H, E, A>> : std::true_type {};
// Container assignment traits check declarations, not the element operations
// instantiated by a particular standard library implementation.
template <class T> struct SafeCopyAssignment : std::bool_constant<std::is_copy_assignable_v<T>> {};
template <class T, class A> struct SafeCopyAssignment<std::vector<T, A>> : SafeCopyAssignment<T> {};
template <class T, std::size_t N>
struct SafeCopyAssignment<std::array<T, N>> : SafeCopyAssignment<T> {};
template <class T> struct SafeCopyAssignment<std::optional<T>> : SafeCopyAssignment<T> {};
template <class K, class V, class C, class A>
struct SafeCopyAssignment<std::map<K, V, C, A>> : SafeCopyAssignment<V> {};
template <class K, class V, class H, class E, class A>
struct SafeCopyAssignment<std::unordered_map<K, V, H, E, A>> : SafeCopyAssignment<V> {};
template <class T> struct IsStructuredCollection : std::false_type {};
template <class T, std::size_t N>
struct IsStructuredCollection<std::array<T, N>> : std::true_type {};
template <class T> struct IsStructuredCollection<std::optional<T>> : std::true_type {};
} // namespace detail
template <class T> class NativeType : public CType {
public:
    using native = T;
    std::type_index native_type() const noexcept override {
        return typeid(T);
    }
    std::size_t size() const noexcept override {
        return sizeof(T);
    }
    std::size_t alignment() const noexcept override {
        return alignof(T);
    }
    bool equals(const CType& rhs) const noexcept override {
        return typeid(*this) == typeid(rhs);
    }
    void validate(const void*) const override {}
    std::any default_value() const override {
        if constexpr (memory::is_pmr_value<T>) {
            T v(memory::resource());
            validate(&v);
            return std::any(std::move(v));
        } else if constexpr (std::default_initializable<T> && std::is_copy_constructible_v<T>) {
            T v{};
            validate(&v);
            return std::any(std::move(v));
        } else
            throw std::logic_error("type has no copyable default");
    }
    void validate_boxed(const std::any& a) const override {
        if constexpr (std::is_copy_constructible_v<T>)
            validate(&std::any_cast<const T&>(a));
        else
            throw std::logic_error("type has no boxed value");
    }
    std::any read_default(std::istream& s, const serialization::Format& f,
                          const serialization::Context& c) const override {
        if constexpr (memory::is_pmr_value<T>) {
            T next(memory::resource());
            read(s, &next, f, c);
            return std::any(std::move(next));
        } else if constexpr (std::default_initializable<T> && std::is_copy_constructible_v<T>) {
            T next{};
            read(s, &next, f, c);
            return std::any(std::move(next));
        } else
            throw std::logic_error("type has no default value");
    }
    void write_value(std::ostream& s, const std::any& a, const serialization::Format& f,
                     const serialization::Context& c) const override {
        if constexpr (std::is_copy_constructible_v<T>)
            write(s, &std::any_cast<const T&>(a), f, c);
        else
            throw std::logic_error("type has no copyable value");
    }
    std::any read_value(std::istream& s, const void* current, const serialization::Format& f,
                        const serialization::Context& c) const override {
        if constexpr (memory::is_pmr_value<T>) {
            T next(*static_cast<const T*>(current), memory::resource());
            read(s, &next, f, c);
            return std::any(std::move(next));
        } else if constexpr (std::is_copy_constructible_v<T>) {
            T next = *static_cast<const T*>(current);
            read(s, &next, f, c);
            return std::any(std::move(next));
        } else
            throw std::logic_error("value is not copyable");
    }
    std::any copy_reference(const std::any& a, bool constant) const override {
        if constexpr (memory::is_pmr_value<T>) {
            if (constant)
                return copy_value(&std::any_cast<std::reference_wrapper<const T>>(a).get());
            return copy_value(&std::any_cast<std::reference_wrapper<T>>(a).get());
        } else if constexpr (std::is_copy_constructible_v<T>) {
            if (constant)
                return std::any(std::any_cast<std::reference_wrapper<const T>>(a).get());
            return std::any(std::any_cast<std::reference_wrapper<T>>(a).get());
        } else
            throw std::logic_error("reference is not copyable");
    }
    std::any copy_value(const void* p) const override {
        if constexpr (memory::is_pmr_value<T>)
            return std::any(T(*static_cast<const T*>(p), memory::resource()));
        else if constexpr (std::is_copy_constructible_v<T>)
            return std::any(*static_cast<const T*>(p));
        else
            throw std::logic_error("value is not copyable");
    }
    std::any copy_boxed(const std::any& value) const override {
        if constexpr (memory::is_pmr_value<T>)
            return copy_value(&std::any_cast<const T&>(value));
        else
            return value;
    }
    bool supports_owned_value() const noexcept override {
        return std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>;
    }
    void construct_owned_value(void* p, const std::any& a) const override {
        if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>) {
            validate_boxed(a);
            const auto& v = std::any_cast<const T&>(a);
            if constexpr (memory::is_pmr_value<T>)
                std::construct_at(static_cast<T*>(p), v, memory::resource());
            else
                std::construct_at(static_cast<T*>(p), v);
        } else
            throw std::logic_error("type does not support owned values");
    }
    void destroy_owned_value(void* p) const noexcept override {
        if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>)
            std::destroy_at(static_cast<T*>(p));
        else
            std::terminate();
    }
    void restore_value(void* p, const std::any& a) const override {
        if constexpr (detail::IsVector<T>::value || detail::IsAssociativeContainer<T>::value) {
            auto& target = *static_cast<T*>(p);
            T next(std::any_cast<const T&>(a), target.get_allocator());
            target.swap(next);
        } else if constexpr (detail::SafeCopyAssignment<T>::value)
            *static_cast<T*>(p) = std::any_cast<const T&>(a);
        else
            throw std::logic_error("value is not copy assignable");
    }
    void assign_value(void* p, const std::any& a) const override {
        auto& v = std::any_cast<const T&>(a);
        validate(&v);
        restore_value(p, a);
    }
    void write(std::ostream& s, const void* p, const serialization::Format& f,
               const serialization::Context& c) const override {
        if constexpr (serialization::FullySerializable<T>) {
            validate(p);
            serialization::write_dispatch(static_cast<serialization::ConfiguredFormats*>(nullptr),
                                          f, s, *static_cast<const T*>(p), c);
        } else
            throw serialization::Error("type has no serialization contract");
    }
    void read(std::istream& s, void* p, const serialization::Format& f,
              const serialization::Context& c) const override {
        if constexpr (serialization::FullySerializable<T> && std::is_move_assignable_v<T>) {
            auto v = serialization::read_dispatch<T>(
                static_cast<serialization::ConfiguredFormats*>(nullptr), f, s, c);
            validate(&v);
            if constexpr (detail::IsVector<T>::value || detail::IsAssociativeContainer<T>::value) {
                auto& target = *static_cast<T*>(p);
                T next(std::move(v), target.get_allocator());
                target.swap(next);
            } else
                *static_cast<T*>(p) = std::move(v);
        } else
            throw serialization::Error("type has no deserialization contract");
    }
};
template <> class NativeType<void> final : public CType {
public:
    using native = void;
    TypeKind kind() const noexcept override {
        return TypeKind::void_type;
    }
    std::type_index native_type() const noexcept override {
        return typeid(void);
    }
    std::size_t size() const noexcept override {
        return 0;
    }
    std::size_t alignment() const noexcept override {
        return 1;
    }
    bool equals(const CType& r) const noexcept override {
        return r.kind() == TypeKind::void_type;
    }
    void validate(const void*) const override {}
    std::any read_default(std::istream&, const serialization::Format&,
                          const serialization::Context&) const override {
        throw std::logic_error("void cannot be read");
    }
    void write_value(std::ostream&, const std::any&, const serialization::Format&,
                     const serialization::Context&) const override {}
    std::any read_value(std::istream&, const void*, const serialization::Format&,
                        const serialization::Context&) const override {
        throw std::logic_error("void cannot be read");
    }
    std::any copy_reference(const std::any&, bool) const override {
        throw std::logic_error("void reference");
    }
    std::any copy_value(const void*) const override {
        return {};
    }
    void assign_value(void*, const std::any&) const override {
        throw std::logic_error("void is not assignable");
    }
    void restore_value(void*, const std::any&) const override {
        throw std::logic_error("void is not assignable");
    }
    void write(std::ostream&, const void*, const serialization::Format&,
               const serialization::Context&) const override {
        throw serialization::Error("void cannot be serialized");
    }
    void read(std::istream&, void*, const serialization::Format&,
              const serialization::Context&) const override {
        throw serialization::Error("void cannot be deserialized");
    }
};
template <class T> using TypedType = std::shared_ptr<const NativeType<T>>;
// Intern immutable descriptors by semantic equality, without extending their lifetimes.
template <class T> TypedType<T> canonical_type(TypedType<T> candidate) {
    if (!candidate)
        throw std::invalid_argument("null type descriptor");
    static std::mutex mutex;
    static memory::Vector<std::weak_ptr<const NativeType<T>>> pool;
    std::lock_guard lock(mutex);
    for (auto i = pool.begin(); i != pool.end();) {
        if (auto p = i->lock()) {
            if (p->equals(*candidate))
                return p;
            ++i;
        } else
            i = pool.erase(i);
    }
    pool.push_back(candidate);
    return candidate;
}
template <class D, class... A> auto make_type(A&&... args) {
    return canonical_type<typename D::native>(memory::make_shared<D>(std::forward<A>(args)...));
}
template <std::integral T>
    requires(!std::same_as<T, bool>)
class CIntegerType final : public NativeType<T> {
    T min_, max_, default_;

public:
    CIntegerType(T min, T max, std::optional<T> initial = {})
        : min_(min), max_(max), default_(initial.value_or(min > 0   ? min
                                                          : max < 0 ? max
                                                                    : T{})) {
        if (max < min)
            throw std::invalid_argument("inverted bounds");
        validate(&default_);
    }
    std::any default_value() const override {
        return default_;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::integer;
    }
    std::optional<NumericBounds> numeric_bounds() const noexcept override {
        return NumericBounds{static_cast<long double>(min_), static_cast<long double>(max_)};
    }
    T minimum() const noexcept {
        return min_;
    }
    T maximum() const noexcept {
        return max_;
    }
    bool equals(const CType& rhs) const noexcept override {
        auto p = dynamic_cast<const CIntegerType*>(&rhs);
        return p && p->min_ == min_ && p->max_ == max_ && p->default_ == default_;
    }
    void validate(const void* value) const override {
        const T v = *static_cast<const T*>(value);
        if (v < min_ || v > max_)
            throw std::out_of_range("integer outside semantic range");
    }
};
template <std::integral T>
    requires(!std::same_as<T, bool>)
TypedType<T> integer_type(T min = std::numeric_limits<T>::lowest(),
                          T max = std::numeric_limits<T>::max(),
                          std::type_identity_t<std::optional<T>> initial = {}) {
    return make_type<CIntegerType<T>>(min, max, initial);
}
inline TypedType<std::string> string_type() {
    return make_type<NativeType<std::string>>();
}
// Own one actual native value with its descriptor, alignment and lifetime.
// This is not a member of the reflected CObject and has no member offset.
// Exposed addresses are borrowed until assignment, move or destruction.
class RuntimeValue {
    TypePtr type_;
    void* storage_ = nullptr;

    static void check(const TypePtr& type) {
        if (!type || !type->supports_owned_value() || !type->size() || !type->alignment() ||
            (type->alignment() & (type->alignment() - 1)))
            throw std::invalid_argument("unsupported runtime value type");
    }
    void initialize(const std::any& value) {
        storage_ = memory::allocate(type_->size(), type_->alignment());
        try {
            type_->construct_owned_value(storage_, value);
        } catch (...) {
            memory::deallocate(storage_, type_->size(), type_->alignment());
            storage_ = nullptr;
            throw;
        }
    }
    void clear() noexcept {
        if (storage_) {
            type_->destroy_owned_value(storage_);
            memory::deallocate(storage_, type_->size(), type_->alignment());
        }
    }

public:
    explicit RuntimeValue(TypePtr type) : type_(std::move(type)) {
        check(type_);
        initialize(type_->default_value());
    }
    RuntimeValue(TypePtr type, const std::any& value) : type_(std::move(type)) {
        check(type_);
        initialize(value);
    }
    RuntimeValue(const RuntimeValue& other) : type_(other.type_) {
        if (other)
            initialize(other.boxed());
    }
    RuntimeValue(RuntimeValue&& other) noexcept
        : type_(std::move(other.type_)), storage_(std::exchange(other.storage_, nullptr)) {}
    ~RuntimeValue() {
        clear();
    }
    void swap(RuntimeValue& other) noexcept {
        type_.swap(other.type_);
        std::swap(storage_, other.storage_);
    }
    RuntimeValue& operator=(const RuntimeValue& other) {
        if (this != &other) {
            RuntimeValue next(other);
            swap(next);
        }
        return *this;
    }
    RuntimeValue& operator=(RuntimeValue&& other) noexcept {
        if (this != &other) {
            RuntimeValue next(std::move(other));
            swap(next);
        }
        return *this;
    }
    explicit operator bool() const noexcept {
        return storage_ != nullptr;
    }
    const CType& type() const {
        if (!storage_)
            throw std::logic_error("empty runtime value");
        return *type_;
    }
    TypePtr descriptor() const noexcept {
        return type_;
    }
    const void* address() const {
        (void)type();
        return storage_;
    }
    std::any boxed() const {
        return type().copy_value(address());
    }
    template <class T> const T& get() const {
        if (type().native_type() != typeid(T))
            throw std::invalid_argument("runtime value native type mismatch");
        return *static_cast<const T*>(address());
    }
    void assign(const std::any& value) {
        (void)type();
        RuntimeValue next(type_, value);
        swap(next);
    }
    void reset() {
        assign(type().default_value());
    }
};
// An explicit once-per-title type vocabulary. No dynamic properties exist
// unless the application enables the mode before its title's I/O and edits.
struct DynamicPropertyType {
    memory::String tag;
    TypePtr type;
};
class DynamicPropertySchema {
    memory::Vector<DynamicPropertyType> types_;

public:
    DynamicPropertySchema(std::initializer_list<DynamicPropertyType> types) {
        for (const auto& type : types) {
            if (type.tag.empty() || !type.type || !type.type->supports_owned_value() ||
                find(type.tag))
                throw std::invalid_argument("invalid or duplicate dynamic type tag");
            types_.push_back(type);
        }
    }
    std::span<const DynamicPropertyType> types() const noexcept {
        return types_;
    }
    const DynamicPropertyType* find(std::string_view tag) const noexcept {
        for (auto& entry : types_)
            if (entry.tag == tag)
                return &entry;
        return nullptr;
    }
    const DynamicPropertyType& require(std::string_view tag) const {
        if (auto p = find(tag))
            return *p;
        throw std::invalid_argument("unregistered dynamic property type: " + std::string(tag));
    }
};
namespace detail {
inline std::optional<DynamicPropertySchema>& dynamic_schema_storage() {
    static std::optional<DynamicPropertySchema> schema;
    return schema;
}
} // namespace detail
inline const DynamicPropertySchema* dynamic_property_schema() noexcept {
    auto& schema = detail::dynamic_schema_storage();
    return schema ? &*schema : nullptr;
}
inline void configure_dynamic_properties(DynamicPropertySchema schema) {
    auto& storage = detail::dynamic_schema_storage();
    if (storage)
        throw std::logic_error("dynamic property mode already configured");
    storage.emplace(std::move(schema));
}
inline constexpr std::string_view dynamic_section_name = "Dynamic Properties";
struct DynamicProperty {
    memory::String key, tag;
    RuntimeValue value;
};
class DynamicPropertyBag : public memory::Allocated {
    memory::Vector<DynamicProperty> entries_;
    friend class serialization::detail::UnknownPopulationBuilder;
    auto locate(std::string_view key) {
        return std::find_if(entries_.begin(), entries_.end(),
                            [&](const auto& p) { return p.key == key; });
    }

public:
    const auto& entries() const noexcept {
        return entries_;
    }
    bool empty() const noexcept {
        return entries_.empty();
    }
    const DynamicProperty& at(std::string_view key) const {
        for (const auto& entry : entries_)
            if (entry.key == key)
                return entry;
        throw std::out_of_range("unknown dynamic property: " + std::string(key));
    }
    void add(std::string_view key, std::string_view tag, const std::any& value) {
        auto schema = dynamic_property_schema();
        if (!schema)
            throw std::logic_error("dynamic property mode disabled");
        if (key.empty() || key == dynamic_section_name || locate(key) != entries_.end())
            throw std::invalid_argument("empty, reserved or duplicate dynamic property name");
        auto& type = schema->require(tag);
        entries_.push_back({memory::String(key), type.tag, RuntimeValue(type.type, value)});
    }
    void set(std::string_view key, const std::any& value) {
        auto p = locate(key);
        if (p == entries_.end())
            throw std::out_of_range("unknown dynamic property");
        p->value.assign(value);
    }
    void erase(std::string_view key) {
        auto p = locate(key);
        if (p == entries_.end())
            throw std::out_of_range("unknown dynamic property");
        entries_.erase(p);
    }
    void rename(std::string_view key, std::string_view replacement) {
        auto p = locate(key);
        if (p == entries_.end())
            throw std::out_of_range("unknown dynamic property");
        if (key == replacement)
            return;
        if (replacement.empty() || replacement == dynamic_section_name ||
            locate(replacement) != entries_.end())
            throw std::invalid_argument("empty, reserved or duplicate dynamic property name");
        p->key = memory::String(replacement);
    }
};
class CObject : public std::enable_shared_from_this<CObject>, public memory::Allocated {
    friend class ObjectView;
    friend class serialization::detail::UnknownPopulationBuilder;
    mutable std::shared_ptr<int> life_;
    std::unique_ptr<serialization::GenericData> generic_;
    std::unique_ptr<DynamicPropertyBag> dynamic_;
    std::weak_ptr<int> lifetime() const {
        if (!life_)
            life_ = memory::make_shared<int>(0);
        return life_;
    }

public:
    CObject() = default;
    CObject(const CObject& other)
        : std::enable_shared_from_this<CObject>(),
          generic_(other.generic_ ? std::make_unique<serialization::GenericData>(*other.generic_)
                                  : nullptr),
          dynamic_(other.copy_dynamic_data()) {}
    CObject(CObject&& other) noexcept
        : generic_(std::move(other.generic_)), dynamic_(std::move(other.dynamic_)) {}
    CObject& operator=(const CObject& other) {
        if (this != &other) {
            auto next_generic = other.generic_
                                    ? std::make_unique<serialization::GenericData>(*other.generic_)
                                    : nullptr;
            auto next_dynamic = other.copy_dynamic_data();
            generic_ = std::move(next_generic);
            dynamic_ = std::move(next_dynamic);
        }
        return *this;
    }
    CObject& operator=(CObject&& other) noexcept {
        if (this != &other) {
            generic_ = std::move(other.generic_);
            dynamic_ = std::move(other.dynamic_);
        }
        return *this;
    }
    std::span<const DynamicProperty> dynamic_properties() const noexcept {
        return dynamic_ ? std::span<const DynamicProperty>(dynamic_->entries())
                        : std::span<const DynamicProperty>{};
    }
    const DynamicProperty& dynamic_property(std::string_view key) const {
        if (!dynamic_)
            throw std::out_of_range("unknown dynamic property");
        return dynamic_->at(key);
    }
    DynamicPropertyBag dynamic_snapshot() const {
        return dynamic_ ? *dynamic_ : DynamicPropertyBag{};
    }
    std::unique_ptr<DynamicPropertyBag> copy_dynamic_data() const {
        return dynamic_ ? std::make_unique<DynamicPropertyBag>(*dynamic_) : nullptr;
    }
    // Trusted transaction rollback, analogous to replace_generic_data.
    void replace_dynamic_data(std::unique_ptr<DynamicPropertyBag> data) noexcept {
        dynamic_ = std::move(data);
    }
    void set_dynamic_properties(DynamicPropertyBag next);
    void add_dynamic_property(std::string_view key, std::string_view tag, const std::any& value) {
        auto next = dynamic_snapshot();
        next.add(key, tag, value);
        set_dynamic_properties(std::move(next));
    }
    void set_dynamic_property(std::string_view key, const std::any& value) {
        auto next = dynamic_snapshot();
        next.set(key, value);
        set_dynamic_properties(std::move(next));
    }
    void erase_dynamic_property(std::string_view key) {
        auto next = dynamic_snapshot();
        next.erase(key);
        set_dynamic_properties(std::move(next));
    }
    void rename_dynamic_property(std::string_view key, std::string_view replacement) {
        auto next = dynamic_snapshot();
        next.rename(key, replacement);
        set_dynamic_properties(std::move(next));
    }
    const serialization::GenericData* generic_data() const noexcept {
        return generic_.get();
    }
    const memory::Vector<serialization::GenericProperty>& generic_properties() const noexcept {
        static const memory::Vector<serialization::GenericProperty> empty;
        return generic_ ? generic_->properties : empty;
    }
    void replace_generic_data(std::unique_ptr<serialization::GenericData> data) noexcept {
        generic_ = std::move(data);
    }
    void edit_generic_property(std::string_view key, serialization::GenericValue value) {
        if (generic_ && generic_->stream_provenance)
            throw serialization::Error(
                "opaque dictionary-backed fields cannot be edited as raw bytes");
        if (generic_)
            for (auto& p : generic_->properties)
                if (p.key == key) {
                    p.value = std::move(value);
                    p.promoted.reset();
                    return;
                }
        throw std::out_of_range("unknown generic property");
    }
    // Restore a complete field snapshot (including a promoted interpretation).
    // As with replace_generic_data, the caller supplies trusted consistent data.
    void replace_generic_property(serialization::GenericProperty value) {
        if (generic_)
            for (auto& p : generic_->properties)
                if (p.key == value.key) {
                    p = std::move(value);
                    return;
                }
        throw std::out_of_range("unknown generic property");
    }
    virtual bool handle_unknown_property(std::string_view, const serialization::GenericValue&) {
        return false;
    }
    virtual ~CObject() {
        life_.reset();
    }
    virtual const CClassInfo& class_info() const = 0;
    static const CClassInfo& static_class_info();
    static std::unique_ptr<CObject> lo6rs_make_unknown();
};
class ObjectView {
    const CObject* ptr_{};
    std::weak_ptr<int> life_;
    bool read_only_{};

public:
    ObjectView() = default;
    explicit ObjectView(CObject& obj) : ptr_(&obj), life_(obj.lifetime()) {}
    explicit ObjectView(const CObject& obj) : ptr_(&obj), life_(obj.lifetime()), read_only_(true) {}
    bool alive() const noexcept {
        return ptr_ && !life_.expired();
    }
    const CObject* identity() const noexcept {
        return ptr_;
    }
    bool read_only() const noexcept {
        return read_only_;
    }
    const CObject& read() const {
        if (!alive())
            throw std::runtime_error("object no longer alive");
        return *ptr_;
    }
    CObject& get() const {
        if (read_only_)
            throw std::invalid_argument("read-only object");
        return const_cast<CObject&>(read());
    }
};
namespace serialization {
template <class T, class F>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
struct Codec<T*, F> {
    static void write(std::ostream& s, T* const& p, const Context& c) {
        if (c.write_graph_reference) {
            c.write_graph_reference(s, p, c);
            return;
        }
        if (c.write_tree_object) {
            if (p)
                throw Error("tree cannot represent a non-owning object reference");
            c.write_tree_object(s, nullptr, c, &std::remove_const_t<T>::static_class_info());
            return;
        }
        std::string id;
        if (p) {
            auto i = c.object_ids.find(p);
            if (i != c.object_ids.end())
                id = i->second;
            else if (c.discover_object)
                id = c.discover_object(*p);
            else
                throw Error("unregistered object reference");
        }
        if (p && id.empty())
            throw Error("empty nonnull object identity");
        detail::write_object_identity<F>(s, id, c);
    }
    static T* read(std::istream& s, const Context& c) {
        if (c.read_tree_object) {
            auto& f = format<F>();
            if (!detail::tree_headers(f) ||
                !detail::tree_header_read(s, f, &std::remove_const_t<T>::static_class_info(), c)
                     .empty())
                throw Error("tree cannot represent a non-owning object reference");
            return nullptr;
        }
        auto id = c.read_graph_reference ? c.read_graph_reference(s, c)
                                         : detail::read_object_identity<F>(s, c);
        if (id.empty())
            return nullptr;
        auto i = c.objects.find(id);
        if (i == c.objects.end()) {
            if constexpr (std::is_const_v<T>) {
                if (auto j = c.const_objects.find(id); j != c.const_objects.end()) {
                    auto p = dynamic_cast<T*>(j->second);
                    if (!p)
                        throw Error("incompatible object reference");
                    return p;
                }
            }
            if (c.resolve_object) {
                auto p = dynamic_cast<T*>(
                    c.resolve_object(id, std::remove_const_t<T>::static_class_info()));
                if (!p)
                    throw Error("incompatible object reference");
                return p;
            }
            throw Error("unresolved or read-only object reference: " + id);
        }
        auto p = dynamic_cast<T*>(i->second);
        if (!p)
            throw Error("incompatible object reference");
        return p;
    }
};
template <class T, class F>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
struct Codec<std::shared_ptr<T>, F> {
    static void write(std::ostream& s, const std::shared_ptr<T>& p, const Context& c) {
        if (c.write_tree_object) {
            c.write_tree_object(s, p.get(), c.nested(),
                                &std::remove_const_t<T>::static_class_info());
            return;
        }
        Codec<T*, F>::write(s, p.get(), c);
    }
    static std::shared_ptr<T> read(std::istream& s, const Context& c) {
        if (c.read_tree_object) {
            auto owner = c.read_tree_object(s, std::remove_const_t<T>::static_class_info(),
                                            c.nested(), false);
            auto result = std::dynamic_pointer_cast<T>(owner);
            if (owner && !result)
                throw Error("incompatible native tree object");
            return result;
        }
        auto p = Codec<T*, F>::read(s, c);
        if (!p)
            return {};
        auto owner = p->weak_from_this().lock();
        if (!owner)
            throw Error("shared reference target has no shared owner");
        return std::shared_ptr<T>(std::move(owner), p);
    }
};
template <class T, class F>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
struct Codec<std::weak_ptr<T>, F> {
    static void write(std::ostream& s, const std::weak_ptr<T>& p, const Context& c) {
        if (c.write_tree_object) {
            auto owner = p.lock();
            Codec<T*, F>::write(s, owner.get(), c);
            return;
        }
        Codec<std::shared_ptr<T>, F>::write(s, p.lock(), c);
    }
    static std::weak_ptr<T> read(std::istream& s, const Context& c) {
        if (c.read_tree_object) {
            (void)Codec<T*, F>::read(s, c);
            return {};
        }
        return Codec<std::shared_ptr<T>, F>::read(s, c);
    }
};

} // namespace serialization
template <class T> TypedType<T> value_type() {
    return make_type<NativeType<T>>();
}
template <std::floating_point T> class CFloatType final : public NativeType<T> {
    T min_, max_, default_;

public:
    CFloatType(T min, T max, std::optional<T> initial = {})
        : min_(min), max_(max), default_(initial.value_or(min > 0   ? min
                                                          : max < 0 ? max
                                                                    : T{})) {
        if (!(min <= max))
            throw std::invalid_argument("invalid floating bounds");
        validate(&default_);
    }
    std::any default_value() const override {
        return default_;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::floating;
    }
    std::optional<NumericBounds> numeric_bounds() const noexcept override {
        return NumericBounds{static_cast<long double>(min_), static_cast<long double>(max_)};
    }
    T minimum() const noexcept {
        return min_;
    }
    T maximum() const noexcept {
        return max_;
    }
    bool equals(const CType& r) const noexcept override {
        auto p = dynamic_cast<const CFloatType*>(&r);
        return p && p->min_ == min_ && p->max_ == max_ && p->default_ == default_;
    }
    void validate(const void* v) const override {
        auto x = *static_cast<const T*>(v);
        if (!(x >= min_ && x <= max_))
            throw std::out_of_range("float outside semantic range");
    }
};
template <std::floating_point T>
TypedType<T> float_type(T min = std::numeric_limits<T>::lowest(),
                        T max = std::numeric_limits<T>::max(),
                        std::type_identity_t<std::optional<T>> initial = {}) {
    return make_type<CFloatType<T>>(min, max, initial);
}
inline TypedType<void> void_type() {
    return value_type<void>();
}
template <class T>
    requires std::copy_constructible<T> && std::equality_comparable<T>
class CDefaultValueType final : public NativeType<T> {
    T default_;
    static T store(T value) {
        if constexpr (memory::is_pmr_value<T>)
            return T(value, memory::resource());
        else
            return value;
    }

public:
    explicit CDefaultValueType(T value) : default_(store(std::move(value))) {}
    std::any default_value() const override {
        return this->copy_value(&default_);
    }
    bool equals(const CType& other) const noexcept override {
        auto p = dynamic_cast<const CDefaultValueType*>(&other);
        if (!p)
            return false;
        try {
            return p->default_ == default_;
        } catch (...) {
            return false;
        }
    }
};
template <class T>
    requires std::copy_constructible<T> && std::equality_comparable<T>
TypedType<T> value_type(T initial) {
    return make_type<CDefaultValueType<T>>(std::move(initial));
}
inline TypedType<bool> boolean_type() {
    return value_type<bool>();
}
inline TypedType<bool> boolean_type(bool initial) {
    return initial ? value_type(true) : boolean_type();
}
template <class T>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
class CObjectPointerType final : public NativeType<T*> {
    using Base = std::remove_const_t<T>;
    ClassAccessor accessor_ = &Base::static_class_info;
    bool nullable_;

public:
    explicit CObjectPointerType(bool nullable) : nullable_(nullable) {}
    ObjectReferenceKind object_reference_kind() const noexcept override {
        return ObjectReferenceKind::borrowed;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::pointer;
    }
    ClassAccessor class_accessor() const noexcept override {
        return accessor_;
    }
    bool nullable() const noexcept override {
        return nullable_;
    }
    const void* dereference(const void* p) const override {
        return *static_cast<T* const*>(p);
    }
    const CObject* object_target(const void* p) const override {
        return *static_cast<T* const*>(p);
    }
    const CObject* object_from_value(const std::any& a) const override {
        return std::any_cast<T*>(a);
    }
    bool pointee_const() const noexcept override {
        return std::is_const_v<T>;
    }
    std::any object_value(const CObject* obj, bool read_only = false) const override {
        if (obj && read_only && !std::is_const_v<T>)
            throw std::invalid_argument("read-only object cannot convert to mutable pointer");
        auto p = dynamic_cast<const Base*>(obj);
        if (obj && !p)
            throw std::invalid_argument("incompatible object type");
        T* result;
        if constexpr (std::is_const_v<T>)
            result = p;
        else
            result = const_cast<Base*>(p);
        validate(&result);
        return result;
    }
    bool equals(const CType& r) const noexcept override {
        auto p = dynamic_cast<const CObjectPointerType*>(&r);
        return p && p->nullable_ == nullable_;
    }
    void validate(const void* p) const override {
        if (!nullable_ && !*static_cast<T* const*>(p))
            throw std::invalid_argument("null object reference");
    }
};
template <class T>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
TypedType<T*> object_pointer_type(bool nullable = true) {
    return make_type<CObjectPointerType<T>>(nullable);
}
// Smart object properties preserve the existing shared control block. Never
// manufacture ownership from a raw address or turn a weak property into a
// long-lived retaining reference in the editor.
template <class T, bool Weak>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
class CSmartObjectType final
    : public NativeType<std::conditional_t<Weak, std::weak_ptr<T>, std::shared_ptr<T>>> {
    using Base = std::remove_const_t<T>;
    using Storage = std::conditional_t<Weak, std::weak_ptr<T>, std::shared_ptr<T>>;
    bool nullable_;
    static std::shared_ptr<T> lock(const Storage& p) {
        if constexpr (Weak)
            return p.lock();
        else
            return p;
    }

public:
    explicit CSmartObjectType(bool nullable) : nullable_(nullable) {}
    ObjectReferenceKind object_reference_kind() const noexcept override {
        return Weak ? ObjectReferenceKind::weak : ObjectReferenceKind::shared;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::pointer;
    }
    ClassAccessor class_accessor() const noexcept override {
        return &Base::static_class_info;
    }
    bool nullable() const noexcept override {
        return nullable_;
    }
    bool pointee_const() const noexcept override {
        return std::is_const_v<T>;
    }
    bool equals(const CType& other) const noexcept override {
        auto p = dynamic_cast<const CSmartObjectType*>(&other);
        return p && p->nullable_ == nullable_;
    }
    const void* dereference(const void* p) const override {
        return object_target(p);
    }
    const CObject* object_target(const void* p) const override {
        return lock(*static_cast<const Storage*>(p)).get();
    }
    bool can_follow_unbound_object() const noexcept override {
        return true;
    }
    const CObject* object_from_value(const std::any& v) const override {
        return lock(std::any_cast<const Storage&>(v)).get();
    }
    void validate(const void* p) const override {
        if (!nullable_ && !lock(*static_cast<const Storage*>(p)))
            throw std::invalid_argument("null or expired smart object reference");
    }
    std::any object_value(const CObject* o, bool read_only = false) const override {
        if (o && read_only && !std::is_const_v<T>)
            throw std::invalid_argument("read-only object cannot convert to mutable smart pointer");
        std::shared_ptr<T> value;
        if (o) {
            auto p = dynamic_cast<const Base*>(o);
            if (!p)
                throw std::invalid_argument("incompatible smart object reference");
            if constexpr (std::is_const_v<T>) {
                auto owner = o->weak_from_this().lock();
                if (!owner)
                    throw std::invalid_argument("object has no shared owner");
                value = std::shared_ptr<T>(std::move(owner), p);
            } else {
                auto owner = const_cast<CObject*>(o)->weak_from_this().lock();
                if (!owner)
                    throw std::invalid_argument("object has no shared owner");
                value = std::shared_ptr<T>(std::move(owner), const_cast<Base*>(p));
            }
        }
        Storage storage = value;
        validate(&storage);
        return storage;
    }
};
template <class T> TypedType<std::shared_ptr<T>> shared_object_type(bool nullable = true) {
    return make_type<CSmartObjectType<T, false>>(nullable);
}
template <class T> TypedType<std::weak_ptr<T>> weak_object_type(bool nullable = true) {
    return make_type<CSmartObjectType<T, true>>(nullable);
}
// Native pointers have no persistent identity by default. They are usable in
// method reflection, but not serializable properties unless a codec exists.
template <class T>
    requires((std::is_object_v<T> || std::is_void_v<T>) && !std::is_volatile_v<T>)
class CNativePointerType final : public NativeType<T*> {
    TypedType<std::remove_const_t<T>> element_;
    bool nullable_;

public:
    CNativePointerType(TypedType<std::remove_const_t<T>> e, bool nullable)
        : element_(std::move(e)), nullable_(nullable) {
        if (!element_)
            throw std::invalid_argument("null pointee descriptor");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::pointer;
    }
    const CType* element_type() const noexcept override {
        return element_.get();
    }
    bool nullable() const noexcept override {
        return nullable_;
    }
    bool pointee_const() const noexcept override {
        return std::is_const_v<T>;
    }
    bool equals(const CType& r) const noexcept override {
        auto p = dynamic_cast<const CNativePointerType*>(&r);
        return p && p->nullable_ == nullable_ && element_->equals(*p->element_);
    }
    void validate(const void* p) const override {
        if (!nullable_ && !*static_cast<T* const*>(p))
            throw std::invalid_argument("null native pointer");
    }
    const void* dereference(const void* p) const override {
        validate(p);
        return *static_cast<T* const*>(p);
    }
};
template <class T>
    requires((std::is_object_v<T> || std::is_void_v<T>) && !std::is_volatile_v<T>)
TypedType<T*> native_pointer_type(TypedType<std::remove_const_t<T>> e, bool nullable = true) {
    return make_type<CNativePointerType<T>>(std::move(e), nullable);
}
template <class T, std::size_t N> class CArrayType final : public NativeType<std::array<T, N>> {
    TypedType<T> element_;

public:
    explicit CArrayType(TypedType<T> e) : element_(std::move(e)) {
        if (!element_)
            throw std::invalid_argument("null element type");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::array;
    }
    std::any default_value() const override {
        std::vector<std::any> values;
        values.reserve(N);
        for (std::size_t i = 0; i < N; ++i)
            values.push_back(element_->default_value());
        return compose(values);
    }
    void visit_resource_references(const void* p,
                                   const ResourceReferenceVisitor& visit) const override {
        for (std::size_t i = 0; i < element_count(p); ++i)
            element_->visit_resource_references(element_address(p, i), visit);
    }
    const CType* element_type() const noexcept override {
        return element_.get();
    }
    bool equals(const CType& r) const noexcept override {
        auto p = dynamic_cast<const CArrayType*>(&r);
        return p && element_->equals(*p->element_);
    }
    std::vector<std::any> elements(const std::any& a) const override {
        using Storage = std::array<T, N>;
        auto& v = std::any_cast<const Storage&>(a);
        std::vector<std::any> result;
        auto n = element_count(&v);
        result.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
            result.push_back(element_->copy_value(element_address(&v, i)));
        return result;
    }
    std::any compose(const std::vector<std::any>& values) const override {
        using Storage = std::array<T, N>;
        if (values.size() != N)
            throw std::invalid_argument("array size mismatch");
        if constexpr (std::is_copy_constructible_v<T>) {
            auto make = [&]<std::size_t... I>(std::index_sequence<I...>) {
                return Storage{std::any_cast<const T&>(values[I])...};
            };
            auto result = make(std::make_index_sequence<N>{});
            validate(&result);
            return result;
        } else
            throw std::logic_error("array elements cannot be copied");
    }
    std::optional<std::size_t> fixed_extent() const noexcept override {
        return N;
    }
    std::size_t element_count(const void*) const override {
        return N;
    }
    const void* element_address(const void* p, std::size_t i) const override {
        return &static_cast<const std::array<T, N>*>(p)->at(i);
    }
    void* element_address(void* p, std::size_t i) const override {
        return &static_cast<std::array<T, N>*>(p)->at(i);
    }
    void validate(const void* p) const override {
        for (auto& x : *static_cast<const std::array<T, N>*>(p))
            element_->validate(&x);
    }
    void write(std::ostream& s, const void* p, const serialization::Format& f,
               const serialization::Context& c) const override {
        auto child = c.sequence_element();
        validate(p);
        if (N > c.max_collection)
            throw serialization::Error("collection limit exceeded");
        serialization::detail::sequence_begin(s, f, N, c);
        std::size_t index = 0;
        for (auto& x : *static_cast<const std::array<T, N>*>(p)) {
            serialization::detail::sequence_item_begin(s, f, c, index++);
            element_->write(s, &x, f, child);
            serialization::detail::sequence_item_end(s, f, c);
        }
        serialization::detail::sequence_end(s, f, c);
    }
    std::any read_default(std::istream& s, const serialization::Format& f,
                          const serialization::Context& c) const override {
        auto child = c.sequence_element();
        if (N > c.max_collection)
            throw serialization::Error("array size mismatch");
        auto sequence = serialization::detail::sequence_reader(s, f, N, c);
        std::vector<std::any> values;
        values.reserve(N);
        for (std::size_t i = 0; i < N; ++i) {
            if (!sequence.next())
                throw serialization::Error("array size mismatch");
            sequence.begin_item();
            values.push_back(element_->read_default(s, f, child));
            sequence.item();
        }
        sequence.finish();
        return compose(values);
    }
    std::any read_value(std::istream& s, const void*, const serialization::Format& f,
                        const serialization::Context& c) const override {
        return read_default(s, f, c);
    }
    void restore_value(void* p, const std::any& value) const override {
        auto& next = std::any_cast<const std::array<T, N>&>(value);
        for (std::size_t i = 0; i < N; ++i)
            element_->restore_value(element_address(p, i), element_->copy_value(&next[i]));
    }
    void assign_value(void* p, const std::any& value) const override {
        auto& next = std::any_cast<const std::array<T, N>&>(value);
        validate(&next);
        auto before = this->copy_value(p);
        try {
            for (std::size_t i = 0; i < N; ++i)
                element_->assign_value(element_address(p, i), element_->copy_value(&next[i]));
        } catch (...) {
            restore_value(p, before);
            throw;
        }
    }
    void read(std::istream& s, void* p, const serialization::Format& f,
              const serialization::Context& c) const override {
        auto value = read_default(s, f, c);
        assign_value(p, value);
    }
};
template <class T, std::size_t N> TypedType<std::array<T, N>> array_type(TypedType<T> e) {
    return make_type<CArrayType<T, N>>(std::move(e));
}
template <class T, class A = std::allocator<T>>
    requires(!std::same_as<T, bool>) && std::default_initializable<A> &&
            (std::allocator_traits<A>::is_always_equal::value || memory::is_pmr_allocator<A, T>)
class CSequenceType final : public NativeType<std::vector<T, A>> {
    TypedType<T> element_;

public:
    explicit CSequenceType(TypedType<T> e) : element_(std::move(e)) {
        if (!element_)
            throw std::invalid_argument("null element type");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::sequence;
    }
    void visit_resource_references(const void* p,
                                   const ResourceReferenceVisitor& visit) const override {
        for (std::size_t i = 0; i < element_count(p); ++i)
            element_->visit_resource_references(element_address(p, i), visit);
    }
    const CType* element_type() const noexcept override {
        return element_.get();
    }
    bool equals(const CType& r) const noexcept override {
        auto p = dynamic_cast<const CSequenceType*>(&r);
        return p && element_->equals(*p->element_);
    }
    std::vector<std::any> elements(const std::any& a) const override {
        using Storage = std::vector<T, A>;
        auto& v = std::any_cast<const Storage&>(a);
        std::vector<std::any> result;
        auto n = element_count(&v);
        result.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
            result.push_back(element_->copy_value(element_address(&v, i)));
        return result;
    }
    std::any compose(const std::vector<std::any>& values) const override {
        using Storage = std::vector<T, A>;
        Storage result = [] {
            if constexpr (memory::is_pmr_allocator<A, T>)
                return Storage(memory::resource());
            else
                return Storage{};
        }();
        result.reserve(values.size());
        for (auto& value : values) {
            auto& v = std::any_cast<const T&>(value);
            element_->validate(&v);
            result.push_back(v);
        }
        return result;
    }
    std::size_t element_count(const void* p) const override {
        return static_cast<const std::vector<T, A>*>(p)->size();
    }
    const void* element_address(const void* p, std::size_t i) const override {
        return &static_cast<const std::vector<T, A>*>(p)->at(i);
    }
    void* element_address(void* p, std::size_t i) const override {
        return &static_cast<std::vector<T, A>*>(p)->at(i);
    }
    void validate(const void* p) const override {
        for (auto& x : *static_cast<const std::vector<T, A>*>(p))
            element_->validate(&x);
    }
    void write(std::ostream& s, const void* p, const serialization::Format& f,
               const serialization::Context& c) const override {
        auto child = c.sequence_element();
        validate(p);
        auto& v = *static_cast<const std::vector<T, A>*>(p);
        if (v.size() > c.max_collection)
            throw serialization::Error("collection limit exceeded");
        serialization::detail::sequence_begin(s, f, v.size(), c);
        std::size_t index = 0;
        for (auto& x : v) {
            serialization::detail::sequence_item_begin(s, f, c, index++);
            element_->write(s, &x, f, child);
            serialization::detail::sequence_item_end(s, f, c);
        }
        serialization::detail::sequence_end(s, f, c);
    }
    void read(std::istream& s, void* p, const serialization::Format& f,
              const serialization::Context& c) const override {
        auto child = c.sequence_element();
        auto sequence = serialization::detail::sequence_reader(s, f, c.max_collection, c);
        auto& target = *static_cast<std::vector<T, A>*>(p);
        std::vector<T, A> next(target.get_allocator());
        next.reserve(sequence.reserve_hint());
        while (sequence.next()) {
            sequence.begin_item();
            next.emplace_back(std::any_cast<T>(element_->read_default(s, f, child)));
            sequence.item();
        }
        sequence.finish();
        validate(&next);
        target.swap(next);
    }
};
template <class T, class A = std::allocator<T>>
    requires(!std::same_as<T, bool>) && std::default_initializable<A> &&
            (std::allocator_traits<A>::is_always_equal::value || memory::is_pmr_allocator<A, T>)
TypedType<std::vector<T, A>> sequence_type(TypedType<T> e) {
    return make_type<CSequenceType<T, A>>(std::move(e));
}
template <class M> class CAssociativeType final : public NativeType<M> {
    using K = typename M::key_type;
    using V = typename M::mapped_type;
    TypedType<K> key_;
    TypedType<V> mapped_;
    static M snapshot(const std::any& value) {
        auto& native = std::any_cast<const M&>(value);
        if constexpr (memory::is_pmr_value<M>)
            return M(native, memory::resource());
        else
            return native;
    }

public:
    CAssociativeType(TypedType<K> key, TypedType<V> mapped)
        : key_(std::move(key)), mapped_(std::move(mapped)) {
        if (!key_ || !mapped_ || key_->class_accessor() || key_->element_type() ||
            key_->kind() == TypeKind::reference || key_->kind() == TypeKind::pointer ||
            key_->kind() == TypeKind::list_item || key_->kind() == TypeKind::object)
            throw std::invalid_argument("invalid associative key or mapped descriptor");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::associative;
    }
    bool ordered_keys() const noexcept override {
        return serialization::detail::ordered_associative<M>;
    }
    const CType* key_type() const noexcept override {
        return key_.get();
    }
    const CType* mapped_type() const noexcept override {
        return mapped_.get();
    }
    bool equals(const CType& other) const noexcept override {
        auto* map = dynamic_cast<const CAssociativeType*>(&other);
        return map && key_->equals(*map->key_) && mapped_->equals(*map->mapped_);
    }
    void validate(const void* p) const override {
        for (const auto& [key, value] : *static_cast<const M*>(p)) {
            key_->validate(&key);
            mapped_->validate(&value);
        }
    }
    void visit_resource_references(const void* p,
                                   const ResourceReferenceVisitor& visit) const override {
        for (const auto& [key, value] : *static_cast<const M*>(p))
            mapped_->visit_resource_references(&value, visit);
    }
    void visit_mapped_values(void* p, const std::function<void(void*)>& visit) const override {
        for (auto& [key, value] : *static_cast<M*>(p))
            visit(&value);
    }
    AssociativeEntries entries(const std::any& value) const override {
        auto& native = std::any_cast<const M&>(value);
        AssociativeEntries result;
        result.reserve(native.size());
        for (auto entry : serialization::detail::sorted_entries(native))
            result.emplace_back(key_->copy_value(&entry->first),
                                mapped_->copy_value(&entry->second));
        return result;
    }
    std::any compose_entries(const AssociativeEntries& entries) const override {
        auto result = serialization::detail::make_associative<M>();
        for (auto& [key, value] : entries) {
            key_->validate_boxed(key);
            mapped_->validate_boxed(value);
            if (!result.emplace(std::any_cast<const K&>(key), std::any_cast<const V&>(value))
                     .second)
                throw std::invalid_argument("duplicate associative key");
        }
        return std::any(std::move(result));
    }
    std::any map_set(const std::any& current, const std::any& key,
                     const std::any& value) const override {
        key_->validate_boxed(key);
        mapped_->validate_boxed(value);
        auto result = snapshot(current);
        // Erase and insert on the staged copy, not the destination. This also
        // avoids bypassing a mapped descriptor's value semantics via assignment.
        result.erase(std::any_cast<const K&>(key));
        result.emplace(std::any_cast<const K&>(key), std::any_cast<const V&>(value));
        validate(&result);
        return std::any(std::move(result));
    }
    std::any map_erase(const std::any& current, const std::any& key) const override {
        key_->validate_boxed(key);
        auto result = snapshot(current);
        if (!result.erase(std::any_cast<const K&>(key)))
            throw std::out_of_range("unknown associative key");
        validate(&result);
        return std::any(std::move(result));
    }
    std::any map_rename(const std::any& current, const std::any& old_key,
                        const std::any& new_key) const override {
        key_->validate_boxed(old_key);
        key_->validate_boxed(new_key);
        auto result = snapshot(current);
        auto found = result.find(std::any_cast<const K&>(old_key));
        if (found == result.end())
            throw std::out_of_range("unknown associative key");
        const auto& replacement = std::any_cast<const K&>(new_key);
        if (found->first != replacement) {
            if (!result.emplace(replacement, found->second).second)
                throw std::invalid_argument("duplicate associative key");
            result.erase(std::any_cast<const K&>(old_key));
        }
        validate(&result);
        return std::any(std::move(result));
    }
    void restore_value(void* p, const std::any& value) const override {
        auto& target = *static_cast<M*>(p);
        M next(std::any_cast<const M&>(value), target.get_allocator());
        target.swap(next);
    }
    void write(std::ostream& s, const void* p, const serialization::Format& f,
               const serialization::Context& c) const override {
        validate(p);
        serialization::detail::write_associative(
            s, *static_cast<const M*>(p), f, c,
            [&](const K& key, const auto& child) { key_->write(s, &key, f, child); },
            [&](const V& value, const auto& child) { mapped_->write(s, &value, f, child); });
    }
    void read(std::istream& s, void* p, const serialization::Format& f,
              const serialization::Context& c) const override {
        auto& target = *static_cast<M*>(p);
        M next(target.get_allocator());
        serialization::detail::read_associative(
            s, f, c,
            [&](const auto& child) { return std::any_cast<K>(key_->read_default(s, f, child)); },
            [&](const auto& child) { return std::any_cast<V>(mapped_->read_default(s, f, child)); },
            [&](K key, V value) { return next.emplace(std::move(key), std::move(value)).second; });
        validate(&next);
        target.swap(next);
    }
};
template <class K, class V, class C = std::less<K>, class A = std::allocator<std::pair<const K, V>>>
    requires serialization::FullySerializable<std::map<K, V, C, A>>
TypedType<std::map<K, V, C, A>> map_type(TypedType<K> key, TypedType<V> mapped) {
    return make_type<CAssociativeType<std::map<K, V, C, A>>>(std::move(key), std::move(mapped));
}
template <class K, class V, class H = std::hash<K>, class E = std::equal_to<K>,
          class A = std::allocator<std::pair<const K, V>>>
    requires serialization::FullySerializable<std::unordered_map<K, V, H, E, A>>
TypedType<std::unordered_map<K, V, H, E, A>> unordered_map_type(TypedType<K> key,
                                                                TypedType<V> mapped) {
    return make_type<CAssociativeType<std::unordered_map<K, V, H, E, A>>>(std::move(key),
                                                                          std::move(mapped));
}
template <class T> class COptionalType final : public NativeType<std::optional<T>> {
    TypedType<T> element_;
    using Value = std::optional<T>;

public:
    explicit COptionalType(TypedType<T> e) : element_(std::move(e)) {
        if (!element_)
            throw std::invalid_argument("null optional element type");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::optional;
    }
    void visit_resource_references(const void* p,
                                   const ResourceReferenceVisitor& visit) const override {
        for (std::size_t i = 0; i < element_count(p); ++i)
            element_->visit_resource_references(element_address(p, i), visit);
    }
    const CType* element_type() const noexcept override {
        return element_.get();
    }
    bool nullable() const noexcept override {
        return true;
    }
    bool equals(const CType& rhs) const noexcept override {
        auto p = dynamic_cast<const COptionalType*>(&rhs);
        return p && element_->equals(*p->element_);
    }
    std::vector<std::any> elements(const std::any& a) const override {
        using Storage = std::optional<T>;
        auto& v = std::any_cast<const Storage&>(a);
        std::vector<std::any> result;
        auto n = element_count(&v);
        result.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
            result.push_back(element_->copy_value(element_address(&v, i)));
        return result;
    }
    std::any compose(const std::vector<std::any>& values) const override {
        using Storage = std::optional<T>;
        if (values.size() > 1)
            throw std::invalid_argument("optional size mismatch");
        if (values.empty())
            return Storage{};
        auto& v = std::any_cast<const T&>(values.front());
        element_->validate(&v);
        return Storage{v};
    }
    std::size_t element_count(const void* p) const override {
        return static_cast<const Value*>(p)->has_value() ? 1 : 0;
    }
    const void* element_address(const void* p, std::size_t i) const override {
        if (i)
            throw std::out_of_range("optional index");
        return &static_cast<const Value*>(p)->value();
    }
    void* element_address(void* p, std::size_t i) const override {
        if (i)
            throw std::out_of_range("optional index");
        return &static_cast<Value*>(p)->value();
    }
    void validate(const void* p) const override {
        auto& v = *static_cast<const Value*>(p);
        if (v)
            element_->validate(&*v);
    }
    void write(std::ostream& s, const void* p, const serialization::Format& f,
               const serialization::Context& c) const override {
        auto child = c.sequence_element();
        auto& v = *static_cast<const Value*>(p);
        validate(p);
        if (v && !c.max_collection)
            throw serialization::Error("collection limit exceeded");
        serialization::detail::sequence_begin(s, f, v ? 1 : 0, c);
        if (v) {
            serialization::detail::sequence_item_begin(s, f, c, 0);
            element_->write(s, &*v, f, child);
            serialization::detail::sequence_item_end(s, f, c);
        }
        serialization::detail::sequence_end(s, f, c);
    }
    std::any read_default(std::istream& s, const serialization::Format& f,
                          const serialization::Context& c) const override {
        auto child = c.sequence_element();
        auto sequence = serialization::detail::sequence_reader(s, f, c.max_collection ? 1 : 0, c);
        Value next;
        if (sequence.next()) {
            sequence.begin_item();
            next.emplace(std::any_cast<T>(element_->read_default(s, f, child)));
            sequence.item();
        }
        sequence.finish();
        validate(&next);
        return next;
    }
    std::any read_value(std::istream& s, const void*, const serialization::Format& f,
                        const serialization::Context& c) const override {
        return read_default(s, f, c);
    }
    void restore_value(void* p, const std::any& a) const override {
        auto& next = std::any_cast<const Value&>(a);
        auto& target = *static_cast<Value*>(p);
        if constexpr (detail::SafeCopyAssignment<Value>::value)
            target = next;
        else if constexpr (std::is_nothrow_move_constructible_v<T>) {
            Value staged(next);
            target.reset();
            if (staged)
                target.emplace(std::move(*staged));
        } else
            throw std::logic_error("optional element requires safe replacement");
    }
    void assign_value(void* p, const std::any& a) const override {
        validate(&std::any_cast<const Value&>(a));
        restore_value(p, a);
    }
    void read(std::istream& s, void* p, const serialization::Format& f,
              const serialization::Context& c) const override {
        auto next = read_default(s, f, c);
        assign_value(p, next);
    }
};
template <class T> TypedType<std::optional<T>> optional_type(TypedType<T> e) {
    return make_type<COptionalType<T>>(std::move(e));
}
template <class T>
concept EnumerationStorage = std::is_enum_v<T> || (std::integral<T> && !std::same_as<T, bool>);
template <EnumerationStorage T> class CEnumeratedType final : public NativeType<T> {
    std::vector<std::pair<T, Name>> choices_;
    T default_{};
    const Name& name_of(T v) const {
        for (auto& [x, n] : choices_)
            if (x == v)
                return n;
        throw std::out_of_range("invalid enum value");
    }

public:
    explicit CEnumeratedType(std::vector<std::pair<T, Name>> values, std::optional<T> initial = {})
        : choices_(std::move(values)) {
        if (choices_.empty())
            throw std::invalid_argument("empty enumeration");
        default_ = initial.value_or(choices_.front().first);
        for (const auto& choice : choices_)
            choice.second.validate();
        for (std::size_t i = 0; i < choices_.size(); ++i)
            for (std::size_t j = 0; j < i; ++j)
                if (choices_[i].first == choices_[j].first ||
                    choices_[i].second.programmatic == choices_[j].second.programmatic ||
                    choices_[i].second.human == choices_[j].second.human)
                    throw std::invalid_argument("duplicate enum choice");
        validate(&default_);
    }
    std::any default_value() const override {
        return default_;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::enumeration;
    }
    std::vector<Name> choices() const override {
        std::vector<Name> n;
        for (auto& [v, name] : choices_)
            n.push_back(name);
        return n;
    }
    std::string enum_name(const std::any& a) const override {
        return std::string(name_of(std::any_cast<T>(a)).programmatic);
    }
    std::any enum_value(std::string_view n) const override {
        for (auto& [v, name] : choices_)
            if (name.programmatic == n)
                return v;
        throw std::out_of_range("unknown enumeration name");
    }
    bool equals(const CType& r) const noexcept override {
        auto p = dynamic_cast<const CEnumeratedType*>(&r);
        return p && p->choices_ == choices_ && p->default_ == default_;
    }
    void validate(const void* p) const override {
        (void)name_of(*static_cast<const T*>(p));
    }
    void write(std::ostream& s, const void* p, const serialization::Format& f,
               const serialization::Context& c) const override {
        if (f.human_readable || f.named_enumerations) {
            auto& n = name_of(*static_cast<const T*>(p));
            if (f.type == typeid(serialization::Binary) && c.binary_document)
                c.binary_document->write_string(s, n.programmatic, c,
                                                serialization::BinaryStringRole::enum_name);
            else
                serialization::write_dispatch(
                    static_cast<serialization::ConfiguredFormats*>(nullptr), f, s,
                    f.human_readable ? n.human : n.programmatic, c);
        } else
            NativeType<T>::write(s, p, f, c);
    }
    void read(std::istream& s, void* p, const serialization::Format& f,
              const serialization::Context& c) const override {
        if (!f.human_readable && !f.named_enumerations) {
            NativeType<T>::read(s, p, f, c);
            return;
        }
        auto n =
            f.type == typeid(serialization::Binary) && c.binary_document
                ? c.binary_document->read_string(s, c, serialization::BinaryStringRole::enum_name)
                : serialization::read_dispatch<std::string>(
                      static_cast<serialization::ConfiguredFormats*>(nullptr), f, s, c);
        for (auto& [v, name] : choices_)
            if (std::string_view(n) == (f.human_readable ? name.human : name.programmatic)) {
                *static_cast<T*>(p) = v;
                return;
            }
        throw serialization::Error("unknown enum choice");
    }
};
template <EnumerationStorage T> using CEnumType = CEnumeratedType<T>;
template <EnumerationStorage T>
TypedType<T> enum_type(std::vector<std::pair<T, Name>> values,
                       std::type_identity_t<std::optional<T>> initial = {}) {
    return make_type<CEnumeratedType<T>>(std::move(values), initial);
}
enum class PropertyPresentation { normal, non_editable, hidden };
namespace detail {
// Only authoritative runtime bridges implement this storage contract. A slot
// is identified by its published property descriptor, not its name or offset.
class RuntimePropertyAccess {
    friend class ::lo6rs::CProperty;
    virtual void* runtime_address(const CProperty&) = 0;
    virtual const void* runtime_address(const CProperty&) const = 0;

protected:
    virtual ~RuntimePropertyAccess() = default;
};
} // namespace detail
class CProperty {
    friend class CClassInfo;
    MetadataValues metadata_;
    Name name_;
    TypePtr type_;
    PropertyPresentation presentation_;
    std::function<void*(CObject&)> mutable_;
    std::function<const void*(const CObject&)> const_;
    std::function<void(CObject&, const std::any&)> setter_;
    bool runtime_ = false;
    CProperty(Name name, TypePtr type, PropertyPresentation presentation)
        : name_(std::move(name)), type_(std::move(type)), presentation_(presentation),
          runtime_(true) {
        name_.validate();
        if (!type_ || !type_->supports_owned_value() || !type_->size() || !type_->alignment() ||
            (type_->alignment() & (type_->alignment() - 1)))
            throw std::invalid_argument("unsupported runtime property type");
        if (presentation_ != PropertyPresentation::normal &&
            presentation_ != PropertyPresentation::non_editable &&
            presentation_ != PropertyPresentation::hidden)
            throw std::invalid_argument("invalid property presentation");
        type_->validate_boxed(type_->default_value());
    }

public:
    template <class C, class T>
        requires std::derived_from<C, CObject> && (!std::is_const_v<T>)
    CProperty(Name name, T C::* member, TypedType<T> type,
              PropertyPresentation presentation = PropertyPresentation::normal)
        : name_(std::move(name)), type_(std::move(type)), presentation_(presentation),
          mutable_([member](CObject& obj) -> void* {
              return std::addressof(dynamic_cast<C&>(obj).*member);
          }),
          const_([member](const CObject& obj) -> const void* {
              return std::addressof(dynamic_cast<const C&>(obj).*member);
          }) {
        name_.validate();
        if (!type_)
            throw std::invalid_argument("null type descriptor");
        if (presentation_ != PropertyPresentation::normal &&
            presentation_ != PropertyPresentation::non_editable &&
            presentation_ != PropertyPresentation::hidden)
            throw std::invalid_argument("invalid property presentation");
    }
    template <class C, class T, class Setter>
    CProperty(Name name, T C::* member, TypedType<T> type, Setter setter,
              PropertyPresentation presentation = PropertyPresentation::normal)
        : CProperty(std::move(name), member, std::move(type), presentation) {
        setter_ = [setter = std::move(setter)](CObject& obj, const std::any& value) {
            std::invoke(setter, dynamic_cast<C&>(obj), std::any_cast<const T&>(value));
        };
    }
    void assign(CObject& obj, const std::any& value) const {
        if (setter_)
            setter_(obj, value);
        else
            type_->assign_value(address(obj), value);
    }
    void restore(CObject& obj, const std::any& value) const {
        if (setter_)
            setter_(obj, value);
        else
            type_->restore_value(address(obj), value);
    }
    const MetadataValues& metadata_values() const noexcept {
        return metadata_;
    }
    const MetadataValue* find_metadata(std::string_view key) const noexcept {
        return find_metadata_value(metadata_, key);
    }
    const MetadataValue& metadata(std::string_view key) const {
        return require_metadata_value(metadata_, key);
    }
    PropertyPresentation presentation() const noexcept {
        return presentation_;
    }
    const Name& name() const noexcept {
        return name_;
    }
    const CType& type() const noexcept {
        return *type_;
    }
    bool is_runtime() const noexcept {
        return runtime_;
    }
    TypePtr type_descriptor() const noexcept {
        return type_;
    }
    void* address(CObject& obj) const {
        if (!runtime_)
            return mutable_(obj);
        auto* storage = dynamic_cast<detail::RuntimePropertyAccess*>(&obj);
        if (!storage)
            throw std::invalid_argument("object has no runtime property storage");
        return storage->runtime_address(*this);
    }
    const void* address(const CObject& obj) const {
        if (!runtime_)
            return const_(obj);
        auto* storage = dynamic_cast<const detail::RuntimePropertyAccess*>(&obj);
        if (!storage)
            throw std::invalid_argument("object has no runtime property storage");
        return storage->runtime_address(*this);
    }
    // Relative to the complete live object, including inherited properties.
    std::size_t offset(const CObject& obj) const {
        if (runtime_)
            throw std::logic_error("runtime property has no native member offset");
        return reinterpret_cast<std::uintptr_t>(address(obj)) -
               reinterpret_cast<std::uintptr_t>(dynamic_cast<const void*>(&obj));
    }
    void reset(CObject& obj) const {
        assign(obj, type_->default_value());
    }
    template <class T> const T& get(const CObject& obj) const {
        if (type_->native_type() != typeid(T))
            throw std::invalid_argument("property native type mismatch");
        return *static_cast<const T*>(address(obj));
    }
    template <class T> void set(CObject& obj, const T& value) const {
        if (type_->native_type() != typeid(T))
            throw std::invalid_argument("property native type mismatch");
        assign(obj, std::any(value));
    }
};
enum class Passing { value, mutable_reference, const_reference };

// Policy for a generated virtual override. Unknown-class behavior is supplied
// separately by the method row's explicit fallback body.
enum class RuntimeOverride { required, fallback_allowed };
namespace detail {
// Token-pasted identifiers give a useful diagnostic for invalid policy tokens,
// including C++ keywords such as true/false on compilers with short macro traces.
inline constexpr auto RuntimeOverride_required = RuntimeOverride::required;
inline constexpr auto RuntimeOverride_fallback_allowed = RuntimeOverride::fallback_allowed;
} // namespace detail

struct ObjectRef {
    const CObject* object{};
    bool read_only{};
};
struct Parameter {
    TypePtr type;
    Passing passing;
    memory::String internal_name;
    std::optional<std::any> default_value;
};
template <class T> struct NamedParameter {
    TypedType<T> type;
    memory::String internal_name;
    std::optional<std::any> default_value;
};
template <class T> NamedParameter<T> parameter(std::string_view name, TypedType<T> type) {
    return {std::move(type), memory::String(name), std::nullopt};
}
template <class T>
NamedParameter<T> parameter(std::string_view name, TypedType<T> type,
                            std::type_identity_t<T> initial) {
    return {std::move(type), memory::String(name), std::any(std::move(initial))};
}
namespace detail {
template <class T>
constexpr Passing passing =
    std::is_lvalue_reference_v<T>
        ? (std::is_const_v<std::remove_reference_t<T>> ? Passing::const_reference
                                                       : Passing::mutable_reference)
        : Passing::value;
template <class T> using storage_t = std::remove_cvref_t<T>;
template <class A> class ArgumentHolder {
    using T = storage_t<A>;
    std::conditional_t<std::is_abstract_v<T>, std::nullptr_t, std::optional<T>> own_{};
    const T* ptr_{};
    T* mutable_ptr_{};

public:
    ArgumentHolder(const std::any& a, const CType& type) {
        static_assert(!std::is_rvalue_reference_v<A>, "rvalue reference methods are not supported");
        if constexpr (passing<A> == Passing::mutable_reference) {
            if (auto p = std::any_cast<std::reference_wrapper<T>>(&a))
                mutable_ptr_ = &p->get();
            else if constexpr (std::derived_from<T, CObject>) {
                auto r = std::any_cast<ObjectRef>(&a);
                if (!r || r->read_only || !r->object)
                    throw std::invalid_argument("mutable object reference required");
                auto p = dynamic_cast<const T*>(r->object);
                if (!p)
                    throw std::invalid_argument("incompatible object reference");
                mutable_ptr_ = const_cast<T*>(p);
            } else
                throw std::invalid_argument("mutable argument requires a native reference");
            ptr_ = mutable_ptr_;
        } else {
            if (auto p = std::any_cast<T>(&a))
                ptr_ = p;
            else if (auto p = std::any_cast<std::reference_wrapper<T>>(&a))
                ptr_ = &p->get();
            else if (auto p = std::any_cast<std::reference_wrapper<const T>>(&a))
                ptr_ = &p->get();
            else if constexpr (passing<A> == Passing::const_reference &&
                               std::derived_from<T, CObject>) {
                auto r = std::any_cast<ObjectRef>(&a);
                if (!r || !r->object)
                    throw std::invalid_argument("object reference required");
                ptr_ = dynamic_cast<const T*>(r->object);
                if (!ptr_)
                    throw std::invalid_argument("incompatible object reference");
            } else if constexpr (std::is_pointer_v<T> &&
                                 std::derived_from<std::remove_cv_t<std::remove_pointer_t<T>>,
                                                   CObject>) {
                if (auto r = std::any_cast<ObjectRef>(&a)) {
                    if (r->read_only && !std::is_const_v<std::remove_pointer_t<T>>)
                        throw std::invalid_argument("const object argument");
                    auto p = dynamic_cast<T>(const_cast<CObject*>(r->object));
                    if (r->object && !p)
                        throw std::invalid_argument("incompatible object argument");
                    own_.emplace(p);
                } else
                    throw std::invalid_argument("argument native type mismatch");
            } else
                throw std::invalid_argument("argument native type mismatch");
        }
        if constexpr (!(std::is_lvalue_reference_v<A> && std::derived_from<T, CObject>))
            type.validate(ptr_ ? ptr_ : &*own_);
    }
    decltype(auto) get() {
        if constexpr (passing<A> == Passing::mutable_reference)
            return *mutable_ptr_;
        else if constexpr (passing<A> == Passing::const_reference) {
            if constexpr (std::is_abstract_v<T>)
                return static_cast<const T&>(*ptr_);
            else
                return static_cast<const T&>(ptr_ ? *ptr_ : *own_);
        } else
            return T(ptr_ ? *ptr_ : *own_);
    }
};
} // namespace detail
class CMethod {
    friend class CClassInfo;
    bool runtime_extensible_ = false;
    bool runtime_implementation_required_ = false;
    Name name_;
    TypePtr result_;
    Passing result_passing_;
    std::vector<Parameter> params_;
    bool const_;
    std::function<std::any(const CObject&, std::span<const std::any>,
                           const std::vector<Parameter>&)>
        invoke_;
    template <class C, class R, bool Const, class... A, class Fn, std::size_t... I>
    static std::any call(Fn fn, const CObject& obj, std::span<const std::any> args,
                         const TypePtr& result, const std::vector<Parameter>& params,
                         std::index_sequence<I...>) {
        using Receiver = std::conditional_t<Const, const C, C>;
        auto& receiver = dynamic_cast<const C&>(obj);
        (void)args;
        (void)params;
        auto holders = std::tuple<detail::ArgumentHolder<A>...>{detail::ArgumentHolder<A>(
            I < args.size() ? args[I] : *params[I].default_value, *params[I].type)...};
        auto run = [&](auto&... h) -> decltype(auto) {
            if constexpr (Const)
                return std::invoke(fn, static_cast<Receiver&>(receiver), h.get()...);
            else
                return std::invoke(fn, const_cast<Receiver&>(receiver), h.get()...);
        };
        if constexpr (std::is_void_v<R>) {
            std::apply(run, holders);
            return {};
        } else if constexpr (std::is_lvalue_reference_v<R>) {
            auto& r = std::apply(run, holders);
            if constexpr (!std::derived_from<detail::storage_t<R>, CObject>)
                result->validate(&r);
            return std::ref(r);
        } else {
            static_assert(!std::is_rvalue_reference_v<R>);
            auto r = std::apply(run, holders);
            result->validate(&r);
            return std::any(std::move(r));
        }
    }
    template <class C, class R, bool Const, class... A, class Fn>
    static CMethod build_parameters(Name n, Fn fn, TypedType<detail::storage_t<R>> r,
                                    std::vector<Parameter> params) {
        static_assert(std::derived_from<C, CObject>);
        if (!r)
            throw std::invalid_argument("null method return type descriptor");
        bool optional = false;
        for (std::size_t i = 0; i < params.size(); ++i) {
            auto& p = params[i];
            if (!p.type || p.internal_name.empty())
                throw std::invalid_argument("invalid method parameter");
            for (std::size_t j = 0; j < i; ++j)
                if (params[j].internal_name == p.internal_name)
                    throw std::invalid_argument("duplicate parameter name");
            if (p.default_value) {
                if (p.passing == Passing::mutable_reference)
                    throw std::invalid_argument("default cannot supply a mutable reference");
                p.type->validate_boxed(*p.default_value);
                // Keep allocator-aware defaults in descriptor-controlled storage.
                p.default_value = p.type->copy_boxed(*p.default_value);
                optional = true;
            } else if (optional)
                throw std::invalid_argument("required parameter after optional parameter");
        }
        auto invoke = [fn, r](const CObject& obj, std::span<const std::any> args,
                              const std::vector<Parameter>& params) {
            return call<C, R, Const, A...>(fn, obj, args, r, params,
                                           std::index_sequence_for<A...>{});
        };
        return {std::move(n),      std::move(r), detail::passing<R>,
                std::move(params), Const,        std::move(invoke)};
    }
    template <class C, class R, bool Const, class... A, class Fn>
    static CMethod build(Name n, Fn fn, TypedType<detail::storage_t<R>> r,
                         TypedType<detail::storage_t<A>>... a) {
        std::size_t i = 0;
        std::vector<Parameter> params{
            {a, detail::passing<A>, memory::String("arg" + std::to_string(i++)), std::nullopt}...};
        (void)i;
        return build_parameters<C, R, Const, A...>(std::move(n), fn, std::move(r),
                                                   std::move(params));
    }
    template <class C, class R, bool Const, class... A, class Fn>
    static CMethod build_named(Name n, Fn fn, TypedType<detail::storage_t<R>> r,
                               NamedParameter<detail::storage_t<A>>... a) {
        std::vector<Parameter> params{{std::move(a.type), detail::passing<A>,
                                       std::move(a.internal_name), std::move(a.default_value)}...};
        return build_parameters<C, R, Const, A...>(std::move(n), fn, std::move(r),
                                                   std::move(params));
    }
    std::any invoke_defaults(const CObject& obj, const std::vector<std::any>& args) const {
        if (args.size() < required_parameters() || args.size() > params_.size())
            throw std::invalid_argument("wrong method argument count");
        return invoke_(obj, args, params_);
    }
    CMethod(Name n, TypePtr r, Passing rp, std::vector<Parameter> p, bool c, decltype(invoke_) fn)
        : name_(std::move(n)), result_(std::move(r)), result_passing_(rp), params_(std::move(p)),
          const_(c), invoke_(std::move(fn)) {
        name_.validate();
    }

public:
    template <class C, class R, class... A>
    static CMethod create(Name n, R (C::*fn)(A...),
                          std::type_identity_t<TypedType<detail::storage_t<R>>> r,
                          std::type_identity_t<TypedType<detail::storage_t<A>>>... a) {
        return build<C, R, false, A...>(std::move(n), fn, std::move(r), std::move(a)...);
    }
    template <class C, class R, class... A>
    static CMethod create(Name n, R (C::*fn)(A...) const,
                          std::type_identity_t<TypedType<detail::storage_t<R>>> r,
                          std::type_identity_t<TypedType<detail::storage_t<A>>>... a) {
        return build<C, R, true, A...>(std::move(n), fn, std::move(r), std::move(a)...);
    }
    template <class C, class R, class... A>
        requires(sizeof...(A) > 0)
    static CMethod create(Name n, R (C::*fn)(A...),
                          std::type_identity_t<TypedType<detail::storage_t<R>>> r,
                          std::type_identity_t<NamedParameter<detail::storage_t<A>>>... a) {
        return build_named<C, R, false, A...>(std::move(n), fn, std::move(r), std::move(a)...);
    }
    template <class C, class R, class... A>
        requires(sizeof...(A) > 0)
    static CMethod create(Name n, R (C::*fn)(A...) const,
                          std::type_identity_t<TypedType<detail::storage_t<R>>> r,
                          std::type_identity_t<NamedParameter<detail::storage_t<A>>>... a) {
        return build_named<C, R, true, A...>(std::move(n), fn, std::move(r), std::move(a)...);
    }
    const Name& name() const noexcept {
        return name_;
    }
    const CType& return_type() const noexcept {
        return *result_;
    }
    Passing return_passing() const noexcept {
        return result_passing_;
    }
    const auto& parameters() const noexcept {
        return params_;
    }
    bool is_const() const noexcept {
        return const_;
    }
    bool is_runtime_extensible() const noexcept {
        return runtime_extensible_;
    }
    bool requires_runtime_implementation() const noexcept {
        return runtime_implementation_required_;
    }
    std::size_t required_parameters() const noexcept {
        std::size_t n = 0;
        for (auto& p : params_)
            if (!p.default_value)
                ++n;
        return n;
    }
    std::any invoke(CObject& obj, const std::vector<std::any>& args) const {
        return invoke_defaults(obj, args);
    }
    std::any invoke(const CObject& obj, const std::vector<std::any>& args) const {
        if (!const_)
            throw std::invalid_argument("nonconst method on const receiver");
        return invoke_defaults(obj, args);
    }
};
namespace detail {
using UnknownMaker = std::unique_ptr<CObject> (*)();
// Ordinary native definitions promise automatically generated bridges. An
// exceptional native class must explicitly supply a compatible factory, or
// declare that it is not a polymorphic deserialization target.
enum class NativeBridgeContract { automatic, custom, disabled };
inline auto& unknown_factories() {
    static memory::Vector<std::pair<ClassAccessor, UnknownMaker>> v;
    return v;
}
} // namespace detail
struct CSerializedField {
    std::string property, human;
    TypePtr type;
    std::function<void(std::ostream&, const CObject&, const serialization::Format&,
                       const serialization::Context&)>
        custom_write;
    std::function<std::function<void()>(std::istream&, CObject&, const serialization::Format&,
                                        const serialization::Context&)>
        custom_stage;
    CSerializedField(std::string p, std::string h) : property(std::move(p)), human(std::move(h)) {}
    template <class C, class T, class Get, class Set>
        requires std::derived_from<C, CObject> && std::default_initializable<T> &&
                 std::copy_constructible<T>
    static CSerializedField adapt(std::string human, TypedType<T> type, Get getter, Set setter) {
        static_assert(serialization::FullySerializable<T>,
                      "compatibility field must support all configured formats");
        static_assert(std::is_invocable_r_v<T, Get, const C&> && std::is_invocable_v<Set, C&, T>,
                      "invalid compatibility accessor");
        if (!type)
            throw std::invalid_argument("null compatibility field type");
        CSerializedField field{"", std::move(human)};
        field.type = type;
        field.custom_write = [type, getter](std::ostream& s, const CObject& o,
                                            const serialization::Format& f,
                                            const serialization::Context& c) {
            T v = std::invoke(getter, dynamic_cast<const C&>(o));
            type->write(s, &v, f, c);
        };
        field.custom_stage = [type,
                              setter](std::istream& s, CObject& o, const serialization::Format& f,
                                      const serialization::Context& c) -> std::function<void()> {
            T v{};
            type->read(s, &v, f, c);
            auto* target = &dynamic_cast<C&>(o);
            return [setter, target, v = std::move(v)] { std::invoke(setter, *target, v); };
        };
        return field;
    }
};
struct CCompatibilityProfile {
    Name name;
    std::vector<CSerializedField> fields;
    std::optional<Name> serialized_class_name;
};
using RuntimeClassFactory = std::function<std::unique_ptr<CObject>(const CClassInfo&)>;

namespace detail {
inline void register_class(CClassInfo&, bool internal = false);
}
class CClassInfo : public memory::Allocated {
    friend void detail::register_class(CClassInfo&, bool);
    friend const CClassInfo& register_runtime_class(std::unique_ptr<CClassInfo>,
                                                    RuntimeClassFactory);
    MetadataValues metadata_;
    bool metadata_sealed_ = false;
    bool recovery_only_ = false;
    void validate_property_metadata(bool require_keys) {
        for (auto& property : properties_)
            validate_metadata(property.metadata_, MetadataTarget::property,
                              std::string(name_.programmatic) +
                                  "::" + std::string(property.name().programmatic),
                              require_keys);
    }
    void require_unpublished() const {
        if (metadata_sealed_)
            throw std::logic_error("class definition already published");
    }
    Name name_;
    const CClassInfo* parent_;
    memory::Vector<CProperty> properties_;
    memory::Vector<CCompatibilityProfile> profiles_;
    memory::Vector<CMethod> methods_;
    std::function<std::unique_ptr<CObject>()> factory_;
    detail::UnknownMaker generated_unknown_ = nullptr;
    RuntimeClassFactory generated_runtime_;
    virtual void validate_runtime_instance(CObject&) const {}
    virtual void validate_runtime_definition() const {}

protected:
    template <class T>
    void add_runtime_property(Name name, TypedType<T> type,
                              PropertyPresentation presentation = PropertyPresentation::normal) {
        require_unpublished();
        static_assert(
            serialization::FullySerializable<T>,
            "serializable property must implement both directions of every configured format");
        static_assert(std::is_copy_constructible_v<T> &&
                          ((std::is_copy_assignable_v<T> && std::is_move_assignable_v<T>) ||
                           detail::IsStructuredCollection<T>::value),
                      "serializable property must support copy snapshots and assignment");
        if constexpr (detail::IsStructuredCollection<T>::value &&
                      !detail::SafeCopyAssignment<T>::value) {
            if (!type || (type->kind() != TypeKind::array && type->kind() != TypeKind::optional))
                throw std::invalid_argument(
                    "nonassignable collection requires compositional descriptor");
        }
        for (auto p : properties())
            if (p->name().programmatic == name.programmatic || p->name().human == name.human)
                throw std::invalid_argument("duplicate property name");
        properties_.push_back(CProperty(std::move(name), std::move(type), presentation));
    }

public:
    CClassInfo(Name name, const CClassInfo* parent) : name_(std::move(name)), parent_(parent) {
        name_.validate();
    }
    virtual ~CClassInfo() = default;
    bool is_published() const noexcept {
        return metadata_sealed_;
    }
    const MetadataValues& metadata_values() const noexcept {
        return metadata_;
    }
    const MetadataValue* find_metadata(std::string_view key) const noexcept {
        return find_metadata_value(metadata_, key);
    }
    const MetadataValue& metadata(std::string_view key) const {
        return require_metadata_value(metadata_, key);
    }
    void add_metadata(std::string_view key, std::any value) {
        require_unpublished();
        append_metadata(metadata_, key, std::move(value), name_.programmatic);
    }
    void add_property_metadata(std::string_view property, std::string_view key, std::any value) {
        require_unpublished();
        for (auto& p : properties_) {
            if (p.name().programmatic == property) {
                append_metadata(p.metadata_, key, std::move(value),
                                std::string(name_.programmatic) + "::" + std::string(property));
                return;
            }
        }
        throw std::invalid_argument(std::string(name_.programmatic) + "::" + std::string(property) +
                                    " metadata: no declared property");
    }
    const Name& name() const noexcept {
        return name_;
    }
    template <class C> void set_factory() {
        if constexpr (std::derived_from<C, CObject> && std::default_initializable<C> &&
                      !std::is_abstract_v<C>)
            factory_ = []() -> std::unique_ptr<CObject> { return std::make_unique<C>(); };
    }
    void set_generated_bridges(detail::UnknownMaker unknown, RuntimeClassFactory runtime) {
        require_unpublished();
        generated_unknown_ = unknown;
        generated_runtime_ = std::move(runtime);
    }
    detail::UnknownMaker generated_unknown_factory() const noexcept {
        return generated_unknown_;
    }
    const RuntimeClassFactory& generated_runtime_factory() const noexcept {
        return generated_runtime_;
    }
    void mark_recovery_only() {
        require_unpublished();
        recovery_only_ = true;
    }
    bool recovery_only() const noexcept {
        return recovery_only_;
    }
    bool constructible() const noexcept {
        return bool(factory_) && !recovery_only_;
    }
    std::unique_ptr<CObject> create() const {
        if (!constructible())
            throw std::logic_error("class has no public default factory");
        return factory_();
    }
    // Independent reconstruction factories must satisfy the same descriptor
    // and runtime bridge contract as registered runtime factories.
    void validate_factory_result(CObject& object) const {
        if (&object.class_info() != this)
            throw std::logic_error("factory returned an incompatible object");
        validate_runtime_instance(object);
    }
    const CClassInfo* parent() const noexcept {
        return parent_;
    }
    bool is_a(const CClassInfo& other) const noexcept {
        for (auto p = this; p; p = p->parent_)
            if (p == &other)
                return true;
        return false;
    }
    const memory::Vector<CProperty>& own_properties() const noexcept {
        return properties_;
    }
    std::vector<const CProperty*> properties() const {
        auto v = parent_ ? parent_->properties() : std::vector<const CProperty*>{};
        for (auto& p : properties_)
            v.push_back(&p);
        return v;
    }
    const CProperty& property(std::string_view name) const {
        for (auto p : properties())
            if (p->name().programmatic == name)
                return *p;
        throw std::out_of_range("unknown property: " + std::string(name));
    }
    const auto& own_methods() const noexcept {
        return methods_;
    }
    std::vector<const CMethod*> methods() const {
        auto v = parent_ ? parent_->methods() : std::vector<const CMethod*>{};
        for (auto& m : methods_) {
            auto it = std::find_if(v.begin(), v.end(), [&](auto p) {
                return p->name().programmatic == m.name().programmatic;
            });
            if (it != v.end())
                *it = &m;
            else
                v.push_back(&m);
        }
        return v;
    }
    const CMethod& method(std::string_view n) const {
        for (auto p : methods())
            if (p->name().programmatic == n)
                return *p;
        throw std::out_of_range("unknown method");
    }
    // Method descriptor addresses are stable once published; runtime bindings
    // refer to these exact descriptors rather than duplicating their signatures.
    void mark_runtime_extensible(std::string_view name, RuntimeOverride policy) {
        require_unpublished();
        if (policy != RuntimeOverride::required && policy != RuntimeOverride::fallback_allowed)
            throw std::invalid_argument("invalid RuntimeOverride policy");
        for (auto& m : methods_) {
            if (m.name().programmatic != name)
                continue;
            if (m.return_passing() != Passing::value)
                throw std::invalid_argument("runtime methods require value results");
            for (const auto& p : m.parameters())
                if (p.passing != Passing::value || p.type->kind() == TypeKind::void_type)
                    throw std::invalid_argument("runtime methods require value parameters");
            m.runtime_extensible_ = true;
            m.runtime_implementation_required_ = policy == RuntimeOverride::required;
            return;
        }
        throw std::out_of_range("no own method to mark runtime extensible");
    }
    // Preserve the original direct-registration API for existing consumers.
    void mark_runtime_extensible(std::string_view name, bool required = false) {
        mark_runtime_extensible(name, required ? RuntimeOverride::required
                                               : RuntimeOverride::fallback_allowed);
    }
    template <class Fn, class... D> void add_method(Name n, Fn fn, D... d) {
        require_unpublished();
        for (auto& m : methods_)
            if (m.name().programmatic == n.programmatic)
                throw std::invalid_argument("duplicate method name");
        methods_.push_back(CMethod::create(std::move(n), fn, std::move(d)...));
    }
    const auto& profiles() const noexcept {
        return profiles_;
    }
    const CCompatibilityProfile& profile(std::string_view name) const {
        for (auto& p : profiles_)
            if (p.name.programmatic == name)
                return p;
        throw std::out_of_range("unknown compatibility profile");
    }
    void add_profile(Name name, std::vector<CSerializedField> fields,
                     std::optional<Name> serialized_class_name = {}) {
        name.validate();
        if (serialized_class_name)
            serialized_class_name->validate();
        for (auto& p : profiles_)
            if (p.name.programmatic == name.programmatic)
                throw std::invalid_argument("duplicate profile");
        for (std::size_t i = 0; i < fields.size(); ++i) {
            auto& f = fields[i];
            bool found = false;
            for (auto& p : properties_)
                if (p.name().programmatic == std::string_view(f.property))
                    found = true;
            if ((!found && !(f.custom_write && f.custom_stage && f.type)) || f.human.empty())
                throw std::invalid_argument("invalid profile field");
            for (std::size_t j = 0; j < i; ++j)
                if (fields[j].human == f.human ||
                    (!f.property.empty() && fields[j].property == f.property))
                    throw std::invalid_argument("duplicate profile field");
        }
        profiles_.push_back({std::move(name), std::move(fields), std::move(serialized_class_name)});
    }
    template <class C, class T>
    void add_property(Name n, T C::* member, TypedType<T> type,
                      PropertyPresentation presentation = PropertyPresentation::normal) {
        require_unpublished();
        static_assert(
            serialization::FullySerializable<T>,
            "serializable property must implement both directions of every configured format");
        static_assert(std::is_copy_constructible_v<T> &&
                          ((std::is_copy_assignable_v<T> && std::is_move_assignable_v<T>) ||
                           detail::IsStructuredCollection<T>::value),
                      "serializable property must support copy snapshots and assignment");
        if constexpr (detail::IsStructuredCollection<T>::value &&
                      !detail::SafeCopyAssignment<T>::value) {
            if (!type || (type->kind() != TypeKind::array && type->kind() != TypeKind::optional))
                throw std::invalid_argument(
                    "nonassignable collection requires compositional descriptor");
        }
        for (auto p : properties())
            if (p->name().programmatic == n.programmatic || p->name().human == n.human)
                throw std::invalid_argument("duplicate property name");
        properties_.emplace_back(std::move(n), member, std::move(type), presentation);
    }
    template <class C, class T, class Setter>
    void add_managed_property(Name n, T C::* member, TypedType<T> type, Setter setter,
                              PropertyPresentation presentation = PropertyPresentation::normal) {
        require_unpublished();
        static_assert(
            serialization::FullySerializable<T>,
            "serializable property must implement both directions of every configured format");
        static_assert(std::is_copy_constructible_v<T> && std::is_invocable_v<Setter, C&, const T&>,
                      "managed property requires copy snapshots and a typed setter");
        for (auto p : properties())
            if (p->name().programmatic == n.programmatic || p->name().human == n.human)
                throw std::invalid_argument("duplicate property name");
        properties_.emplace_back(std::move(n), member, std::move(type), std::move(setter),
                                 presentation);
    }
};
namespace detail {
inline memory::Vector<const CClassInfo*>& registry() {
    static memory::Vector<const CClassInfo*> value;
    return value;
}
inline void register_class(CClassInfo& info, bool internal) {
    for (auto p : registry()) {
        if (p == &info)
            return;
        if (p->name().programmatic == info.name().programmatic ||
            p->name().human == info.name().human)
            throw std::invalid_argument("duplicate class name");
    }
    // Even internal-only reflection requires an explicit provider. Internal
    // machinery has no application-defined metadata obligations.
    (void)metadata_schema();
    validate_metadata(info.metadata_, MetadataTarget::class_definition, info.name().programmatic,
                      !internal);
    info.validate_property_metadata(!internal);
    info.validate_runtime_definition();
    registry().push_back(&info);
    info.metadata_sealed_ = true;
}
inline void register_native_class(CClassInfo& info, bool internal = false) {
    try {
        register_class(info, internal);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "LO6RS class registration '%s': %s\n",
                     info.name().programmatic.c_str(), e.what());
        throw;
    }
}
} // namespace detail
// Transfer ownership of a fully built descriptor to the permanent class registry.
// Native bridge code is responsible for implementing its declared C++ base.
// Registration is append-only and, like other registry operations, single-threaded.
inline const CClassInfo& register_runtime_class(std::unique_ptr<CClassInfo> info,
                                                RuntimeClassFactory factory) {
    if (!info || !factory)
        throw std::invalid_argument("runtime class requires a descriptor and factory");
    auto& registry = detail::registry();
    if (!info->parent() || info->parent()->recovery_only() ||
        std::find(registry.begin(), registry.end(), info->parent()) == registry.end())
        throw std::invalid_argument("runtime class requires a registered parent");
    auto* descriptor = info.get();
    info->factory_ = [descriptor, factory = std::move(factory)] {
        auto object = factory(*descriptor);
        if (!object || &object->class_info() != descriptor)
            throw std::logic_error("runtime factory returned an incompatible object");
        descriptor->validate_runtime_instance(*object);
        return object;
    };
    // Acquire ownership before publishing the non-owning registry pointer.
    // On duplicate names or allocation failure, leave the registry unchanged.
    static memory::Vector<std::unique_ptr<const CClassInfo>> owned;
    owned.push_back(std::move(info));
    try {
        detail::register_class(*descriptor);
    } catch (...) {
        owned.pop_back();
        throw;
    }
    return *descriptor;
}

inline void CObject::set_dynamic_properties(DynamicPropertyBag next) {
    if (!next.empty() && !dynamic_property_schema())
        throw std::logic_error("dynamic property mode disabled");
    for (const auto& entry : next.entries()) {
        for (auto p : class_info().properties())
            if (p->name().programmatic == entry.key || p->name().human == entry.key)
                throw std::invalid_argument("dynamic property collides with declared property");
        for (const auto& field : generic_properties())
            if (field.key == entry.key)
                throw std::invalid_argument("dynamic property collides with recovered property");
        entry.value.type().validate(entry.value.address());
    }
    auto staged = next.empty() ? nullptr : std::make_unique<DynamicPropertyBag>(std::move(next));
    replace_dynamic_data(std::move(staged));
}

inline void visit_owned_resource_references(const CObject& obj,
                                            const ResourceReferenceVisitor& visit) {
    for (auto p : obj.class_info().properties())
        p->type().visit_resource_references(p->address(obj), visit);
    for (const auto& entry : obj.dynamic_properties())
        entry.value.type().visit_resource_references(entry.value.address(), visit);
}
namespace detail {
inline std::unique_ptr<CObject> make_unknown(const CClassInfo& base);
}
inline const memory::Vector<const CClassInfo*>& class_registry() {
    return detail::registry();
}
inline const CClassInfo& CObject::static_class_info() {
    static const auto info = [] {
        auto p = std::make_unique<CClassInfo>(Name{"lo6rs::CObject", "Object"}, nullptr);
        detail::register_native_class(*p, true);
        return p;
    }();
    return *info;
}
} // namespace lo6rs

#define LO6RS_DETAIL_JOIN2(a, b) a##b
#define LO6RS_DETAIL_JOIN(a, b) LO6RS_DETAIL_JOIN2(a, b)
#define LO6RS_DECLARE_CLASS(CLASS, PARENT) LO6RS_DETAIL_DECLARE_CLASS(CLASS, PARENT, automatic)
#define LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES(CLASS, PARENT)                                          \
    LO6RS_DETAIL_DECLARE_CLASS(CLASS, PARENT, custom)
#define LO6RS_DECLARE_CLASS_NO_BRIDGES(CLASS, PARENT)                                              \
    LO6RS_DETAIL_DECLARE_CLASS(CLASS, PARENT, disabled)
#define LO6RS_DETAIL_DECLARE_CLASS(CLASS, PARENT, CONTRACT)                                        \
public:                                                                                            \
    using lo6rs_self = CLASS;                                                                      \
    using lo6rs_parent = PARENT;                                                                   \
    static constexpr auto lo6rs_bridge_contract = ::lo6rs::detail::NativeBridgeContract::CONTRACT; \
    static const ::lo6rs::CClassInfo& static_class_info();                                         \
    static std::unique_ptr<::lo6rs::CObject> lo6rs_make_custom_unknown();                          \
    static std::unique_ptr<::lo6rs::CObject> lo6rs_make_unknown() {                                \
        return ::lo6rs::detail::make_unknown(static_class_info());                                 \
    }                                                                                              \
    const ::lo6rs::CClassInfo& class_info() const override {                                       \
        return static_class_info();                                                                \
    }
#define LO6RS_BEGIN_CLASS(CLASS, HUMAN) LO6RS_BEGIN_CLASS_NAMED(CLASS, #CLASS, HUMAN)
#define LO6RS_BEGIN_CLASS_NAMED(CLASS, PROGRAMMATIC, HUMAN)                                        \
    namespace {                                                                                    \
    [[maybe_unused]] const auto* const LO6RS_DETAIL_JOIN(lo6rs_registrar_,                         \
                                                         __LINE__) = &CLASS::static_class_info();  \
    }                                                                                              \
    const ::lo6rs::CClassInfo& CLASS::static_class_info() {                                        \
        static const auto info = [] { \
            auto builder=std::make_unique<::lo6rs::CClassInfo>(::lo6rs::Name{PROGRAMMATIC,HUMAN}, &lo6rs_parent::static_class_info());
#define LO6RS_PRESENTED_PROPERTY(MEMBER, HUMAN, PRESENTATION, ...)                                 \
    builder->add_property(::lo6rs::Name{#MEMBER, HUMAN}, &lo6rs_self::MEMBER, (__VA_ARGS__),       \
                          (PRESENTATION))
#define LO6RS_PROPERTY(MEMBER, HUMAN, ...)                                                         \
    builder->add_property(::lo6rs::Name{#MEMBER, HUMAN}, &lo6rs_self::MEMBER, (__VA_ARGS__))
#define LO6RS_METHOD(MEMBER, HUMAN, ...)                                                           \
    builder->add_method(::lo6rs::Name{#MEMBER, HUMAN}, &lo6rs_self::MEMBER, __VA_ARGS__)
#define LO6RS_METHOD_NAMED(PROGRAMMATIC, HUMAN, POINTER, ...)                                      \
    builder->add_method(::lo6rs::Name{PROGRAMMATIC, HUMAN}, (POINTER), __VA_ARGS__)
#define LO6RS_PROFILE(PROGRAMMATIC, HUMAN, ...)                                                    \
    builder->add_profile(::lo6rs::Name{PROGRAMMATIC, HUMAN}, __VA_ARGS__)
#define LO6RS_PROFILE_NAMED(PROGRAMMATIC, HUMAN, CLASS_PROGRAMMATIC, CLASS_HUMAN, ...)             \
    builder->add_profile(::lo6rs::Name{PROGRAMMATIC, HUMAN}, __VA_ARGS__,                          \
                         ::lo6rs::Name{CLASS_PROGRAMMATIC, CLASS_HUMAN})
#define LO6RS_CLASS_METADATA(KEY, ...) builder->add_metadata((KEY), (__VA_ARGS__))
#define LO6RS_PROPERTY_METADATA(MEMBER, KEY, ...)                                                  \
    builder->add_property_metadata(#MEMBER, (KEY), (__VA_ARGS__))
// Detect a nonempty scoped X-macro list without requiring an empty default
// definition (which would otherwise conflict with the consumer's #define).
#define LO6RS_DETAIL_METHOD_PROBE(...) , 1
#define LO6RS_DETAIL_METHOD_PRESENT_I(_0, _1, ...) _1
#define LO6RS_DETAIL_METHOD_PRESENT(...) LO6RS_DETAIL_METHOD_PRESENT_I(__VA_ARGS__, 0)
#define LO6RS_DETAIL_HAS_METHODS                                                                   \
    LO6RS_DETAIL_METHOD_PRESENT(DEFINE_EACH_METHOD_FOR_LO6RS(LO6RS_DETAIL_METHOD_PROBE))
#define LO6RS_DETAIL_UNPAREN(...) __VA_ARGS__
#define LO6RS_DETAIL_REGISTER_METHOD(POLICY, RESULT, METHOD, KEY, PARAMS, QUAL, ARGS, HUMAN,       \
                                     FALLBACK, ...)                                                \
    static_assert(::lo6rs::detail::GeneratedSignature<RESULT(lo6rs_self::*) PARAMS QUAL>::value,   \
                  "generated methods require non-noexcept const or nonconst value signatures");    \
    builder->add_method(::lo6rs::Name{KEY, HUMAN},                                                 \
                        static_cast<RESULT(lo6rs_self::*) PARAMS QUAL>(&lo6rs_self::METHOD),       \
                        __VA_ARGS__);                                                              \
    builder->mark_runtime_extensible(                                                              \
        KEY, ::lo6rs::detail::LO6RS_DETAIL_JOIN(RuntimeOverride_, POLICY));
#define LO6RS_DETAIL_UNKNOWN_METHOD(POLICY, RESULT, METHOD, KEY, PARAMS, QUAL, ARGS, HUMAN,        \
                                    FALLBACK, ...)                                                 \
    RESULT METHOD PARAMS QUAL override FALLBACK
// Select the runtime implementation at preprocessing time. The outer JOIN
// expands aliases before pasting the policy token onto the implementation.
#define LO6RS_DETAIL_RUNTIME_METHOD(POLICY, ...)                                                   \
    LO6RS_DETAIL_JOIN(LO6RS_DETAIL_RUNTIME_METHOD_, POLICY)(__VA_ARGS__)
#define LO6RS_DETAIL_RUNTIME_INVOKE(RESULT, KEY, ARGS)                                             \
    return ::lo6rs::detail::invoke_generated<RESULT>(::lo6rs::ObjectView(*this), KEY,              \
                                                     {LO6RS_DETAIL_UNPAREN ARGS});
#define LO6RS_DETAIL_RUNTIME_METHOD_required(RESULT, METHOD, KEY, PARAMS, QUAL, ARGS, HUMAN,       \
                                             FALLBACK, ...)                                        \
    RESULT METHOD PARAMS QUAL override {                                                           \
        LO6RS_DETAIL_RUNTIME_INVOKE(RESULT, KEY, ARGS)                                             \
    }
#define LO6RS_DETAIL_RUNTIME_METHOD_fallback_allowed(RESULT, METHOD, KEY, PARAMS, QUAL, ARGS,      \
                                                     HUMAN, FALLBACK, ...)                         \
    RESULT METHOD PARAMS QUAL override {                                                           \
        if (::lo6rs::detail::has_generated_implementation(*this, KEY)) {                           \
            LO6RS_DETAIL_RUNTIME_INVOKE(RESULT, KEY, ARGS)                                         \
        }                                                                                          \
        FALLBACK                                                                                   \
    }
// Place this declaration at global namespace scope in the native class's
// header when descendants in other translation units need its method contract.
// LIST is expanded here, so it can be undefined immediately afterward.
#define LO6RS_DECLARE_INHERITABLE_METHODS(CLASS, LIST)                                             \
    template <> struct lo6rs::detail::GeneratedMethodContract<CLASS> {                             \
        static_assert(!std::is_final_v<CLASS>, "final class cannot expose generated overrides");   \
        static_assert(CLASS::lo6rs_bridge_contract == NativeBridgeContract::automatic,             \
                      "inheritable methods require automatic native bridges");                     \
        static constexpr bool present = true;                                                      \
        static void register_methods(::lo6rs::CClassInfo* builder) {                               \
            using lo6rs_self = CLASS;                                                              \
            LIST(LO6RS_DETAIL_REGISTER_METHOD)                                                     \
        }                                                                                          \
        static bool contains(std::string_view key) {                                               \
            const std::initializer_list<std::string_view> keys{LIST(LO6RS_DETAIL_METHOD_KEY)};     \
            return std::find(keys.begin(), keys.end(), key) != keys.end();                         \
        }                                                                                          \
        template <class Native, class Parent> struct Unknown : Parent {                            \
            using lo6rs_self [[maybe_unused]] = Native;                                            \
            using Parent::Parent;                                                                  \
            LIST(LO6RS_DETAIL_UNKNOWN_METHOD)                                                      \
        };                                                                                         \
        template <class Native, class Parent> struct Runtime : Parent {                            \
            using lo6rs_self [[maybe_unused]] = Native;                                            \
            using Parent::Parent;                                                                  \
            LIST(LO6RS_DETAIL_RUNTIME_METHOD)                                                      \
        };                                                                                         \
    };
#define LO6RS_DETAIL_GENERATE_0() ::lo6rs::detail::install_default_bridges<lo6rs_self>(*builder);
#define LO6RS_DETAIL_GENERATE_1()                                                                  \
    DEFINE_EACH_METHOD_FOR_LO6RS(LO6RS_DETAIL_REGISTER_METHOD)                                     \
    [&]<class Native>() {                                                                          \
        if constexpr (!std::is_final_v<Native>) {                                                  \
            static_assert(Native::lo6rs_bridge_contract ==                                         \
                              ::lo6rs::detail::NativeBridgeContract::automatic,                    \
                          "scoped generated methods require automatic native bridges");            \
            using lo6rs_self [[maybe_unused]] = Native;                                            \
            using Layers = ::lo6rs::detail::GeneratedBridgeLayers<Native>;                         \
            using RuntimeParent = typename Layers::Runtime;                                        \
            struct CUnknown_Internal final : Layers::Unknown {                                     \
                DEFINE_EACH_METHOD_FOR_LO6RS(LO6RS_DETAIL_UNKNOWN_METHOD)                          \
            };                                                                                     \
            struct CRuntimeDefined_Internal final : RuntimeParent {                                \
                using RuntimeParent::RuntimeParent;                                                \
                DEFINE_EACH_METHOD_FOR_LO6RS(LO6RS_DETAIL_RUNTIME_METHOD)                          \
            };                                                                                     \
            ::lo6rs::detail::install_method_bridges<CUnknown_Internal, CRuntimeDefined_Internal,   \
                                                    Native>(                                       \
                *builder, {DEFINE_EACH_METHOD_FOR_LO6RS(LO6RS_DETAIL_METHOD_KEY)});                \
        } else {                                                                                   \
            static_assert(!std::is_final_v<Native>,                                                \
                          "final class cannot expose generated overrides");                        \
        }                                                                                          \
    }.template operator()<lo6rs_self>();
#define LO6RS_DETAIL_METHOD_KEY(POLICY, RESULT, METHOD, KEY, PARAMS, QUAL, ARGS, HUMAN, FALLBACK,  \
                                ...)                                                               \
    KEY,
#define LO6RS_END_CLASS()                                                                          \
    ::lo6rs::detail::GeneratedMethodContract<lo6rs_self>::register_methods(builder.get());         \
    LO6RS_DETAIL_JOIN(LO6RS_DETAIL_GENERATE_, LO6RS_DETAIL_HAS_METHODS)()                          \
        LO6RS_DETAIL_END_CLASS(false)
#define LO6RS_END_UNKNOWN_CLASS()                                                                  \
    static_assert(lo6rs_self::lo6rs_bridge_contract ==                                             \
                      ::lo6rs::detail::NativeBridgeContract::disabled,                             \
                  "recovery-only class requires LO6RS_DECLARE_CLASS_NO_BRIDGES");                  \
    builder->mark_recovery_only();                                                                 \
    LO6RS_DETAIL_END_CLASS(true)
#define LO6RS_DETAIL_END_CLASS(INTERNAL)                                                           \
    builder->set_factory<lo6rs_self>();                                                            \
    ::lo6rs::detail::register_native_class(*builder, INTERNAL);                                    \
    return builder;                                                                                \
    }                                                                                              \
    ();                                                                                            \
    return *info;                                                                                  \
    }
// Explicit archive anchor when a class's translation unit would otherwise be
// discarded by a static-library linker. Place once at namespace scope.
#define LO6RS_LINK_CLASS(CLASS)                                                                    \
    namespace {                                                                                    \
    [[maybe_unused]] const auto* const LO6RS_DETAIL_JOIN(lo6rs_anchor_,                            \
                                                         __LINE__) = &CLASS::static_class_info();  \
    }

// Exceptional factories provide an out-of-line symbol. The native class's
// ordinary definition takes its address, so a missing custom implementation
// cannot be deferred to recovery. Legacy overrides for otherwise eligible
// classes remain available through the explicit registration table.
#define LO6RS_REGISTER_UNKNOWN(BASE, PLACEHOLDER)                                                  \
    std::unique_ptr<::lo6rs::CObject> BASE::lo6rs_make_custom_unknown() {                          \
        static_assert(std::derived_from<PLACEHOLDER, BASE> && !std::same_as<PLACEHOLDER, BASE> &&  \
                          std::default_initializable<PLACEHOLDER> &&                               \
                          !std::is_abstract_v<PLACEHOLDER>,                                        \
                      "unknown placeholder must be a concrete compatible subclass");               \
        return std::make_unique<PLACEHOLDER>();                                                    \
    }                                                                                              \
    namespace {                                                                                    \
    [[maybe_unused]] const bool LO6RS_DETAIL_JOIN(lo6rs_unknown_override_, __LINE__) = [] {        \
        ::lo6rs::detail::unknown_factories().emplace_back(&BASE::static_class_info,                \
                                                          &BASE::lo6rs_make_custom_unknown);       \
        return true;                                                                               \
    }();                                                                                           \
    }
#define LO6RS_DEFINE_UNKNOWN_OBJECT(BASE, PLACEHOLDER, HUMAN)                                      \
    struct PLACEHOLDER : BASE {                                                                    \
        LO6RS_DECLARE_CLASS_NO_BRIDGES(PLACEHOLDER, BASE);                                         \
    };                                                                                             \
    LO6RS_BEGIN_CLASS(PLACEHOLDER, HUMAN)                                                          \
    LO6RS_END_UNKNOWN_CLASS() LO6RS_REGISTER_UNKNOWN(BASE, PLACEHOLDER)
namespace lo6rs {
class CUnknownObject final : public CObject {
public:
    static const CClassInfo& static_class_info() {
        static const auto info = [] {
            auto p = std::make_unique<CClassInfo>(Name{"lo6rs::CUnknownObject", "Unknown Object"},
                                                  &CObject::static_class_info());
            p->set_factory<CUnknownObject>();
            p->mark_recovery_only();
            detail::register_native_class(*p, true);
            return p;
        }();
        return *info;
    }
    const CClassInfo& class_info() const override {
        return static_class_info();
    }
};
inline std::unique_ptr<CObject> CObject::lo6rs_make_unknown() {
    return std::make_unique<CUnknownObject>();
}
namespace detail {
// The built-in placeholder is a native class too, not a lazily appearing
// exception to the startup-registration contract. Its accessor initializes CObject first.
[[maybe_unused]] inline const auto* const unknown_object_registration =
    &CUnknownObject::static_class_info();
// Strict reflection does not impose a recovery factory dependency. An explicit
// permissive base pack requires exceptional custom factories at link time.
template <class Base> void require_unknown_factory() {
    static_assert(std::derived_from<Base, CObject> && !std::is_final_v<Base>,
                  "unknown recovery target must be a non-final CObject class");
    if constexpr (!std::same_as<Base, CObject>) {
        static_assert(Base::lo6rs_bridge_contract != NativeBridgeContract::disabled,
                      "nonrecoverable native class cannot be a permissive target");
        const auto& descriptor = Base::static_class_info();
        if constexpr (Base::lo6rs_bridge_contract == NativeBridgeContract::custom) {
            const auto maker = &Base::lo6rs_make_custom_unknown;
            const auto& factories = unknown_factories();
            if (std::none_of(factories.begin(), factories.end(), [&](const auto& entry) {
                    return &entry.first() == &descriptor && entry.second == maker;
                }))
                throw serialization::Error("unregistered unknown-object factory: " +
                                           std::string(descriptor.name().programmatic));
        } else if (!descriptor.generated_unknown_factory()) {
            throw serialization::Error("unregistered unknown-object factory: " +
                                       std::string(descriptor.name().programmatic));
        }
    }
}
inline std::unique_ptr<CObject> make_unknown(const CClassInfo& base) {
    if (&base == &CObject::static_class_info())
        return CObject::lo6rs_make_unknown();
    for (auto [accessor, factory] : unknown_factories())
        if (&accessor() == &base)
            return factory();
    if (auto factory = base.generated_unknown_factory())
        return factory();
    throw serialization::Error("no compatible unknown-object factory: " +
                               std::string(base.name().programmatic));
}
} // namespace detail
} // namespace lo6rs

// Generated native bridges are part of the engine-free reflection contract.
#include <lo6rs/detail/runtime_class_impl.hpp>
