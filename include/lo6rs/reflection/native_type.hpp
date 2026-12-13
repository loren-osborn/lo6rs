/** @file
 * @brief Native storage, boxing, codec dispatch and descriptor interning.
 */
#pragma once
#include <lo6rs/reflection/type_capability_bindings.hpp>
#include <ilcpl/type_catalog.hpp>
#include <lo6rs/formats/registry.hpp>
#include <mutex>
#include <cmath>
#include <limits>

namespace lo6rs {
namespace detail {
template <class T> struct CIsVector : std::false_type {};
template <class T, class A> struct CIsVector<std::vector<T, A>> : std::true_type {};
template <class T> struct CIsAssociativeContainer : std::false_type {};
template <class K, class V, class C, class A>
struct CIsAssociativeContainer<std::map<K, V, C, A>> : std::true_type {};
template <class K, class V, class H, class E, class A>
struct CIsAssociativeContainer<std::unordered_map<K, V, H, E, A>> : std::true_type {};
// Container assignment traits check declarations, not the element operations
// instantiated by a particular standard library implementation.
template <class T> struct CSafeCopyAssignment : std::bool_constant<std::is_copy_assignable_v<T>> {};
template <class T, class A>
struct CSafeCopyAssignment<std::vector<T, A>> : CSafeCopyAssignment<T> {};
template <class T, std::size_t N>
struct CSafeCopyAssignment<std::array<T, N>> : CSafeCopyAssignment<T> {};
template <class T> struct CSafeCopyAssignment<std::optional<T>> : CSafeCopyAssignment<T> {};
template <class K, class V, class C, class A>
struct CSafeCopyAssignment<std::map<K, V, C, A>> : CSafeCopyAssignment<V> {};
template <class K, class V, class H, class E, class A>
struct CSafeCopyAssignment<std::unordered_map<K, V, H, E, A>> : CSafeCopyAssignment<V> {};
template <class T> struct CIsStructuredCollection : std::false_type {};
template <class T, std::size_t N>
struct CIsStructuredCollection<std::array<T, N>> : std::true_type {};
template <class T> struct CIsStructuredCollection<std::optional<T>> : std::true_type {};
} // namespace detail
/// Extensible native storage implementation; subclasses define semantic behavior.
/// The base deliberately retains generic lifetime hooks and identity-only equality.
template <class T> class CNativeTypeBase : public CType {
    void restoreNative(void* ptr, const T& value) const {
        if constexpr (detail::CIsVector<T>::value || detail::CIsAssociativeContainer<T>::value) {
            auto& target = *static_cast<T*>(ptr);
            T next(value, target.get_allocator());
            target.swap(next);
        } else if constexpr (detail::CSafeCopyAssignment<T>::value)
            *static_cast<T*>(ptr) = value;
        else
            throw std::logic_error("value is not copy assignable");
    }

protected:
    static constexpr bool NATIVE_ASSIGNMENT_POSSIBLE =
        std::is_copy_constructible_v<T> && !std::is_same_v<T, memory::any> &&
        (detail::CIsVector<T>::value || detail::CIsAssociativeContainer<T>::value ||
         detail::CSafeCopyAssignment<T>::value);
    void constructNativeCopy(void* ptr, const T& value) const {
        if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>) {
            if constexpr (memory::is_pmr_value<T>)
                std::construct_at(static_cast<T*>(ptr), value, memory::resource());
            else
                std::construct_at(static_cast<T*>(ptr), value);
        } else
            throw std::logic_error("type does not support owned values");
    }

