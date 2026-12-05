/** @file
 * @brief Retaining typed index and transactional owner-aware assignment.
 */
#pragma once
#include <lo6rs/resources/borrow.hpp>
#include <lo6rs/resources/list.hpp>
#include <exception>

namespace lo6rs::resources {
struct CSetResourceResult {
    std::int32_t index;
    bool success;
    std::exception_ptr error;
};
/// A counted index; construction and copying retain but do not load a payload.
/// Assignment is deliberately mediated by the owner-aware setter.
template <auto Accessor, bool Nullable = false, class OwnerTag = void> class CResourceIndex {
    using List = std::remove_reference_t<decltype(Accessor())>;
    static_assert(dependency_allowed<OwnerTag, typename List::tag>,
                  "undeclared resource list dependency");
    std::int32_t index_ = null_resource_index;
    static void retain(std::int32_t i) {
        if (i == null_resource_index) {
            if constexpr (!Nullable)
                throw std::invalid_argument("nonnullable resource index");
        } else
            Accessor().retain(i);
    }
    void release() noexcept {
        if (index_ != null_resource_index) {
            try {
                Accessor().release(index_);
            } catch (...) {
                std::terminate();
            }
        }
    }
    static auto& active_setters() {
        static thread_local memory::Vector<const CResourceIndex*> active_indices;
        return active_indices;
    }

public:
    static constexpr bool nullable = Nullable;
    static constexpr auto accessor = Accessor;
    using tag = typename List::tag;
    CResourceIndex() : CResourceIndex(Nullable ? null_resource_index : 0) {}
    explicit CResourceIndex(std::int32_t i) {
        retain(i);
        index_ = i;
    }
    CResourceIndex(const CResourceIndex& other) : CResourceIndex(other.index_) {}
    CResourceIndex(CResourceIndex&& other) noexcept
        : index_(std::exchange(other.index_, null_resource_index)) {}
    ~CResourceIndex() {
        release();
    }
    CResourceIndex& operator=(const CResourceIndex&) = delete;
    CResourceIndex& operator=(CResourceIndex&&) = delete;
    CResourceIndex& operator=(std::int32_t) = delete;
    std::int32_t index() const noexcept {
        return index_;
    }
    explicit operator bool() const noexcept {
        return index_ != null_resource_index;
    }
    const Name& name() const {
        return Accessor().item_name(index_);
    }
    decltype(auto) get() const {
        return Accessor().get(index_);
    }
    [[nodiscard]] CResourceBorrow<List> borrow() const {
        return CResourceBorrow<List>(Accessor(), index_);
    }
    decltype(auto) operator*() const {
        return get();
    }
    auto operator->() const {
        return &get();
    }
    /// Retain the new index before invoking the callback; keep the old index on failure.
    /// The callback may reject by throwing; its own external side effects are not rolled back.
    template <class Callback>
    CSetResourceResult try_set(std::int32_t next, Callback&& callback) noexcept {
        auto old = index_;
        auto& active_ = active_setters();
        bool retained = false, entered = false;
        try {
            if (old == next) {
                if (old == null_resource_index) {
                    if constexpr (!Nullable)
                        throw std::invalid_argument("nonnullable resource index");
                } else if (!Accessor().valid_id(old) || !Accessor().count(old))
                    throw std::logic_error("invalid old resource retention");
                return {old, true, {}};
            }
            if (std::find(active_.begin(), active_.end(), this) != active_.end())
                throw std::logic_error("reentrant resource setter");
            active_.push_back(this);
            entered = true;
            if (old != null_resource_index && (!Accessor().valid_id(old) || !Accessor().count(old)))
                throw std::logic_error("invalid old resource retention");
            retain(next);
            retained = next != null_resource_index;
            std::invoke(std::forward<Callback>(callback), std::as_const(*this), old, next);
            if (old != null_resource_index)
                Accessor().release(old);
            index_ = next;
            active_.pop_back();
            return {index_, true, {}};
        } catch (...) {
            auto error = std::current_exception();
            if (retained) {
                try {
                    Accessor().release(next);
                } catch (...) {
                    std::terminate();
                }
            }
            if (entered)
                active_.pop_back();
            return {old, false, error};
        }
    }
    template <auto A, bool N, class O, class Callback>
        requires(A == Accessor)
    CSetResourceResult try_set(const CResourceIndex<A, N, O>& next, Callback&& callback) noexcept {
        return try_set(next.index(), std::forward<Callback>(callback));
    }
};
inline std::int32_t require_resource_change(CSetResourceResult result) {
    if (!result.success)
        std::rethrow_exception(result.error);
    return result.index;
}
} // namespace lo6rs::resources
