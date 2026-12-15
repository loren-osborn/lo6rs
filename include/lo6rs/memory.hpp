/** @file
 * @brief Allocation, ownership and standard-container integration contracts.
 *
 * Every consuming program provides exactly one allocation provider. The
 * provider is a link-time application contract; the core remains header-only.
 */
#pragma once
#include <lo6rs/config.hpp>
#include <lo6rs/memory/any.hpp>
#include <atomic>
#include <cstddef>
#include <concepts>
#include <cstring>
#include <exception>
#include <limits>
#include <map>
#include <memory>
#include <memory_resource>
#include <string>
#include <string_view>
#include <new>
#include <set>
#include <source_location>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace lo6rs::memory {
// Exactly one provider per program. Allocation returns non-null suitably aligned
// storage (including for zero bytes), or fails without returning (throws when
// compiler exceptions are supported, otherwise terminates). It must remain
// callable during static initialization and destruction. Deallocation is paired
// with the original size/alignment and must not throw.
[[nodiscard]] void* allocate(std::size_t bytes, std::size_t alignment,
                             std::source_location location = std::source_location::current());
void deallocate(void* p_ptr, std::size_t bytes, std::size_t alignment) noexcept;

// These helpers intentionally call ordinary global C++ allocation; a provider
// that is also used by global new/delete must use a different backing heap.
inline void* default_allocate(std::size_t bytes, std::size_t alignment) {
    if (alignment > __STDCPP_DEFAULT_NEW_ALIGNMENT__)
        return ::operator new(bytes ? bytes : 1, std::align_val_t(alignment));
    return ::operator new(bytes ? bytes : 1);
}
inline void default_deallocate(void* p_ptr, std::size_t, std::size_t alignment) noexcept {
    if (!p_ptr)
        return;
    if (alignment > __STDCPP_DEFAULT_NEW_ALIGNMENT__)
        ::operator delete(p_ptr, std::align_val_t(alignment));
    else
        ::operator delete(p_ptr);
}

namespace detail {
class CProviderResource final : public std::pmr::memory_resource {
    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        return memory::allocate(bytes, alignment);
    }
    void do_deallocate(void* p_ptr, std::size_t bytes, std::size_t alignment) override {
        memory::deallocate(p_ptr, bytes, alignment);
    }
    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }
};
} // namespace detail
// Construct in static storage on first use, without allocating or registering
// a destructor. PMR clients may allocate before main and deallocate during
// static teardown. Never change the application's process-wide PMR default.
inline std::pmr::memory_resource* resource() noexcept {
    alignas(detail::CProviderResource) static std::byte storage[sizeof(detail::CProviderResource)];
    static auto* const instance_ptr = ::new (static_cast<void*>(storage)) detail::CProviderResource;
    return instance_ptr;
}

template <class T> struct CAllocator {
    using value_type = T;
    using is_always_equal = std::true_type;
    constexpr CAllocator() noexcept = default;
    template <class U> constexpr CAllocator(const CAllocator<U>&) noexcept {}
    [[nodiscard]] T* allocate(std::size_t n,
                              std::source_location site = std::source_location::current()) {
        if (n > std::numeric_limits<std::size_t>::max() / sizeof(T)) {
#if LO6RS_HAS_EXCEPTIONS
            throw std::bad_array_new_length();
#else
            // The standard Allocator contract cannot return a CResult. Callers
            // must reject untrusted extents before requesting allocation.
            std::terminate();
#endif
        }
        return static_cast<T*>(memory::allocate(n * sizeof(T), alignof(T), site));
    }
    void deallocate(T* p_ptr, std::size_t n) noexcept {
        memory::deallocate(p_ptr, n * sizeof(T), alignof(T));
    }
    template <class U> constexpr bool operator==(const CAllocator<U>&) const noexcept {
        return true;
    }
};
using String = std::basic_string<char, std::char_traits<char>, CAllocator<char>>;
// std::hash for a basic_string with an arbitrary allocator is not required
// by the standard. Hash the view rather than rely on a library extension.
struct CStringHash {
    using is_transparent = void;
    std::size_t operator()(std::string_view value) const noexcept {
        return std::hash<std::string_view>{}(value);
    }
};
template <class A, class T>
inline constexpr bool is_pmr_allocator = std::same_as<A, std::pmr::polymorphic_allocator<T>>;
template <class T> inline constexpr bool is_pmr_value = std::same_as<T, std::pmr::string>;
template <class T> inline constexpr bool is_pmr_value<std::pmr::vector<T>> = true;
template <class K, class V, class C>
inline constexpr bool is_pmr_value<std::pmr::map<K, V, C>> = true;
template <class K, class V, class H, class E>
inline constexpr bool is_pmr_value<std::pmr::unordered_map<K, V, H, E>> = true;
template <class T> using Vector = std::vector<T, CAllocator<T>>;
template <class K, class V, class Compare = std::less<K>>
using Map = std::map<K, V, Compare, CAllocator<std::pair<const K, V>>>;
template <class K, class Compare = std::less<K>> using Set = std::set<K, Compare, CAllocator<K>>;
template <class K, class V, class Hash = std::hash<K>, class Equal = std::equal_to<K>>
using UnorderedMap = std::unordered_map<K, V, Hash, Equal, CAllocator<std::pair<const K, V>>>;
template <class K, class Hash = std::hash<K>, class Equal = std::equal_to<K>>
using UnorderedSet = std::unordered_set<K, Hash, Equal, CAllocator<K>>;
template <class T, class... A> auto make_shared(A&&... a) {
    return std::allocate_shared<T>(CAllocator<T>{}, std::forward<A>(a)...);
}
// Preserve the native object's default deletion contract while allocating its
// new shared control block through the provider. On allocation failure the
// shared_ptr constructor invokes the supplied deleter on the released object.
template <class T> std::shared_ptr<T> share(std::unique_ptr<T> p) {
    if (!p)
        return {};
    return std::shared_ptr<T>(p.release(), std::default_delete<T>{}, CAllocator<T>{});
}

