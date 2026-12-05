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

enum class ObjectOwnership { owned, borrowed, shared, dependent, exclusive };
using ObjectId = std::uint64_t;

namespace object_detail {
// Only ordinary, public, unambiguous C++ base conversions are registrable.
template <class D, class B>
concept PublicBase =
    std::is_class_v<D> && std::is_class_v<B> && std::is_same_v<D, std::remove_cv_t<D>> &&
    std::is_same_v<B, std::remove_cv_t<B>> && !std::is_same_v<D, B> && std::is_base_of_v<B, D> &&
    std::is_convertible_v<D*, B*>;
struct BaseConversion {
    CTypeId source;
    CTypeId destination;
    const void* (*adjust)(const void*) noexcept;
};
using BaseConversions = std::pmr::vector<BaseConversion>;
struct Entry {
    ObjectId id;
    CTypeId type;
    const void* address;
    ObjectOwnership ownership;
    std::shared_ptr<const void> owner;
    std::shared_ptr<const BaseConversions> bases;
    bool mutable_access;
    std::shared_ptr<Entry> anchor;
};
inline bool alive(const Entry* entry) noexcept {
    for (; entry; entry = entry->anchor.get())
        if (!entry->address)
            return false;
    return true;
}
// Single-threaded contract. Zero is reserved; exhaustion never reuses an ID.
inline ObjectId last_id = 0;
} // namespace object_detail

/// A retained native identity and access view. No address is exposed to scripts.
/// Copying a handle retains its entry; a const view cannot grant mutable access.
class ObjectHandle {
public:
    ObjectHandle() = default;
    [[nodiscard]] ObjectId id() const noexcept {
        return entry_ ? entry_->id : 0;
    }
    [[nodiscard]] std::optional<CTypeId> type() const noexcept {
        return entry_ ? std::optional{entry_->type} : std::nullopt;
    }
    [[nodiscard]] explicit operator bool() const noexcept {
        return entry_ && object_detail::alive(entry_.get());
    }
    [[nodiscard]] bool is_const() const noexcept {
        return readonly_;
    }
    [[nodiscard]] std::optional<ObjectOwnership> ownership() const noexcept {
        return entry_ ? std::optional{entry_->ownership} : std::nullopt;
    }
    [[nodiscard]] ObjectHandle as_const() const noexcept {
        return ObjectHandle(entry_, true);
    }

    /// Exact-type access; the caller retains this handle throughout use.
    /// Borrowed objects additionally require the application's lifetime contract.
    template <class T> [[nodiscard]] T* get() const noexcept {
        static_assert(std::is_object_v<T> && !std::is_volatile_v<T>);
        if (!*this || entry_->type != type_id<std::remove_const_t<T>>() ||
            (readonly_ && !std::is_const_v<T>))
            return nullptr;
        if constexpr (std::is_const_v<T>)
            return static_cast<T*>(entry_->address);
        else
            return static_cast<T*>(const_cast<void*>(entry_->address));
    }
    /// Exact access or an explicitly registered public base conversion.
    /// The handle keeps the original object's identity and ownership.
    template <class T> [[nodiscard]] T* get_compatible() const noexcept {
        if (auto* exact = get<T>())
            return exact;
        if (!*this || (readonly_ && !std::is_const_v<T>))
            return nullptr;
        const auto target = type_id<std::remove_const_t<T>>();
        for (const auto& conversion : *entry_->bases) {
            if (conversion.source == entry_->type && conversion.destination == target) {
                const auto* address = conversion.adjust(entry_->address);
                if constexpr (std::is_const_v<T>)
                    return static_cast<T*>(address);
                else
                    return static_cast<T*>(const_cast<void*>(address));
            }
        }
        return nullptr;
    }

    /// Recover the original shared ownership control block with checked access.
    /// Owned, exclusive, borrowed and dependent handles cannot be promoted.
    template <class T> [[nodiscard]] std::shared_ptr<T> get_shared() const noexcept {
        static_assert(std::is_object_v<T> && !std::is_volatile_v<T> && !std::is_array_v<T>);
        if (!*this || entry_->ownership != ObjectOwnership::shared ||
            !entry_->owner.use_count())
            return {};
        if (auto* address = get_compatible<T>())
            return std::shared_ptr<T>(entry_->owner, address);
        return {};
    }

private:
    friend class ObjectRegistry;
    ObjectHandle(std::shared_ptr<object_detail::Entry> entry, bool readonly) noexcept
        : entry_(std::move(entry)), readonly_(readonly) {}
    std::shared_ptr<object_detail::Entry> entry_;
    bool readonly_ = false;
};

