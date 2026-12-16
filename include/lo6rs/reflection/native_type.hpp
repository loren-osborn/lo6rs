/** @file
 * @brief Native storage, boxing, codec dispatch and descriptor interning.
 */
#pragma once
#include <lo6rs/reflection/type_capability_bindings.hpp>
#include <ilcpl/type_catalog.hpp>
#include <lo6rs/formats/registry.hpp>
#include <lo6rs/formats/result_dispatch.hpp>
#include <lo6rs/formats/string_result_dispatch.hpp>
#include <mutex>
#include <cmath>
#include <limits>

namespace lo6rs {
template <class Tag> class CListIndex;
template <class Tag> class CContextListIndex;
namespace detail {
#if LO6RS_HAS_EXCEPTIONS
// Only the legacy interface translates the new diagnostics to its historical catches.
/// @exceptionsonly
template <class T> T legacy_property_result(CResult<T> result) {
    if (const auto* error_ptr = result.getError()) {
        if (error_ptr->code() == ErrorCode::PROPERTY_RANGE_VIOLATION)
            throw std::out_of_range(error_ptr->what());
        if (error_ptr->code() == ErrorCode::DUPLICATE_ASSOCIATIVE_KEY ||
            error_ptr->code() == ErrorCode::CYCLIC_DIAGNOSTIC_CHAIN)
            throw std::invalid_argument(error_ptr->what());
        if (error_ptr->code() == ErrorCode::INVALID_BOXED_PROPERTY_TYPE)
            throw memory::bad_any_cast();
    }
    return serialization::detail::legacy_result_value(std::move(result));
}
#endif
template <class T> struct CIsVector : std::false_type {};
template <class T, class A> struct CIsVector<std::vector<T, A>> : std::true_type {};
// Only known copyable storage families may use the result-native lifetime
// operations. Custom descriptors must additionally opt in at runtime.
template <class T>
inline constexpr bool result_native_string =
    std::same_as<T, std::string> || std::same_as<T, memory::String> ||
    std::same_as<T, std::pmr::string>;
template <class T>
inline constexpr bool result_native_scalar =
    serialization::detail::NativeBinaryScalar<T> || std::is_enum_v<T> || result_native_string<T>;
template <class T> struct CResultNativeStorage : std::bool_constant<result_native_scalar<T>> {};
// Compact and contextual ordinary indices are copyable values. The latter
// retains catalog identity through shared ownership, not a resource setter.
template <class Tag> struct CResultNativeStorage<CListIndex<Tag>> : std::true_type {};
template <class Tag> struct CResultNativeStorage<CContextListIndex<Tag>> : std::true_type {};
template <class T> struct CResultNativeObjectReference : std::false_type {};
template <class T>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
struct CResultNativeObjectReference<T*> : std::true_type {};
template <class T>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
struct CResultNativeObjectReference<std::shared_ptr<T>> : std::true_type {};
template <class T>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
struct CResultNativeObjectReference<std::weak_ptr<T>> : std::true_type {};
template <class T>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
struct CResultNativeStorage<T*> : CResultNativeObjectReference<T*> {};
template <class T>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
struct CResultNativeStorage<std::shared_ptr<T>> : CResultNativeObjectReference<std::shared_ptr<T>> {
};
template <class T>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
struct CResultNativeStorage<std::weak_ptr<T>> : CResultNativeObjectReference<std::weak_ptr<T>> {};
template <class T, class A>
struct CResultNativeStorage<std::vector<T, A>>
    : std::bool_constant<!std::same_as<T, bool> && CResultNativeStorage<T>::value &&
                         std::default_initializable<A> &&
                         (std::allocator_traits<A>::is_always_equal::value ||
                          memory::is_pmr_allocator<A, T>)> {};
template <class T> struct CResultNativeStorage<std::optional<T>> : CResultNativeStorage<T> {};
template <class T, std::size_t N>
struct CResultNativeStorage<std::array<T, N>>
    : std::bool_constant<CResultNativeStorage<T>::value && std::is_nothrow_copy_assignable_v<T>> {};
template <class K, class V, class C, class A>
struct CResultNativeStorage<std::map<K, V, C, A>>
    : std::bool_constant<CResultNativeStorage<K>::value && CResultNativeStorage<V>::value &&
                         serialization::detail::AssociativeAllocator<A, K, V> &&
                         (std::same_as<C, std::less<K>> || std::same_as<C, std::less<>>)> {};
template <class K, class V, class H, class E, class A>
struct CResultNativeStorage<std::unordered_map<K, V, H, E, A>>
    : std::bool_constant<CResultNativeStorage<K>::value && CResultNativeStorage<V>::value &&
                         serialization::detail::AssociativeAllocator<A, K, V> &&
                         std::is_empty_v<H> && std::default_initializable<H> &&
                         (std::same_as<E, std::equal_to<K>> || std::same_as<E, std::equal_to<>>)> {
};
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
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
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
#endif

protected:
    static constexpr bool NATIVE_ASSIGNMENT_POSSIBLE =
        std::is_copy_constructible_v<T> && !std::is_same_v<T, memory::any> &&
        (detail::CIsVector<T>::value || detail::CIsAssociativeContainer<T>::value ||
         detail::CSafeCopyAssignment<T>::value);
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void constructNativeCopy(void* ptr, const T& value) const {
        if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>) {
            if constexpr (memory::is_pmr_value<T>)
                std::construct_at(static_cast<T*>(ptr), value, memory::resource());
            else
                std::construct_at(static_cast<T*>(ptr), value);
        } else
            throw std::logic_error("type does not support owned values");
    }
#endif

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

private:
    template <bool Legacy>
    CResult<T> fallbackFromDouble(double value) const
        requires(FALLBACK_DOUBLE)
    {
        CCallStackDebugContext ctx;
        if constexpr (std::integral<T>) {
            if (!std::isfinite(value) || std::trunc(value) != value ||
                value < static_cast<double>(std::numeric_limits<T>::lowest()) ||
                value > static_cast<double>(std::numeric_limits<T>::max()))
                LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION,
                                       "invalid fallback integer double"));
        } else if constexpr (std::same_as<T, float>) {
            if (std::isnan(value) ||
                (std::isfinite(value) &&
                 (value < -static_cast<double>(std::numeric_limits<T>::max()) ||
                  value > static_cast<double>(std::numeric_limits<T>::max()))))
                LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION,
                                       "invalid fallback float double"));
        }
        const auto native = static_cast<T>(value);
        if constexpr (!std::same_as<T, double>)
            if (static_cast<double>(native) != value)
                LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION,
                                       "inexact fallback double conversion"));
        if constexpr (Legacy) {
            // A custom descriptor may implement only the original validator.
            this->validate(&native);
        } else {
            const auto valid = validateImpl(&native, ctx);
            if (valid.encounteredError())
                return CResult<T>::propagateFailure(valid);
        }
        return native;
    }