    // Plain value_type<T>() participates too; semantic CRTP descriptors replace
    // this table with their generated table, including the inherited adapters.
    const CTypeCapabilities& capabilityTable() const noexcept override {
        static constexpr auto fallback = [] {
            auto result = detail::bind_fallback_storage_table<CNativeTypeBase<T>>;
            result.m_bRequiresDirectNativeStorage = true;
            return result;
        }();
        static constexpr CTypeCapabilities table = [] {
            CTypeCapabilities result{};
            if constexpr (detail::bind_fallback_storage_pointer<CNativeTypeBase<T>>())
                std::get<const CFallbackStorageCapability*>(result) = &fallback;
            return result;
        }();
        return table;
    }

public:
    LO6RS_DECLARE_NATIVE_CAST(CNativeTypeBase, CType);
    using Native = T;
    static constexpr bool FALLBACK_DOUBLE =
        std::same_as<T, float> || std::same_as<T, double> ||
        (std::integral<T> && !std::same_as<T, bool> && sizeof(T) <= 4);
    std::optional<double> capFallbackDouble(const memory::any& value) const
        requires(FALLBACK_DOUBLE)
    {
        const auto native = memory::any_cast<T>(value);
        // A floating NaN's payload need not survive a width conversion.
        if constexpr (std::same_as<T, float>)
            if (std::isnan(native))
                return std::nullopt;
        return static_cast<double>(native);
    }
    memory::any capFallbackFromDouble(double value) const
        requires(FALLBACK_DOUBLE)
    {
        if constexpr (std::integral<T>) {
            if (!std::isfinite(value) || std::trunc(value) != value ||
                value < static_cast<double>(std::numeric_limits<T>::lowest()) ||
                value > static_cast<double>(std::numeric_limits<T>::max()))
                throw std::out_of_range("invalid fallback integer double");
        } else if constexpr (std::same_as<T, float>) {
            if (std::isnan(value) ||
                (std::isfinite(value) &&
                 (value < -static_cast<double>(std::numeric_limits<T>::max()) ||
                  value > static_cast<double>(std::numeric_limits<T>::max()))))
                throw std::out_of_range("invalid fallback float double");
        }
        const auto native = static_cast<T>(value);
        if constexpr (!std::same_as<T, double>)
            if (static_cast<double>(native) != value)
                throw std::out_of_range("inexact fallback double conversion");
        validate(&native);
        return native;
    }
    std::uint64_t capFallbackWord(const memory::any& value) const
        requires(std::integral<T> && sizeof(T) <= sizeof(std::uint64_t))
    {
        return static_cast<std::uint64_t>(memory::any_cast<T>(value));
    }
    memory::any capFallbackFromWord(std::uint64_t bits) const
        requires(std::integral<T> && sizeof(T) <= sizeof(std::uint64_t))
    {
        // C++20 integral conversion is modulo the destination width. Requiring
        // its canonical re-encoding rejects truncated and noncanonical bits.
        const auto native = static_cast<T>(bits);
        if (static_cast<std::uint64_t>(native) != bits)
            throw std::out_of_range("noncanonical fallback word");
        validate(&native);
        return native;
    }

