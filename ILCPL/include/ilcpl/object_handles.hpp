#pragma once

#include <ilcpl/type_identity.hpp>

#include <cstdint>
#include <limits>
#include <memory>
#include <memory_resource>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

namespace ilcpl {

enum class ObjectOwnership { OWNED, BORROWED, SHARED, DEPENDENT, EXCLUSIVE };
using ObjectId = std::uint64_t;

namespace object_detail {
// Only ordinary, public, unambiguous C++ base conversions are registrable.
template <class D, class B>
concept PublicBase =
    std::is_class_v<D> && std::is_class_v<B> && std::is_same_v<D, std::remove_cv_t<D>> &&
    std::is_same_v<B, std::remove_cv_t<B>> && !std::is_same_v<D, B> && std::is_base_of_v<B, D> &&
    std::is_convertible_v<D*, B*>;
struct CBaseConversion {
    CTypeId m_source;
    CTypeId m_destination;
    const void* (*m_pAdjust)(const void*) noexcept;
};
using BaseConversions = std::pmr::vector<CBaseConversion>;
struct CEntry {
    ObjectId m_id;
    CTypeId m_type;
    const void* m_pAddress;
    ObjectOwnership m_ownership;
    std::shared_ptr<const void> m_pOwner;
    std::shared_ptr<const BaseConversions> m_pBases;
    bool m_bMutableAccess;
    std::shared_ptr<CEntry> m_pAnchor;
    // Optional external lifetime sentinel. Retaining an entry never retains it.
    std::optional<std::weak_ptr<const void>> m_lifetime;
};
inline bool alive(const CEntry* entry_ptr) noexcept {
    for (; entry_ptr; entry_ptr = entry_ptr->m_pAnchor.get())
        if (!entry_ptr->m_pAddress || (entry_ptr->m_lifetime && entry_ptr->m_lifetime->expired()))
            return false;
    return true;
}
// Single-threaded contract. Zero is reserved; exhaustion never reuses an ID.
inline ObjectId g_lastId = 0;
} // namespace object_detail

/// A retained native identity and access view. No address is exposed to scripts.
/// Copying a handle retains its entry; a const view cannot grant mutable access.
class CObjectHandle {
public:
    CObjectHandle() = default;
    [[nodiscard]] ObjectId id() const noexcept {
        return m_pEntry ? m_pEntry->m_id : 0;
    }
    [[nodiscard]] std::optional<CTypeId> type() const noexcept {
        return m_pEntry ? std::optional{m_pEntry->m_type} : std::nullopt;
    }
    [[nodiscard]] explicit operator bool() const noexcept {
        return m_pEntry && object_detail::alive(m_pEntry.get());
    }
    [[nodiscard]] bool isConst() const noexcept {
        return m_bReadonly;
    }
    [[nodiscard]] std::optional<ObjectOwnership> ownership() const noexcept {
        return m_pEntry ? std::optional{m_pEntry->m_ownership} : std::nullopt;
    }
    [[nodiscard]] CObjectHandle asConst() const noexcept {
        return CObjectHandle(m_pEntry, true);
    }

    /// Exact-type access; the caller retains this handle throughout use.
    /// Borrowed objects additionally require the application's lifetime contract.
    template <class T> [[nodiscard]] T* get() const noexcept {
        static_assert(std::is_object_v<T> && !std::is_volatile_v<T>);
        if (!*this || m_pEntry->m_type != type_id<std::remove_const_t<T>>() ||
            (m_bReadonly && !std::is_const_v<T>))
            return nullptr;
        if constexpr (std::is_const_v<T>)
            return static_cast<T*>(m_pEntry->m_pAddress);
        else
            return static_cast<T*>(const_cast<void*>(m_pEntry->m_pAddress));
    }
    /// Exact access or an explicitly registered public base conversion.
    /// The handle keeps the original object's identity and ownership.
    template <class T> [[nodiscard]] T* getCompatible() const noexcept {
        if (auto* exact_ptr = get<T>())
            return exact_ptr;
        if (!*this || (m_bReadonly && !std::is_const_v<T>))
            return nullptr;
        const auto target = type_id<std::remove_const_t<T>>();
        for (const auto& conversion : *m_pEntry->m_pBases) {
            if (conversion.m_source == m_pEntry->m_type && conversion.m_destination == target) {
                const auto* address_ptr = conversion.m_pAdjust(m_pEntry->m_pAddress);
                if constexpr (std::is_const_v<T>)
                    return static_cast<T*>(address_ptr);
                else
                    return static_cast<T*>(const_cast<void*>(address_ptr));
            }
        }
        return nullptr;
    }