/// Single-threaded registry. Use a common registry for cooperating bindings.
/// The memory resource must outlive the registry and every retained handle.
class ObjectRegistry {
public:
    explicit ObjectRegistry(std::pmr::memory_resource* resource = std::pmr::get_default_resource())
        : entries_(resource),
          bases_(std::allocate_shared<object_detail::BaseConversions>(
              std::pmr::polymorphic_allocator<object_detail::BaseConversions>(resource))) {}
    ObjectRegistry(const ObjectRegistry&) = delete;
    ObjectRegistry& operator=(const ObjectRegistry&) = delete;
    ~ObjectRegistry() {
        // Borrowed handles cannot remain usable after their registry disappears.
        for (const auto& entry : entries_)
            if (entry->ownership == ObjectOwnership::borrowed)
                entry->address = nullptr;
    }

    /// Register a C++-checked base conversion for this registry. Duplicate
    /// registration is harmless, and existing handles see the new relationship.
    /// Register each desired (concrete source, base destination) pair explicitly.
    template <class D, class B>
        requires object_detail::PublicBase<D, B>
    void register_base() {
        for (const auto& conversion : *bases_)
            if (conversion.source == type_id<D>() && conversion.destination == type_id<B>())
                return;
        bases_->push_back(
            {type_id<D>(), type_id<B>(), [](const void* address) noexcept -> const void* {
                 return static_cast<const B*>(static_cast<const D*>(address));
             }});
    }

    template <class T, class... Args> [[nodiscard]] ObjectHandle make(Args&&... args) {
        static_assert(!std::is_const_v<T> && !std::is_volatile_v<T> && !std::is_array_v<T>);
        auto object = std::allocate_shared<T>(std::pmr::polymorphic_allocator<T>(resource()),
                                              std::forward<Args>(args)...);
        return expose(*object, ObjectOwnership::owned, object);
    }
    template <class T> [[nodiscard]] ObjectHandle share(const std::shared_ptr<T>& object) {
        if (!object)
            return {};
        return expose(*object, ObjectOwnership::shared, object);
    }
    /// Adopt a default-deleter unique pointer. A rejected registration leaves
    /// the caller's pointer intact; successful adoption retains the pointee.
    template <class T> [[nodiscard]] ObjectHandle adopt(std::unique_ptr<T>& source) {
        static_assert(std::is_object_v<T> && !std::is_const_v<T> && !std::is_volatile_v<T> &&
                      !std::is_array_v<T>);
        if (!source)
            return {};
        // Allocate an empty holder first so registration failure cannot consume
        // the source. The final transfer is non-throwing.
        auto holder = std::allocate_shared<std::unique_ptr<T>>(
            std::pmr::polymorphic_allocator<std::unique_ptr<T>>(resource()));
        auto handle = expose(*source, ObjectOwnership::exclusive, holder);
        if (handle)
            *holder = std::move(source);
        return handle;
    }
    /// Transfer exclusive ownership out at a quiescent execution boundary.
    /// All retained views of this identity (including dependent views) expire.
    template <class T>
    [[nodiscard]] std::unique_ptr<T> take_unique(const ObjectHandle& handle) noexcept {
        static_assert(std::is_object_v<T> && !std::is_const_v<T> && !std::is_volatile_v<T> &&
                      !std::is_array_v<T>);
        if (depth_ || collecting_ || !contains(handle) || handle.is_const() ||
            handle.type() != type_id<T>() || handle.ownership() != ObjectOwnership::exclusive)
            return {};
        auto& entry = *handle.entry_;
        // Only adopt<T> can create an exclusive entry, with this exact holder
        // type. The exact CTypeId check above excludes base-class extraction.
        auto* holder = const_cast<std::unique_ptr<T>*>(
            static_cast<const std::unique_ptr<T>*>(entry.owner.get()));
        entry.address = nullptr;
        auto result = std::move(*holder);
        entry.owner.reset();
        return result;
    }
    /// The application must invalidate this entry before the object's lifetime ends.
    template <class T> [[nodiscard]] ObjectHandle borrow(T& object) {
        return expose(object, ObjectOwnership::borrowed, {});
    }
    /// Recover a previously exposed exact-type object without inventing an
    /// ownership policy. A const-only registration cannot grant mutable access.
    template <class T> [[nodiscard]] ObjectHandle find_registered(T& object) const noexcept {
        const auto address = static_cast<const void*>(std::addressof(object));
        for (const auto& entry : entries_)
            if (entry->address == address && entry->type == type_id<std::remove_const_t<T>>() &&
                object_detail::alive(entry.get()) && (std::is_const_v<T> || entry->mutable_access))
                return ObjectHandle(entry, std::is_const_v<T>);
        return {};
    }
    /// Expose a stable subobject tied to a retained receiver. The application
    /// guarantees that its address remains valid while the receiver is alive.
    /// A borrowed receiver's invalidation invalidates all dependent views.
    template <class T> [[nodiscard]] ObjectHandle alias(const ObjectHandle& anchor, T& object) {
        if (!anchor || !contains(anchor))
            return {};
        if (anchor.template get<const std::remove_const_t<T>>() == std::addressof(object))
            return std::is_const_v<T> ? anchor.as_const() : anchor;
        const bool readonly = anchor.is_const() || std::is_const_v<T>;
        if (readonly)
            return expose(std::as_const(object), ObjectOwnership::dependent, {}, anchor.entry_);
        return expose(object, ObjectOwnership::dependent, {}, anchor.entry_);
    }
    [[nodiscard]] bool contains(const ObjectHandle& handle) const noexcept {
        if (!handle)
            return false;
        for (const auto& entry : entries_)
            if (entry == handle.entry_)
                return true;
        return false;
    }
    /// Invalidate all views of a borrowed object. Never destroys the object.
    bool invalidate(const ObjectHandle& handle) noexcept {
        if (!handle || handle.entry_->ownership != ObjectOwnership::borrowed)
            return false;
        for (const auto& entry : entries_) {
            if (entry == handle.entry_) {
                entry->address = nullptr;
                return true;
            }
        }
        return false;
    }

