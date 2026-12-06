/** @file
 * @brief Retaining typed index and transactional owner-aware assignment.
 */
#pragma once
#include <lo6rs/resources/borrow.hpp>
#include <lo6rs/resources/list.hpp>
#include <exception>

namespace lo6rs::resources {
struct CSetResourceResult {
    std::int32_t m_index;
    bool m_bSuccess;
    std::exception_ptr m_error;
};
/// A counted index; construction and copying retain but do not load a payload.
/// Assignment is deliberately mediated by the owner-aware setter.
template <auto Accessor, bool Nullable = false, class OwnerTag = void> class CResourceIndex {
    using List = std::remove_reference_t<decltype(Accessor())>;
    static_assert(dependency_allowed<OwnerTag, typename List::TagType>,
                  "undeclared resource list dependency");
    std::int32_t m_index = NULL_RESOURCE_INDEX;
    static void retain(std::int32_t i) {
        if (i == NULL_RESOURCE_INDEX) {
            if constexpr (!Nullable)
                throw std::invalid_argument("nonnullable resource index");
        } else
            Accessor().retain(i);
    }
    void release() noexcept {
        if (m_index != NULL_RESOURCE_INDEX) {
            try {
                Accessor().release(m_index);
            } catch (...) {
                std::terminate();
            }
        }
    }
    static auto& activeSetters() {
        static thread_local memory::Vector<const CResourceIndex*> active_indices;
        return active_indices;
    }

public:
    static constexpr bool NULLABLE = Nullable;
    static constexpr auto ACCESSOR = Accessor;
    using TagType = typename List::TagType;
    CResourceIndex() : CResourceIndex(Nullable ? NULL_RESOURCE_INDEX : 0) {}
    explicit CResourceIndex(std::int32_t i) {
        retain(i);
        m_index = i;
    }
    CResourceIndex(const CResourceIndex& other) : CResourceIndex(other.m_index) {}
    CResourceIndex(CResourceIndex&& other) noexcept
        : m_index(std::exchange(other.m_index, NULL_RESOURCE_INDEX)) {}
    ~CResourceIndex() {
        release();
    }
    CResourceIndex& operator=(const CResourceIndex&) = delete;
    CResourceIndex& operator=(CResourceIndex&&) = delete;
    CResourceIndex& operator=(std::int32_t) = delete;
    std::int32_t index() const noexcept {
        return m_index;
    }
    explicit operator bool() const noexcept {
        return m_index != NULL_RESOURCE_INDEX;
    }
    const CName& name() const {
        return Accessor().itemName(m_index);
    }
    decltype(auto) get() const {
        return Accessor().get(m_index);
    }
    [[nodiscard]] CResourceBorrow<List> borrow() const {
        return CResourceBorrow<List>(Accessor(), m_index);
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
    CSetResourceResult trySet(std::int32_t next, Callback&& callback) noexcept {
        auto old = m_index;
        auto& active_indices = activeSetters();
        bool retained_bool = false, entered_bool = false;
        try {
            if (old == next) {
                if (old == NULL_RESOURCE_INDEX) {
                    if constexpr (!Nullable)
                        throw std::invalid_argument("nonnullable resource index");
                } else if (!Accessor().validId(old) || !Accessor().count(old))
                    throw std::logic_error("invalid old resource retention");
                return {old, true, {}};
            }
            if (std::find(active_indices.begin(), active_indices.end(), this) !=
                active_indices.end())
                throw std::logic_error("reentrant resource setter");
            active_indices.push_back(this);
            entered_bool = true;
            if (old != NULL_RESOURCE_INDEX && (!Accessor().validId(old) || !Accessor().count(old)))
                throw std::logic_error("invalid old resource retention");
            retain(next);
            retained_bool = next != NULL_RESOURCE_INDEX;
            std::invoke(std::forward<Callback>(callback), std::as_const(*this), old, next);
            if (old != NULL_RESOURCE_INDEX)
                Accessor().release(old);
            m_index = next;
            active_indices.pop_back();
            return {m_index, true, {}};
        } catch (...) {
            auto error = std::current_exception();
            if (retained_bool) {
                try {
                    Accessor().release(next);
                } catch (...) {
                    std::terminate();
                }
            }
            if (entered_bool)
                active_indices.pop_back();
            return {old, false, error};
        }
    }
    template <auto A, bool N, class O, class Callback>
        requires(A == Accessor)
    CSetResourceResult trySet(const CResourceIndex<A, N, O>& next, Callback&& callback) noexcept {
        return trySet(next.index(), std::forward<Callback>(callback));
    }
};
inline std::int32_t require_resource_change(CSetResourceResult result) {
    if (!result.m_bSuccess)
        std::rethrow_exception(result.m_error);
    return result.m_index;
}
} // namespace lo6rs::resources
