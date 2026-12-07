/** @file
 * @brief Retaining typed index and transactional owner-aware assignment.
 */
#pragma once
#include <lo6rs/resources/borrow.hpp>
#include <lo6rs/resources/list.hpp>
#include <lo6rs/formats/catalog_bindings.hpp>
#include <exception>

namespace lo6rs::resources {
struct CSetResourceResult {
    std::int32_t m_index;
    bool m_bSuccess;
    std::exception_ptr m_error;
};
/// A counted index; construction and copying retain but do not load a payload.
/// A contextual index retains its catalog identity and lifetime independently
/// of the active serialization environment. Legacy catalogs remain borrowed.
template <auto Accessor, bool Nullable = false, class OwnerTag = void> class CResourceIndex {
    using List = std::remove_reference_t<decltype(Accessor())>;
    static_assert(dependency_allowed<OwnerTag, typename List::TagType>,
                  "undeclared resource list dependency");
    template <auto, bool, class> friend class CResourceIndex;
    std::shared_ptr<List> m_pOwner;
    List* m_pList = nullptr;
    std::int32_t m_index = NULL_RESOURCE_INDEX;
    static void retain(List* list_ptr, std::int32_t i) {
        if (i == NULL_RESOURCE_INDEX) {
            if constexpr (!Nullable)
                throw std::invalid_argument("nonnullable resource index");
        } else
            list_ptr->retain(i);
    }
    void release() noexcept {
        if (m_index != NULL_RESOURCE_INDEX) {
            try {
                m_pList->release(m_index);
            } catch (...) {
                std::terminate();
            }
        }
    }
    static auto& activeSetters() {
        static thread_local memory::Vector<const CResourceIndex*> active_indices;
        return active_indices;
    }
    CResourceIndex(std::int32_t i, std::shared_ptr<List> owner_ptr, List* list_ptr)
        : m_pOwner(std::move(owner_ptr)), m_pList(list_ptr) {
        if (m_pOwner)
            m_pList = m_pOwner.get();
        if (i != NULL_RESOURCE_INDEX && !m_pList)
            m_pList = &Accessor();
        retain(m_pList, i);
        m_index = i;
    }
    template <class Callback>
    CSetResourceResult change(std::int32_t next, std::shared_ptr<List> next_owner_ptr,
                              List* next_list_ptr, Callback&& callback) noexcept {
        const auto old = m_index;
        auto& active_indices = activeSetters();
        bool retained_bool = false, entered_bool = false;
        try {
            if (next != NULL_RESOURCE_INDEX && !next_list_ptr)
                next_list_ptr = &Accessor();
            if (!next_owner_ptr && next_list_ptr == m_pList)
                next_owner_ptr = m_pOwner;
            if (old == next && m_pList == next_list_ptr) {
                if (old == NULL_RESOURCE_INDEX) {
                    if constexpr (!Nullable)
                        throw std::invalid_argument("nonnullable resource index");
                } else if (!m_pList->validId(old) || !m_pList->count(old))
                    throw std::logic_error("invalid old resource retention");
                // Upgrade borrowed ownership if an explicit contextual value
                // identifies the very same catalog and slot.
                if (next_owner_ptr)
                    m_pOwner = std::move(next_owner_ptr);
                return {old, true, {}};
            }
            if (std::find(active_indices.begin(), active_indices.end(), this) !=
                active_indices.end())
                throw std::logic_error("reentrant resource setter");
            active_indices.push_back(this);
            entered_bool = true;
            if (old != NULL_RESOURCE_INDEX && (!m_pList->validId(old) || !m_pList->count(old)))
                throw std::logic_error("invalid old resource retention");
            retain(next_list_ptr, next);
            retained_bool = next != NULL_RESOURCE_INDEX;
            std::invoke(std::forward<Callback>(callback), std::as_const(*this), old, next);
            if (old != NULL_RESOURCE_INDEX)
                m_pList->release(old);
            m_index = next;
            m_pList = next_list_ptr;
            m_pOwner = std::move(next_owner_ptr);
            active_indices.pop_back();
            return {m_index, true, {}};
        } catch (...) {
            auto error = std::current_exception();
            if (retained_bool) {
                try {
                    next_list_ptr->release(next);
                } catch (...) {
                    std::terminate();
                }
            }
            if (entered_bool)
                active_indices.pop_back();
            return {old, false, error};
        }
    }

public:
    static constexpr bool NULLABLE = Nullable;
    static constexpr auto ACCESSOR = Accessor;
    using TagType = typename List::TagType;
    using CatalogType = List;
    CResourceIndex() : CResourceIndex(Nullable ? NULL_RESOURCE_INDEX : 0) {}
    explicit CResourceIndex(std::int32_t i)
        : CResourceIndex(i, serialization::detail::construction_catalog<List>(), nullptr) {}
    /// Explicit catalog binding; a null owner selects the native accessor.
    CResourceIndex(std::int32_t i, std::shared_ptr<List> owner_ptr)
        : CResourceIndex(i, std::move(owner_ptr), nullptr) {}
    CResourceIndex(const CResourceIndex& other)
        : CResourceIndex(other.m_index, other.m_pOwner, other.m_pList) {}
    CResourceIndex(CResourceIndex&& other) noexcept
        : m_pOwner(std::move(other.m_pOwner)), m_pList(std::exchange(other.m_pList, nullptr)),
          m_index(std::exchange(other.m_index, NULL_RESOURCE_INDEX)) {}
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
    List& catalog() const {
        return m_pList ? *m_pList : Accessor();
    }
    const std::shared_ptr<List>& catalogOwner() const noexcept {
        return m_pOwner;
    }
    /// Build another index in this value's catalog (including a bound null).
    CResourceIndex withIndex(std::int32_t i) const {
        return CResourceIndex(i, m_pOwner, &catalog());
    }
    const CName& name() const {
        return catalog().itemName(m_index);
    }
    decltype(auto) get() const {
        return catalog().get(m_index);
    }
    [[nodiscard]] CResourceBorrow<List> borrow() const {
        return CResourceBorrow<List>(catalog(), m_index, m_pOwner);
    }
    decltype(auto) operator*() const {
        return get();
    }
    auto operator->() const {
        return &get();
    }
    /// A raw positional change stays within this index's catalog.
    template <class Callback>
    CSetResourceResult trySet(std::int32_t next, Callback&& callback) noexcept {
        return change(next, m_pOwner, m_pList, std::forward<Callback>(callback));
    }
    /// A typed assignment explicitly transfers the source catalog identity.
    /// Retain before invoking the callback; release only after success.
    template <auto A, bool N, class O, class Callback>
        requires(A == Accessor)
    CSetResourceResult trySet(const CResourceIndex<A, N, O>& next, Callback&& callback) noexcept {
        return change(next.index(), next.m_pOwner, next.m_pList, std::forward<Callback>(callback));
    }
};
inline std::int32_t require_resource_change(CSetResourceResult result) {
    if (!result.m_bSuccess)
        std::rethrow_exception(result.m_error);
    return result.m_index;
}
} // namespace lo6rs::resources