    /// Recover the original shared ownership control block with checked access.
    /// Owned, exclusive, borrowed and dependent handles cannot be promoted.
    template <class T> [[nodiscard]] std::shared_ptr<T> getShared() const noexcept {
        static_assert(std::is_object_v<T> && !std::is_volatile_v<T> && !std::is_array_v<T>);
        if (!*this || m_pEntry->m_ownership != ObjectOwnership::SHARED ||
            !m_pEntry->m_pOwner.use_count())
            return {};
        if (auto* address_ptr = getCompatible<T>())
            return std::shared_ptr<T>(m_pEntry->m_pOwner, address_ptr);
        return {};
    }

private:
    friend class CObjectRegistry;
    CObjectHandle(std::shared_ptr<object_detail::CEntry> entry_ptr, bool readonly_bool) noexcept
        : m_pEntry(std::move(entry_ptr)), m_bReadonly(readonly_bool) {}
    std::shared_ptr<object_detail::CEntry> m_pEntry;
    bool m_bReadonly = false;
};

/// Single-threaded registry. Use a common registry for cooperating bindings.
/// The memory resource must outlive the registry and every retained handle.
class CObjectRegistry {
public:
    explicit CObjectRegistry(
        std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource())
        : m_entries(resource_ptr),
          m_pBases(std::allocate_shared<object_detail::BaseConversions>(
              std::pmr::polymorphic_allocator<object_detail::BaseConversions>(resource_ptr))) {}
    CObjectRegistry(const CObjectRegistry&) = delete;
    CObjectRegistry& operator=(const CObjectRegistry&) = delete;
    ~CObjectRegistry() {
        // Borrowed handles cannot remain usable after their registry disappears.
        for (const auto& entry : m_entries)
            if (entry->m_ownership == ObjectOwnership::BORROWED)
                entry->m_pAddress = nullptr;
    }

    /// Register a C++-checked base conversion for this registry. Duplicate
    /// registration is harmless, and existing handles see the new relationship.
    /// Register each desired (concrete source, base destination) pair explicitly.
    template <class D, class B>
        requires object_detail::PublicBase<D, B>
    void registerBase() {
        for (const auto& conversion : *m_pBases)
            if (conversion.m_source == type_id<D>() && conversion.m_destination == type_id<B>())
                return;
        m_pBases->push_back(
            {type_id<D>(), type_id<B>(), [](const void* address_ptr) noexcept -> const void* {
                 return static_cast<const B*>(static_cast<const D*>(address_ptr));
             }});
    }