    /// Defer native destruction until the outermost execution has returned.
    class Execution {
    public:
        Execution(const Execution&) = delete;
        Execution& operator=(const Execution&) = delete;
        ~Execution() {
            if (--registry_.depth_ == 0)
                registry_.collect();
        }

    private:
        friend class ObjectRegistry;
        explicit Execution(ObjectRegistry& registry) noexcept : registry_(registry) {
            ++registry_.depth_;
        }
        ObjectRegistry& registry_;
    };
    [[nodiscard]] Execution execution() noexcept {
        return Execution(*this);
    }

    /// Release registry-only entries. Never destroy during an active invocation.
    void collect() noexcept {
        if (depth_ || collecting_)
            return;
        collecting_ = true;
        // Remove an entry before invoking its destructor, which may itself release
        // other handles or interact with the registry.
        for (;;) {
            auto it = entries_.begin();
            while (it != entries_.end() &&
                   (it->use_count() != 1 ||
                    ((*it)->ownership == ObjectOwnership::borrowed && (*it)->address)))
                ++it;
            if (it == entries_.end())
                break;
            auto entry = std::move(*it);
            entries_.erase(it);
            entry.reset();
            if (depth_)
                break;
        }
        collecting_ = false;
    }

private:
    [[nodiscard]] std::pmr::memory_resource* resource() const noexcept {
        return entries_.get_allocator().resource();
    }
    template <class T>
    ObjectHandle expose(T& object, ObjectOwnership ownership, std::shared_ptr<const void> owner,
                        std::shared_ptr<object_detail::Entry> anchor = {}) {
        static_assert(std::is_object_v<T> && !std::is_volatile_v<T> && !std::is_array_v<T>);
        const auto address = static_cast<const void*>(std::addressof(object));
        const auto type = type_id<std::remove_const_t<T>>();
        for (const auto& entry : entries_) {
            if (entry->address != address || entry->type != type ||
                !object_detail::alive(entry.get()))
                continue;
            // A second ownership policy or unrelated shared control block cannot
            // silently change the original object's lifetime contract.
            if (entry->ownership != ownership || entry->anchor != anchor ||
                entry->owner.owner_before(owner) || owner.owner_before(entry->owner))
                return {};
            entry->mutable_access = entry->mutable_access || !std::is_const_v<T>;
            return ObjectHandle(entry, std::is_const_v<T>);
        }
        if (object_detail::last_id == std::numeric_limits<ObjectId>::max())
            return {};
        auto entry = std::allocate_shared<object_detail::Entry>(
            std::pmr::polymorphic_allocator<object_detail::Entry>(resource()),
            object_detail::Entry{++object_detail::last_id, type, address, ownership,
                                 std::move(owner), bases_, !std::is_const_v<T>, std::move(anchor)});
        entries_.push_back(entry);
        return ObjectHandle(std::move(entry), std::is_const_v<T>);
    }
    std::pmr::vector<std::shared_ptr<object_detail::Entry>> entries_;
    std::shared_ptr<object_detail::BaseConversions> bases_;
    std::size_t depth_ = 0;
    bool collecting_ = false;
};

} // namespace ilcpl
