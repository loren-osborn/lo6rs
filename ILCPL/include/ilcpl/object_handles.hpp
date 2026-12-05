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

enum class ObjectOwnership { owned, borrowed, shared };
using ObjectId = std::uint64_t;

namespace object_detail {
struct Entry {
    ObjectId id;
    TypeId type;
    const void* address;
    ObjectOwnership ownership;
    std::shared_ptr<const void> owner;
};
// Single-threaded contract. Zero is reserved; exhaustion never reuses an ID.
inline ObjectId last_id = 0;
} // namespace object_detail

/// A retained native identity and access view. No address is exposed to scripts.
/// Copying a handle retains its entry; a const view cannot grant mutable access.
class ObjectHandle {
public:
    ObjectHandle() = default;
    [[nodiscard]] ObjectId id() const noexcept { return entry_ ? entry_->id : 0; }
    [[nodiscard]] std::optional<TypeId> type() const noexcept {
        return entry_ ? std::optional{entry_->type} : std::nullopt;
    }
    [[nodiscard]] explicit operator bool() const noexcept { return entry_ && entry_->address; }
    [[nodiscard]] bool is_const() const noexcept { return readonly_; }
    [[nodiscard]] std::optional<ObjectOwnership> ownership() const noexcept {
        return entry_ ? std::optional{entry_->ownership} : std::nullopt;
    }
    [[nodiscard]] ObjectHandle as_const() const noexcept { return ObjectHandle(entry_, true); }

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
        : entries_(resource) {}
    ObjectRegistry(const ObjectRegistry&) = delete;
    ObjectRegistry& operator=(const ObjectRegistry&) = delete;
    ~ObjectRegistry() {
        // Borrowed handles cannot remain usable after their registry disappears.
        for (const auto& entry : entries_)
            if (entry->ownership == ObjectOwnership::borrowed)
                entry->address = nullptr;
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
    /// The application must invalidate this entry before the object's lifetime ends.
    template <class T> [[nodiscard]] ObjectHandle borrow(T& object) {
        return expose(object, ObjectOwnership::borrowed, {});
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
        ~Execution() { if (--registry_.depth_ == 0) registry_.collect(); }
    private:
        friend class ObjectRegistry;
        explicit Execution(ObjectRegistry& registry) noexcept : registry_(registry) { ++registry_.depth_; }
        ObjectRegistry& registry_;
    };
    [[nodiscard]] Execution execution() noexcept { return Execution(*this); }

    /// Release registry-only entries. Never destroy during an active invocation.
    void collect() noexcept {
        if (depth_ || collecting_)
            return;
        collecting_ = true;
        // Remove an entry before invoking its destructor, which may itself release
        // other handles or interact with the registry.
        for (;;) {
            auto it = entries_.begin();
            while (it != entries_.end() && (it->use_count() != 1 ||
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
    [[nodiscard]] std::pmr::memory_resource* resource() const noexcept { return entries_.get_allocator().resource(); }
    template <class T> ObjectHandle expose(T& object, ObjectOwnership ownership, std::shared_ptr<const void> owner) {
        static_assert(std::is_object_v<T> && !std::is_volatile_v<T> && !std::is_array_v<T>);
        const auto address = static_cast<const void*>(std::addressof(object));
        const auto type = type_id<std::remove_const_t<T>>();
        for (const auto& entry : entries_) {
            if (entry->address != address || entry->type != type)
                continue;
            // A second ownership policy or unrelated shared control block cannot
            // silently change the original object's lifetime contract.
            if (entry->ownership != ownership || entry->owner.owner_before(owner) || owner.owner_before(entry->owner))
                return {};
            return ObjectHandle(entry, std::is_const_v<T>);
        }
        if (object_detail::last_id == std::numeric_limits<ObjectId>::max())
            return {};
        auto entry = std::allocate_shared<object_detail::Entry>(
            std::pmr::polymorphic_allocator<object_detail::Entry>(resource()),
            object_detail::Entry{++object_detail::last_id, type, address, ownership, std::move(owner)});
        entries_.push_back(entry);
        return ObjectHandle(std::move(entry), std::is_const_v<T>);
    }
    std::pmr::vector<std::shared_ptr<object_detail::Entry>> entries_;
    std::size_t depth_ = 0;
    bool collecting_ = false;
};

} // namespace ilcpl
