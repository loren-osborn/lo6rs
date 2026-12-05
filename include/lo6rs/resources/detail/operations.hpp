/** @file
 * @brief Checked retention arithmetic and resource operation scopes.
 */
#pragma once
#include <lo6rs/resources/list.hpp>
#include <utility>

namespace lo6rs::resources::catalog_detail {
inline thread_local const CResourceList* active_loader = nullptr;
inline thread_local bool active_purge = false;
inline void check_not_purging() {
    if (active_purge)
        throw std::logic_error("resource operation during purge");
}
inline void check_mutation() {
    check_not_purging();
    if (active_loader)
        throw std::logic_error("resource catalog mutation during loading");
}
struct CPurgingScope {
    CPurgingScope() {
        check_mutation();
        active_purge = true;
    }
    ~CPurgingScope() {
        active_purge = false;
    }
};
inline std::uint32_t increment_count(std::uint32_t count) {
    if (count >= DELETED_REFCOUNT - 1)
        throw std::overflow_error("resource reference overflow or deleted entry");
    return count + 1;
}
inline std::uint32_t decrement_count(std::uint32_t count) {
    if (!count || count == DELETED_REFCOUNT)
        throw std::logic_error("resource reference underflow or deleted entry");
    return count - 1;
}
struct CLoadingScope {
    const CResourceList* m_pPrevious;
    explicit CLoadingScope(const CResourceList* pList)
        : m_pPrevious(std::exchange(active_loader, pList)) {}
    ~CLoadingScope() {
        active_loader = m_pPrevious;
    }
};
inline void check_dependency_between(const CResourceList& owner, const CResourceList& target) {
    if (!owner.permits(target.tagType()) ||
        (owner.tagType() == target.tagType() && &owner != &target))
        throw std::logic_error("undeclared resource list dependency");
}
inline void check_dependency(const CResourceList& target) {
    check_not_purging();
    if (active_loader)
        check_dependency_between(*active_loader, target);
}
template <class... D> bool permits_tag(std::type_index t, CDependencies<D...>) noexcept {
    (void)t;
    return ((t == typeid(D)) || ...);
}
} // namespace lo6rs::resources::catalog_detail