public:
    [[nodiscard]] CResult<T> tryFallbackFromDouble(double value) const
        requires(FALLBACK_DOUBLE)
    {
        return fallbackFromDouble<false>(value);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    memory::any capFallbackFromDouble(double value) const
        requires(FALLBACK_DOUBLE)
    {
        return detail::legacy_property_result(fallbackFromDouble<true>(value));
    }
#endif
    std::uint64_t capFallbackWord(const memory::any& value) const
        requires(std::integral<T> && sizeof(T) <= sizeof(std::uint64_t))
    {
        return static_cast<std::uint64_t>(memory::any_cast<T>(value));
    }

private:
    template <bool Legacy>
    CResult<T> fallbackFromWord(std::uint64_t bits) const
        requires(std::integral<T> && sizeof(T) <= sizeof(std::uint64_t))
    {
        CCallStackDebugContext ctx;
        // C++20 integral conversion is modulo the destination width. Requiring
        // its canonical re-encoding rejects truncated and noncanonical bits.
        const auto native = static_cast<T>(bits);
        if (static_cast<std::uint64_t>(native) != bits)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "noncanonical fallback word"));
        if constexpr (Legacy) {
            // A custom descriptor may implement only the original validator.
            this->validate(&native);
        } else {
            const auto valid = validateImpl(&native, ctx);
            if (valid.encounteredError())
                return CResult<T>::propagateFailure(valid);
        }
        return native;
    }