    template <class T, class... Args> [[nodiscard]] CObjectHandle make(Args&&... args) {
        static_assert(!std::is_const_v<T> && !std::is_volatile_v<T> && !std::is_array_v<T>);
        auto object = std::allocate_shared<T>(std::pmr::polymorphic_allocator<T>(resource()),
                                              std::forward<Args>(args)...);
        return expose(*object, ObjectOwnership::OWNED, object);
    }
    template <class T> [[nodiscard]] CObjectHandle share(const std::shared_ptr<T>& object) {
        if (!object)
            return {};
        return expose(*object, ObjectOwnership::SHARED, object);
    }
    /// Adopt a default-deleter unique pointer. A rejected registration leaves
    /// the caller's pointer intact; successful adoption retains the pointee.
    template <class T> [[nodiscard]] CObjectHandle adopt(std::unique_ptr<T>& source) {
        static_assert(std::is_object_v<T> && !std::is_const_v<T> && !std::is_volatile_v<T> &&
                      !std::is_array_v<T>);
        if (!source)
            return {};
        // Allocate an empty holder first so registration failure cannot consume
        // the source. The final transfer is non-throwing.
        auto holder = std::allocate_shared<std::unique_ptr<T>>(
            std::pmr::polymorphic_allocator<std::unique_ptr<T>>(resource()));
        auto handle = expose(*source, ObjectOwnership::EXCLUSIVE, holder);
        if (handle)
            *holder = std::move(source);
        return handle;
    }
    /// Transfer exclusive ownership out at a quiescent execution boundary.
    /// All retained views of this identity (including dependent views) expire.
    template <class T>
    [[nodiscard]] std::unique_ptr<T> takeUnique(const CObjectHandle& handle) noexcept {
        static_assert(std::is_object_v<T> && !std::is_const_v<T> && !std::is_volatile_v<T> &&
                      !std::is_array_v<T>);
        if (m_depth || m_bCollecting || !contains(handle) || handle.isConst() ||
            handle.type() != type_id<T>() || handle.ownership() != ObjectOwnership::EXCLUSIVE)
            return {};
        auto& entry = *handle.m_pEntry;
        // Only adopt<T> can create an exclusive entry, with this exact holder
        // type. The exact CTypeId check above excludes base-class extraction.
        auto* holder_ptr = const_cast<std::unique_ptr<T>*>(
            static_cast<const std::unique_ptr<T>*>(entry.m_pOwner.get()));
        entry.m_pAddress = nullptr;
        auto result = std::move(*holder_ptr);
        entry.m_pOwner.reset();
        return result;
    }
    /// The application must invalidate this entry before the object's lifetime ends.
    template <class T> [[nodiscard]] CObjectHandle borrow(T& object) {
        return expose(object, ObjectOwnership::BORROWED, {});
    }
    /// Borrow an object whose application owns a separate lifetime sentinel.
    /// The sentinel must expire no later than the object becomes inaccessible.
    /// As with ordinary borrowed handles, use is single-threaded. An expired
    /// guard never revalidates, even if another object reuses the same address.
    template <class T>
    [[nodiscard]] CObjectHandle borrowGuarded(T& object, std::weak_ptr<const void> lifetime) {
        if (lifetime.expired())
            return {};
        return expose(object, ObjectOwnership::BORROWED, {}, {}, std::move(lifetime));
    }
    /// Recover a previously exposed exact-type object without inventing an
    /// ownership policy. A const-only registration cannot grant mutable access.
    template <class T> [[nodiscard]] CObjectHandle findRegistered(T& object) const noexcept {
        const auto address_ptr = static_cast<const void*>(std::addressof(object));
        for (const auto& entry : m_entries)
            if (entry->m_pAddress == address_ptr &&
                entry->m_type == type_id<std::remove_const_t<T>>() &&
                object_detail::alive(entry.get()) &&
                (std::is_const_v<T> || entry->m_bMutableAccess))
                return CObjectHandle(entry, std::is_const_v<T>);
        return {};
    }
    /// Expose a stable subobject tied to a retained receiver. The application
    /// guarantees that its address remains valid while the receiver is alive.
    /// A borrowed receiver's invalidation invalidates all dependent views.
    template <class T> [[nodiscard]] CObjectHandle alias(const CObjectHandle& anchor, T& object) {
        if (!anchor || !contains(anchor))
            return {};
        if (anchor.template get<const std::remove_const_t<T>>() == std::addressof(object))
            return std::is_const_v<T> ? anchor.asConst() : anchor;
        const bool readonly_bool = anchor.isConst() || std::is_const_v<T>;
        if (readonly_bool)
            return expose(std::as_const(object), ObjectOwnership::DEPENDENT, {}, anchor.m_pEntry);
        return expose(object, ObjectOwnership::DEPENDENT, {}, anchor.m_pEntry);
    }
    [[nodiscard]] bool contains(const CObjectHandle& handle) const noexcept {
        if (!handle)
            return false;
        for (const auto& entry : m_entries)
            if (entry == handle.m_pEntry)
                return true;
        return false;
    }
    /// Invalidate all views of a borrowed object. Never destroys the object.
    bool invalidate(const CObjectHandle& handle) noexcept {
        if (!handle || handle.m_pEntry->m_ownership != ObjectOwnership::BORROWED)
            return false;
        for (const auto& entry : m_entries) {
            if (entry == handle.m_pEntry) {
                entry->m_pAddress = nullptr;
                return true;
            }
        }
        return false;
    }