template <class T> struct CDeleter {
    void operator()(T* p_ptr) const noexcept {
        if (p_ptr) {
            std::destroy_at(p_ptr);
            memory::deallocate(p_ptr, sizeof(T), alignof(T));
        }
    }
};
template <class T> using UniquePtr = std::unique_ptr<T, CDeleter<T>>;
// For exact-type internal ownership, not polymorphic deletion through a base.
template <class T, class... A> UniquePtr<T> make_unique(A&&... a) {
    // Own raw storage until construction succeeds. The raw-storage deleter
    // must not destroy T: its lifetime has not started on constructor failure.
    auto release_storage = [](T* ptr) noexcept { memory::deallocate(ptr, sizeof(T), alignof(T)); };
    std::unique_ptr<T, decltype(release_storage)> storage_ptr(
        static_cast<T*>(memory::allocate(sizeof(T), alignof(T))), release_storage);
    auto* ptr = std::construct_at(storage_ptr.get(), std::forward<A>(a)...);
    (void)storage_ptr.release();
    return UniquePtr<T>(ptr);
}

namespace detail {
// The deleting destructor of an abstract base may be emitted even when no
// provider-backed object is ever allocated. Bind the *explicit* deallocator
// from the matching class allocation path, not from the destructor's vtable.
// There is no fallback provider; ordinary new still requires both symbols.
using ClassDeallocator = void (*)(void*, std::size_t, std::size_t) noexcept;
inline constinit std::atomic<ClassDeallocator> g_pClassDeallocator{nullptr};
inline void bind_class_deallocator() noexcept {
    static const bool bound = [] {
        g_pClassDeallocator.store(&memory::deallocate, std::memory_order_release);
        return true;
    }();
    (void)bound;
}
inline void deallocate_class(void* ptr, std::size_t bytes, std::size_t alignment) noexcept {
    if (!ptr)
        return;
    const auto deallocate_ptr = g_pClassDeallocator.load(std::memory_order_acquire);
    if (!deallocate_ptr)
        std::terminate();
    deallocate_ptr(ptr, bytes, alignment);
}
} // namespace detail

// For types that must retain std::unique_ptr<T>'s ordinary deletion contract.
// Ordinary sized deletion supplies the size, including after constructor failure.
// Over-aligned constructor failure instead requires unsized aligned delete;
// retain the allocation size in a prefix so the provider receives a matched pair.
struct CAllocated {
    static void* operator new(std::size_t n) {
        detail::bind_class_deallocator();
        return memory::allocate(n, __STDCPP_DEFAULT_NEW_ALIGNMENT__);
    }
    static void operator delete(void* p_ptr, std::size_t n) noexcept {
        detail::deallocate_class(p_ptr, n, __STDCPP_DEFAULT_NEW_ALIGNMENT__);
    }
    static void* operator new(std::size_t n, std::align_val_t a) {
        auto alignment = static_cast<std::size_t>(a);
        if (n > std::numeric_limits<std::size_t>::max() - alignment) {
#if LO6RS_HAS_EXCEPTIONS
            throw std::bad_alloc();
#else
            std::terminate();
#endif
        }
        auto bytes = n + alignment;
        detail::bind_class_deallocator();
        auto base_ptr = static_cast<std::byte*>(memory::allocate(bytes, alignment));
        std::memcpy(base_ptr, &bytes, sizeof(bytes));
        return base_ptr + alignment;
    }
    static void operator delete(void* p_ptr, std::align_val_t a) noexcept {
        if (!p_ptr)
            return;
        auto alignment = static_cast<std::size_t>(a);
        auto base_ptr = static_cast<std::byte*>(p_ptr) - alignment;
        std::size_t bytes;
        std::memcpy(&bytes, base_ptr, sizeof(bytes));
        detail::deallocate_class(base_ptr, bytes, alignment);
    }
    static void* operator new(std::size_t, void* p_ptr) noexcept {
        return p_ptr;
    }
    static void operator delete(void*, void*) noexcept {}
    static void* operator new(std::size_t, std::align_val_t, void* p_ptr) noexcept {
        return p_ptr;
    }
    static void operator delete(void*, std::align_val_t, void*) noexcept {}
};
} // namespace lo6rs::memory

// Expand at global scope in exactly one translation unit; not in a header.
// Strong external definitions make missing/duplicate providers link errors.
#define LO6RS_DEFINE_DEFAULT_ALLOCATOR()                                                           \
    namespace lo6rs::memory {                                                                      \
    void* allocate(std::size_t bytes, std::size_t alignment, std::source_location) {               \
        return default_allocate(bytes, alignment);                                                 \
    }                                                                                              \
    void deallocate(void* p_ptr, std::size_t bytes, std::size_t alignment) noexcept {              \
        default_deallocate(p_ptr, bytes, alignment);                                               \
    }                                                                                              \
    }