    ilcpl::CTypeId nativeType() const noexcept override {
        return ilcpl::type_id<std::remove_cvref_t<T>>();
    }
    const ilcpl::CNativeType* nativeDescriptor() const noexcept override {
        return &ilcpl::native_type<T>();
    }
    std::size_t size() const noexcept override {
        return sizeof(T);
    }
    std::size_t alignment() const noexcept override {
        return alignof(T);
    }
    bool equals(const CType& rhs) const noexcept override {
        return this == &rhs;
    }
    void validate(const void*) const override {}
    memory::any defaultValue() const override {
        if constexpr (memory::is_pmr_value<T>) {
            T v(memory::resource());
            validate(&v);
            return memory::any(std::move(v));
        } else if constexpr (std::default_initializable<T> && std::is_copy_constructible_v<T>) {
            T v{};
            validate(&v);
            return memory::any(std::move(v));
        } else
            throw std::logic_error("type has no copyable default");
    }
    void validateBoxed(const memory::any& a) const override {
        if constexpr (std::is_copy_constructible_v<T>)
            validate(&memory::any_cast<const T&>(a));
        else
            throw std::logic_error("type has no boxed value");
    }
    memory::any readDefault(std::istream& s, const serialization::CFormat& f,
                            const serialization::CContext& c) const override {
        if constexpr (memory::is_pmr_value<T>) {
            T next(memory::resource());
            read(s, &next, f, c);
            return memory::any(std::move(next));
        } else if constexpr (std::default_initializable<T> && std::is_copy_constructible_v<T>) {
            T next{};
            read(s, &next, f, c);
            return memory::any(std::move(next));
        } else
            throw std::logic_error("type has no default value");
    }
    void writeValue(std::ostream& s, const memory::any& a, const serialization::CFormat& f,
                    const serialization::CContext& c) const override {
        if constexpr (std::is_copy_constructible_v<T>)
            write(s, &memory::any_cast<const T&>(a), f, c);
        else
            throw std::logic_error("type has no copyable value");
    }
    memory::any readValue(std::istream& s, const void* current_value_ptr,
                          const serialization::CFormat& f,
                          const serialization::CContext& c) const override {
        if constexpr (memory::is_pmr_value<T>) {
            T next(*static_cast<const T*>(current_value_ptr), memory::resource());
            read(s, &next, f, c);
            return memory::any(std::move(next));
        } else if constexpr (std::is_copy_constructible_v<T>) {
            T next = *static_cast<const T*>(current_value_ptr);
            read(s, &next, f, c);
            return memory::any(std::move(next));
        } else
            throw std::logic_error("value is not copyable");
    }
    memory::any copyValue(const void* ptr) const override {
        if constexpr (memory::is_pmr_value<T>)
            return memory::any(T(*static_cast<const T*>(ptr), memory::resource()));
        else if constexpr (std::is_copy_constructible_v<T>)
            return memory::any(*static_cast<const T*>(ptr));
        else
            throw std::logic_error("value is not copyable");
    }
    memory::any copyBoxed(const memory::any& value) const override {
        if constexpr (memory::is_pmr_value<T>)
            return copyValue(&memory::any_cast<const T&>(value));
        else
            return value;
    }
    bool supportsOwnedValue() const noexcept override {
        return std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>;
    }
    void constructOwnedValue(void* ptr, const memory::any& a) const override {
        if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>) {
            validateBoxed(a);
            constructNativeCopy(ptr, memory::any_cast<const T&>(a));
        } else
            throw std::logic_error("type does not support owned values");
    }
    void destroyOwnedValue(void* ptr) const noexcept override {
        if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>)
            std::destroy_at(static_cast<T*>(ptr));
        else
            std::terminate();
    }
    void restoreValue(void* ptr, const memory::any& a) const override {
        if constexpr (detail::CIsVector<T>::value || detail::CIsAssociativeContainer<T>::value ||
                      detail::CSafeCopyAssignment<T>::value)
            restoreNative(ptr, memory::any_cast<const T&>(a));
        else
            throw std::logic_error("value is not copy assignable");
    }
    void assignValue(void* ptr, const memory::any& a) const override {
        if constexpr (std::is_copy_constructible_v<T>) {
            auto& v = memory::any_cast<const T&>(a);
            validate(&v);
            restoreValue(ptr, a);
        } else {
            // An any cannot contain a non-copyable T. In particular the Boost
            // compatibility cast always throws, making the continuation dead.
            throw memory::bad_any_cast();
        }
    }
    void restoreNativeValue(void* ptr, const void* source_ptr) const override {
        if (supportsDirectNativeAssignment() && ptr != source_ptr)
            restoreNative(ptr, *static_cast<const T*>(source_ptr));
        else
            CType::restoreNativeValue(ptr, source_ptr);
    }
    void assignNativeValue(void* ptr, const void* source_ptr) const override {
        if (supportsDirectNativeAssignment() && ptr != source_ptr) {
            validate(source_ptr);
            restoreNative(ptr, *static_cast<const T*>(source_ptr));
        } else
            CType::assignNativeValue(ptr, source_ptr);
    }
    void write(std::ostream& s, const void* ptr, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        if constexpr (serialization::FullySerializable<T>) {
            validate(ptr);
            serialization::write_dispatch(static_cast<serialization::ConfiguredFormats*>(nullptr),
                                          f, s, *static_cast<const T*>(ptr), c);
        } else
            throw serialization::CError("type has no serialization contract");
    }
    void read(std::istream& s, void* ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        if constexpr (serialization::native_codec_descriptor_error<T> != nullptr)
            throw serialization::CError(serialization::native_codec_descriptor_error<T>);
        else if constexpr (serialization::FullySerializable<T> && std::is_move_assignable_v<T>) {
            auto v = serialization::read_dispatch<T>(
                static_cast<serialization::ConfiguredFormats*>(nullptr), f, s, c);
            validate(&v);
            if constexpr (detail::CIsVector<T>::value ||
                          detail::CIsAssociativeContainer<T>::value) {
                auto& target = *static_cast<T*>(ptr);
                T next(std::move(v), target.get_allocator());
                target.swap(next);
            } else
                *static_cast<T*>(ptr) = std::move(v);
        } else
            throw serialization::CError("type has no deserialization contract");
    }
};
/// Ordinary unconstrained native descriptor. Finality makes its fast paths
/// and exact identity safe without compiler RTTI. Custom descriptors derive
/// from CNativeTypeBase<T> and opt into optimized operations explicitly.
template <class T> class CNativeType final : public CNativeTypeBase<T> {
public:
    LO6RS_DECLARE_NATIVE_CAST(CNativeType, CNativeTypeBase<T>);
    bool equals(const CType& rhs) const noexcept override {
        return object_cast<const CNativeType>(&rhs) != nullptr;
    }
    void constructDefaultOwnedValue(void* ptr) const override {
        if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T> &&
                      !std::is_same_v<T, memory::any>) {
            if constexpr (memory::is_pmr_value<T>) {
                std::construct_at(static_cast<T*>(ptr), memory::resource());
                return;
            } else if constexpr (std::default_initializable<T>) {
                std::construct_at(static_cast<T*>(ptr));
                return;
            }
        }
        CType::constructDefaultOwnedValue(ptr);
    }
    void copyConstructOwnedValue(void* destination_ptr, const void* source_ptr) const override {
        if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>) {
            this->validate(source_ptr);
            this->constructNativeCopy(destination_ptr, *static_cast<const T*>(source_ptr));
        } else
            throw std::logic_error("type does not support owned values");
    }
    bool supportsDirectNativeAssignment() const noexcept override {
        return this->NATIVE_ASSIGNMENT_POSSIBLE;
    }
};
template <> class CNativeTypeBase<void> : public CType {
public:
    LO6RS_DECLARE_NATIVE_CAST(CNativeTypeBase, CType);
    using Native = void;
    TypeKind kind() const noexcept override {
        return TypeKind::VOID_TYPE;
    }
    ilcpl::CTypeId nativeType() const noexcept override {
        return ilcpl::type_id<void>();
    }
    const ilcpl::CNativeType* nativeDescriptor() const noexcept override {
        return &ilcpl::native_type<void>();
    }
    std::size_t size() const noexcept override {
        return 0;
    }
    std::size_t alignment() const noexcept override {
        return 1;
    }
    bool equals(const CType& r) const noexcept override {
        return this == &r;
    }
    void validate(const void*) const override {}
    memory::any readDefault(std::istream&, const serialization::CFormat&,
                            const serialization::CContext&) const override {
        throw std::logic_error("void cannot be read");
    }
    void writeValue(std::ostream&, const memory::any&, const serialization::CFormat&,
                    const serialization::CContext&) const override {}
    memory::any readValue(std::istream&, const void*, const serialization::CFormat&,
                          const serialization::CContext&) const override {
        throw std::logic_error("void cannot be read");
    }
    memory::any copyValue(const void*) const override {
        return {};
    }
    void assignValue(void*, const memory::any&) const override {
        throw std::logic_error("void is not assignable");
    }
    void restoreValue(void*, const memory::any&) const override {
        throw std::logic_error("void is not assignable");
    }
    void write(std::ostream&, const void*, const serialization::CFormat&,
               const serialization::CContext&) const override {
        throw serialization::CError("void cannot be serialized");
    }
    void read(std::istream&, void*, const serialization::CFormat&,
              const serialization::CContext&) const override {
        throw serialization::CError("void cannot be deserialized");
    }
};
template <> class CNativeType<void> final : public CNativeTypeBase<void> {
public:
    LO6RS_DECLARE_NATIVE_CAST(CNativeType, CNativeTypeBase<void>);
    bool equals(const CType& rhs) const noexcept override {
        return rhs.kind() == TypeKind::VOID_TYPE;
    }
};
template <class T> using TypedType = std::shared_ptr<const CNativeTypeBase<T>>;
// Intern immutable descriptors by semantic equality, without extending their lifetimes.
template <class T> TypedType<T> canonical_type(TypedType<T> candidate) {
    if (!candidate)
        throw std::invalid_argument("null type descriptor");
    static std::mutex mutex;
    static memory::Vector<std::weak_ptr<typename TypedType<T>::element_type>> pool;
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
    return canonical_type<typename D::Native>(memory::make_shared<D>(std::forward<A>(args)...));
}
template <class T> TypedType<T> value_type() {
    return make_type<CNativeType<T>>();
}
} // namespace lo6rs