    /// Defer native destruction until the outermost execution has returned.
    class CExecution {
    public:
        CExecution(const CExecution&) = delete;
        CExecution& operator=(const CExecution&) = delete;
        ~CExecution() {
            if (--m_registry.m_depth == 0)
                m_registry.collect();
        }

    private:
        friend class CObjectRegistry;
        explicit CExecution(CObjectRegistry& registry) noexcept : m_registry(registry) {
            ++m_registry.m_depth;
        }
        CObjectRegistry& m_registry;
    };
    [[nodiscard]] CExecution execution() noexcept {
        return CExecution(*this);
    }

    /// Release registry-only entries. Never destroy during an active invocation.
    void collect() noexcept {
        if (m_depth || m_bCollecting)
            return;
        m_bCollecting = true;
        // Remove an entry before invoking its destructor, which may itself release
        // other handles or interact with the registry.
        for (;;) {
            auto it = m_entries.begin();
            while (it != m_entries.end() &&
                   (it->use_count() != 1 || ((*it)->m_ownership == ObjectOwnership::BORROWED &&
                                             object_detail::alive(it->get()))))
                ++it;
            if (it == m_entries.end())
                break;
            auto entry_ptr = std::move(*it);
            m_entries.erase(it);
            entry_ptr.reset();
            if (m_depth)
                break;
        }
        m_bCollecting = false;
    }

private:
    [[nodiscard]] std::pmr::memory_resource* resource() const noexcept {
        return m_entries.get_allocator().resource();
    }
    template <class T>
    CObjectHandle expose(T& object, ObjectOwnership ownership,
                         std::shared_ptr<const void> owner_ptr,
                         std::shared_ptr<object_detail::CEntry> anchor_ptr = {},
                         std::optional<std::weak_ptr<const void>> lifetime = {}) {
        static_assert(std::is_object_v<T> && !std::is_volatile_v<T> && !std::is_array_v<T>);
        const auto address_ptr = static_cast<const void*>(std::addressof(object));
        const auto type = type_id<std::remove_const_t<T>>();
        for (const auto& entry : m_entries) {
            if (entry->m_pAddress != address_ptr || entry->m_type != type ||
                !object_detail::alive(entry.get()))
                continue;
            // A second ownership policy or unrelated shared control block cannot
            // silently change the original object's lifetime contract.
            if (entry->m_ownership != ownership || entry->m_pAnchor != anchor_ptr ||
                entry->m_pOwner.owner_before(owner_ptr) ||
                owner_ptr.owner_before(entry->m_pOwner) ||
                entry->m_lifetime.has_value() != lifetime.has_value() ||
                (lifetime && (entry->m_lifetime->owner_before(*lifetime) ||
                              lifetime->owner_before(*entry->m_lifetime))))
                return {};
            entry->m_bMutableAccess = entry->m_bMutableAccess || !std::is_const_v<T>;
            return CObjectHandle(entry, std::is_const_v<T>);
        }
        if (object_detail::g_lastId == std::numeric_limits<ObjectId>::max())
            return {};
        auto entry_ptr = std::allocate_shared<object_detail::CEntry>(
            std::pmr::polymorphic_allocator<object_detail::CEntry>(resource()),
            object_detail::CEntry{++object_detail::g_lastId, type, address_ptr, ownership,
                                  std::move(owner_ptr), m_pBases, !std::is_const_v<T>,
                                  std::move(anchor_ptr), std::move(lifetime)});
        m_entries.push_back(entry_ptr);
        return CObjectHandle(std::move(entry_ptr), std::is_const_v<T>);
    }
    std::pmr::vector<std::shared_ptr<object_detail::CEntry>> m_entries;
    std::shared_ptr<object_detail::BaseConversions> m_pBases;
    std::size_t m_depth = 0;
    bool m_bCollecting = false;
};

} // namespace ilcpl