public:
    [[nodiscard]] CResult<T> tryFallbackFromWord(std::uint64_t bits) const
        requires(std::integral<T> && sizeof(T) <= sizeof(std::uint64_t))
    {
        return fallbackFromWord<false>(bits);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    memory::any capFallbackFromWord(std::uint64_t bits) const
        requires(std::integral<T> && sizeof(T) <= sizeof(std::uint64_t))
    {
        return detail::legacy_property_result(fallbackFromWord<true>(bits));
    }
#endif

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
    bool supportsResultIO(const serialization::CFormat& f,
                          const serialization::CContext& c) const noexcept override {
        if constexpr (detail::result_native_string<T>)
            return supportsResultValueOperations() &&
                   serialization::detail::supports_string_result(f, c);
        if constexpr (detail::CResultNativeObjectReference<T>::value)
            if (c.hasTraversalServices())
                return false; // Document-local legacy traversal must retain its own codec path.
        if constexpr ((detail::result_native_scalar<T> ||
                       detail::CResultNativeObjectReference<T>::value) &&
                      serialization::FullySerializable<T>)
            return supportsResultValueOperations() &&
                   serialization::detail::supports_result_dispatch<T>(
                       static_cast<serialization::ConfiguredFormats*>(nullptr), f);
        return false;
    }
    OperationResult validateImpl(const void* ptr, CCallStackDebugContext& ctx) const override {
        if (!supportsResultValueOperations())
            return CType::validateImpl(ptr, ctx);
        if (!ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null native storage"));
        return std::monostate{};
    }
    OperationResult validateBoxedImpl(const memory::any& a,
                                      CCallStackDebugContext& ctx) const override {
        if constexpr (detail::CResultNativeStorage<T>::value) {
            if (supportsResultValueOperations()) {
                const auto* ptr = memory::any_cast<T>(&a);
                if (!ptr)
                    LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                           "wrong boxed native type"));
                return validateImpl(ptr, ctx);
            }
        }
        return CType::validateBoxedImpl(a, ctx);
    }
    CResult<memory::any> copyValueImpl(const void* ptr,
                                       CCallStackDebugContext& ctx) const override {
        if constexpr (detail::CResultNativeStorage<T>::value) {
            if (supportsResultValueOperations()) {
                if (!ptr)
                    LO6RS_FAIL(ctx,
                               CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null native storage"));
                if constexpr (memory::is_pmr_value<T>)
                    return memory::any(T(*static_cast<const T*>(ptr), memory::resource()));
                else
                    return memory::any(*static_cast<const T*>(ptr));
            }
        }
        return CType::copyValueImpl(ptr, ctx);
    }
    CResult<memory::any> copyBoxedImpl(const memory::any& value,
                                       CCallStackDebugContext& ctx) const override {
        if constexpr (detail::CResultNativeStorage<T>::value) {
            if (supportsResultValueOperations()) {
                const auto* ptr = memory::any_cast<T>(&value);
                if (!ptr)
                    LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                           "wrong boxed native type"));
                return copyValueImpl(ptr, ctx);
            }
        }
        return CType::copyBoxedImpl(value, ctx);
    }
    OperationResult requireReadReplacementImpl(const void* ptr,
                                               CCallStackDebugContext& ctx) const override {
        if (!supportsResultValueOperations())
            return CType::requireReadReplacementImpl(ptr, ctx);
        if (!ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null native storage"));
        return std::monostate{};
    }
    OperationResult restoreValueImpl(void* ptr, const memory::any& a,
                                     CCallStackDebugContext& ctx) const override {
        if constexpr (detail::CResultNativeStorage<T>::value) {
            if (supportsResultValueOperations()) {
                if (!ptr)
                    LO6RS_FAIL(ctx,
                               CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null native storage"));
                const auto* value_ptr = memory::any_cast<T>(&a);
                if (!value_ptr)
                    LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                           "wrong boxed native type"));
                if constexpr (detail::CIsVector<T>::value ||
                              detail::CIsAssociativeContainer<T>::value ||
                              detail::result_native_string<T>) {
                    auto& target = *static_cast<T*>(ptr);
                    T next(*value_ptr, target.get_allocator());
                    target.swap(next);
                } else
                    *static_cast<T*>(ptr) = *value_ptr;
                return std::monostate{};
            }
        }
        return CType::restoreValueImpl(ptr, a, ctx);
    }
    OperationResult assignValueImpl(void* ptr, const memory::any& a,
                                    CCallStackDebugContext& ctx) const override {
        if constexpr (detail::CResultNativeStorage<T>::value) {
            if (supportsResultValueOperations()) {
                const auto* value_ptr = memory::any_cast<T>(&a);
                if (!value_ptr)
                    LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                           "wrong boxed native type"));
                const auto valid = validateImpl(value_ptr, ctx);
                if (valid.encounteredError())
                    return valid;
                return restoreValueImpl(ptr, a, ctx);
            }
        }
        return CType::assignValueImpl(ptr, a, ctx);
    }
    OperationResult constructOwnedValueImpl(void* ptr, const memory::any& a,
                                            CCallStackDebugContext& ctx) const override {
        if constexpr (detail::CResultNativeStorage<T>::value) {
            if (supportsResultValueOperations()) {
                if (!ptr)
                    LO6RS_FAIL(ctx,
                               CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null native storage"));
                const auto* value_ptr = memory::any_cast<T>(&a);
                if (!value_ptr)
                    LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                           "wrong boxed native type"));
                const auto valid = validateImpl(value_ptr, ctx);
                if (valid.encounteredError())
                    return valid;
                if constexpr (memory::is_pmr_value<T>)
                    std::construct_at(static_cast<T*>(ptr), *value_ptr, memory::resource());
                else
                    std::construct_at(static_cast<T*>(ptr), *value_ptr);
                return std::monostate{};
            }
        }
        return CType::constructOwnedValueImpl(ptr, a, ctx);
    }
    CResult<memory::any> readDefaultImpl(std::istream& in, const serialization::CFormat& f,
                                         const serialization::CContext& c,
                                         CCallStackDebugContext& ctx) const override {
        if constexpr ((detail::result_native_scalar<T> ||
                       detail::CResultNativeObjectReference<T>::value) &&
                      serialization::FullySerializable<T>) {
            if (supportsResultIO(f, c)) {
                CCallStackDebugContext::CFrame frame(
                    ctx, {"reflected scalar read", {}, std::string(c.field().m_name)});
                auto value = [&] {
                    if constexpr (detail::result_native_string<T>) {
                        if constexpr (memory::is_pmr_value<T>)
                            return serialization::detail::read_string_result(
                                in, T(memory::resource()), f, c, ctx);
                        else
                            return serialization::detail::read_string_result(in, T{}, f, c, ctx);
                    } else
                        return serialization::detail::read_result_dispatch<T>(
                            static_cast<serialization::ConfiguredFormats*>(nullptr), f, in, c, ctx);
                }();
                if (value.encounteredError())
                    return CResult<memory::any>::propagateFailure(value);
                const auto valid = validateImpl(&value.value(), ctx);
                if (valid.encounteredError())
                    return CResult<memory::any>::propagateFailure(valid);
                return memory::any(::lo6rs::detail::take_fresh_success(std::move(value)));
            }
        }
        return CType::readDefaultImpl(in, f, c, ctx);
    }
    OperationResult writeImpl(std::ostream& out, const void* ptr, const serialization::CFormat& f,
                              const serialization::CContext& c,
                              CCallStackDebugContext& ctx) const override {
        if constexpr ((detail::result_native_scalar<T> ||
                       detail::CResultNativeObjectReference<T>::value) &&
                      serialization::FullySerializable<T>) {
            if (supportsResultIO(f, c)) {
                CCallStackDebugContext::CFrame frame(
                    ctx, {"reflected scalar write", {}, std::string(c.field().m_name)});
                const auto valid = validateImpl(ptr, ctx);
                if (valid.encounteredError())
                    return valid;
                if constexpr (detail::result_native_string<T>)
                    return serialization::detail::write_string_result(
                        out, *static_cast<const T*>(ptr), f, c, ctx);
                else
                    return serialization::detail::write_result_dispatch(
                        static_cast<serialization::ConfiguredFormats*>(nullptr), f, out,
                        *static_cast<const T*>(ptr), c, ctx);
            }
        }
        return CType::writeImpl(out, ptr, f, c, ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void validate(const void*) const override {}
    /// @exceptionsonly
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
    /// @exceptionsonly
    void validateBoxed(const memory::any& a) const override {
        if constexpr (std::is_copy_constructible_v<T>)
            validate(&memory::any_cast<const T&>(a));
        else
            throw std::logic_error("type has no boxed value");
    }
    /// @exceptionsonly
    memory::any readDefault(std::istream& s, const serialization::CFormat& f,
                            const serialization::CContext& c) const override {
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            return detail::legacy_property_result(readDefaultImpl(s, f, c, ctx));
        }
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
    /// @exceptionsonly
    void writeValue(std::ostream& s, const memory::any& a, const serialization::CFormat& f,
                    const serialization::CContext& c) const override {
        if constexpr (std::is_copy_constructible_v<T>)
            write(s, &memory::any_cast<const T&>(a), f, c);
        else
            throw std::logic_error("type has no copyable value");
    }
    /// @exceptionsonly
    memory::any readValue(std::istream& s, const void* current_value_ptr,
                          const serialization::CFormat& f,
                          const serialization::CContext& c) const override {
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            return detail::legacy_property_result(readValueImpl(s, current_value_ptr, f, c, ctx));
        }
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
    /// @exceptionsonly
    memory::any copyValue(const void* ptr) const override {
        if constexpr (memory::is_pmr_value<T>)
            return memory::any(T(*static_cast<const T*>(ptr), memory::resource()));
        else if constexpr (std::is_copy_constructible_v<T>)
            return memory::any(*static_cast<const T*>(ptr));
        else
            throw std::logic_error("value is not copyable");
    }
    /// @exceptionsonly
    memory::any copyBoxed(const memory::any& value) const override {
        if constexpr (memory::is_pmr_value<T>)
            return copyValue(&memory::any_cast<const T&>(value));
        else
            return value;
    }
#endif
    bool supportsOwnedValue() const noexcept override {
        return std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void constructOwnedValue(void* ptr, const memory::any& a) const override {
        if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>) {
            validateBoxed(a);
            constructNativeCopy(ptr, memory::any_cast<const T&>(a));
        } else
            throw std::logic_error("type does not support owned values");
    }
#endif
    void destroyOwnedValue(void* ptr) const noexcept override {
        if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>)
            std::destroy_at(static_cast<T*>(ptr));
        else
            std::terminate();
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void restoreValue(void* ptr, const memory::any& a) const override {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(restoreValueImpl(ptr, a, ctx));
            return;
        }
        if constexpr (detail::CIsVector<T>::value || detail::CIsAssociativeContainer<T>::value ||
                      detail::CSafeCopyAssignment<T>::value)
            restoreNative(ptr, memory::any_cast<const T&>(a));
        else
            throw std::logic_error("value is not copy assignable");
    }
    /// @exceptionsonly
    void assignValue(void* ptr, const memory::any& a) const override {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(assignValueImpl(ptr, a, ctx));
            return;
        }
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
    /// @exceptionsonly
    void restoreNativeValue(void* ptr, const void* source_ptr) const override {
        if (supportsDirectNativeAssignment() && ptr != source_ptr)
            restoreNative(ptr, *static_cast<const T*>(source_ptr));
        else
            CType::restoreNativeValue(ptr, source_ptr);
    }
    /// @exceptionsonly
    void assignNativeValue(void* ptr, const void* source_ptr) const override {
        if (supportsDirectNativeAssignment() && ptr != source_ptr) {
            validate(source_ptr);
            restoreNative(ptr, *static_cast<const T*>(source_ptr));
        } else
            CType::assignNativeValue(ptr, source_ptr);
    }
    /// @exceptionsonly
    void write(std::ostream& s, const void* ptr, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(writeImpl(s, ptr, f, c, ctx));
            return;
        }
        if constexpr (serialization::FullySerializable<T>) {
            validate(ptr);
            serialization::write_dispatch(static_cast<serialization::ConfiguredFormats*>(nullptr),
                                          f, s, *static_cast<const T*>(ptr), c);
        } else
            throw serialization::CLegacyException("type has no serialization contract");
    }
    /// @exceptionsonly
    void read(std::istream& s, void* ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(readImpl(s, ptr, f, c, ctx));
            return;
        }
        if constexpr (serialization::native_codec_descriptor_error<T> != nullptr)
            throw serialization::CLegacyException(serialization::native_codec_descriptor_error<T>);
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
            throw serialization::CLegacyException("type has no deserialization contract");
    }
#endif
};
/// Ordinary unconstrained native descriptor. Finality makes its fast paths
/// and exact identity safe without compiler RTTI. Custom descriptors derive
/// from CNativeTypeBase<T> and opt into optimized operations explicitly.
template <class T> class CNativeType final : public CNativeTypeBase<T> {
public:
    LO6RS_DECLARE_NATIVE_CAST(CNativeType, CNativeTypeBase<T>);
    bool supportsResultValueOperations() const noexcept override {
        return detail::result_native_scalar<T>;
    }
    bool equals(const CType& rhs) const noexcept override {
        return object_cast<const CNativeType>(&rhs) != nullptr;
    }
    CResult<memory::any> defaultValueImpl(CCallStackDebugContext& ctx) const override {
        if constexpr (detail::result_native_scalar<T>) {
            if constexpr (memory::is_pmr_value<T>)
                return memory::any(T(memory::resource()));
            else
                return memory::any(T{});
        } else
            return CType::defaultValueImpl(ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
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
    /// @exceptionsonly
    void copyConstructOwnedValue(void* destination_ptr, const void* source_ptr) const override {
        if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>) {
            this->validate(source_ptr);
            this->constructNativeCopy(destination_ptr, *static_cast<const T*>(source_ptr));
        } else
            throw std::logic_error("type does not support owned values");
    }
#endif
    // A final, ordinary native descriptor can assign directly using T instead
    // of constructing a boxed snapshot. Custom descriptors keep their hooks.
    typename CType::OperationResult
    restoreNativeValueImpl(void* destination_ptr, const void* source_ptr,
                           CCallStackDebugContext& ctx) const override {
        if constexpr (detail::result_native_scalar<T>) {
            if (!destination_ptr || !source_ptr)
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null native storage"));
            if (destination_ptr != source_ptr) {
                auto& destination = *static_cast<T*>(destination_ptr);
                const auto& source = *static_cast<const T*>(source_ptr);
                if constexpr (detail::result_native_string<T>) {
                    T next(source, destination.get_allocator());
                    destination.swap(next);
                } else
                    destination = source;
            }
            return std::monostate{};
        }
        return CType::restoreNativeValueImpl(destination_ptr, source_ptr, ctx);
    }
    typename CType::OperationResult
    assignNativeValueImpl(void* destination_ptr, const void* source_ptr,
                          CCallStackDebugContext& ctx) const override {
        if constexpr (detail::result_native_scalar<T>) {
            auto valid = this->validateImpl(source_ptr, ctx);
            if (valid.encounteredError())
                return valid;
            return restoreNativeValueImpl(destination_ptr, source_ptr, ctx);
        }
        return CType::assignNativeValueImpl(destination_ptr, source_ptr, ctx);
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
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void validate(const void*) const override {}
    /// @exceptionsonly
    memory::any readDefault(std::istream&, const serialization::CFormat&,
                            const serialization::CContext&) const override {
        throw std::logic_error("void cannot be read");
    }
    /// @exceptionsonly
    void writeValue(std::ostream&, const memory::any&, const serialization::CFormat&,
                    const serialization::CContext&) const override {}
    /// @exceptionsonly
    memory::any readValue(std::istream&, const void*, const serialization::CFormat&,
                          const serialization::CContext&) const override {
        throw std::logic_error("void cannot be read");
    }
    /// @exceptionsonly
    memory::any copyValue(const void*) const override {
        return {};
    }
    /// @exceptionsonly
    void assignValue(void*, const memory::any&) const override {
        throw std::logic_error("void is not assignable");
    }
    /// @exceptionsonly
    void restoreValue(void*, const memory::any&) const override {
        throw std::logic_error("void is not assignable");
    }
    /// @exceptionsonly
    void write(std::ostream&, const void*, const serialization::CFormat&,
               const serialization::CContext&) const override {
        throw serialization::CLegacyException("void cannot be serialized");
    }
    /// @exceptionsonly
    void read(std::istream&, void*, const serialization::CFormat&,
              const serialization::CContext&) const override {
        throw serialization::CLegacyException("void cannot be deserialized");
    }
#endif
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
namespace detail {
template <class T> TypedType<T> intern_type(TypedType<T> candidate) {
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
} // namespace detail
template <class T> [[nodiscard]] CResult<TypedType<T>> tryCanonicalType(TypedType<T> candidate) {
    if (!candidate) {
        CCallStackDebugContext ctx;
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null type descriptor"));
    }
    return detail::intern_type<T>(std::move(candidate));
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <class T> TypedType<T> canonical_type(TypedType<T> candidate) {
    const auto result = tryCanonicalType<T>(std::move(candidate));
    if (result.encounteredError())
        throw std::invalid_argument(result.getError()->what());
    return result.value();
}
#endif
template <class D, class... A> auto make_type(A&&... args) {
    return detail::intern_type<typename D::Native>(
        memory::make_shared<D>(std::forward<A>(args)...));
}
template <class T> TypedType<T> value_type() {
    return make_type<CNativeType<T>>();
}
} // namespace lo6rs
