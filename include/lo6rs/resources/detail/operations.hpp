/** @file
 * @brief Checked retention arithmetic and resource operation scopes.
 */
#pragma once
#include <lo6rs/resources/list.hpp>
#include <utility>

namespace lo6rs::resources::catalog_detail {
inline thread_local const CResourceList* g_pActiveLoader = nullptr;
inline thread_local bool g_bActivePurge = false;
inline void check_not_purging() {
    if (g_bActivePurge)
        throw std::logic_error("resource operation during purge");
}
inline void check_mutation() {
    check_not_purging();
    if (g_pActiveLoader)
        throw std::logic_error("resource catalog mutation during loading");
}
struct CPurgingScope {
    CPurgingScope() {
        check_mutation();
        g_bActivePurge = true;
    }
    ~CPurgingScope() {
        g_bActivePurge = false;
    }
};
inline CResult<std::uint32_t> increment_count_impl(std::uint32_t count,
                                                   CCallStackDebugContext& ctx) {
    if (count >= DELETED_REFCOUNT - 1)
        LO6RS_FAIL(ctx, CError(ErrorCode::RESOURCE_RETENTION_OVERFLOW,
                               "resource reference overflow or deleted entry"));
    return count + 1;
}
inline CResult<std::uint32_t> decrement_count_impl(std::uint32_t count,
                                                   CCallStackDebugContext& ctx) {
    if (!count || count == DELETED_REFCOUNT)
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RESOURCE_OPERATION,
                               "resource reference underflow or deleted entry"));
    return count - 1;
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <class T> T legacy_retention_result(CResult<T> result) {
    if (auto* error_ptr = result.getError()) {
        switch (error_ptr->code()) {
        case ErrorCode::PROPERTY_RANGE_VIOLATION:
            throw std::out_of_range(error_ptr->what());
        case ErrorCode::RESOURCE_RETENTION_OVERFLOW:
            throw std::overflow_error(error_ptr->what());
        case ErrorCode::INVALID_RESOURCE_OPERATION:
            throw std::logic_error(error_ptr->what());
        default:
            break;
        }
    }
    return serialization::detail::legacy_result_value(std::move(result));
}
/// @exceptionsonly
inline std::uint32_t increment_count(std::uint32_t count) {
    CCallStackDebugContext ctx;
    return legacy_retention_result(increment_count_impl(count, ctx));
}
/// @exceptionsonly
inline std::uint32_t decrement_count(std::uint32_t count) {
    CCallStackDebugContext ctx;
    return legacy_retention_result(decrement_count_impl(count, ctx));
}
#endif
struct CLoadingScope {
    const CResourceList* m_pPrevious;
    explicit CLoadingScope(const CResourceList* list_ptr)
        : m_pPrevious(std::exchange(g_pActiveLoader, list_ptr)) {}
    ~CLoadingScope() {
        g_pActiveLoader = m_pPrevious;
    }
};
inline CResult<std::monostate> check_dependency_between_impl(const CResourceList& owner,
                                                             const CResourceList& target,
                                                             CCallStackDebugContext& ctx) {
    if (!owner.permits(target.tagType()) ||
        (owner.tagType() == target.tagType() && &owner != &target))
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RESOURCE_OPERATION,
                               "undeclared resource list dependency"));
    return std::monostate{};
}
inline CResult<std::monostate> check_dependency_impl(const CResourceList& target,
                                                     CCallStackDebugContext& ctx) {
    if (g_bActivePurge)
        LO6RS_FAIL(
            ctx, CError(ErrorCode::INVALID_RESOURCE_OPERATION, "resource operation during purge"));
    if (g_pActiveLoader)
        return check_dependency_between_impl(*g_pActiveLoader, target, ctx);
    return std::monostate{};
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline void check_dependency_between(const CResourceList& owner, const CResourceList& target) {
    CCallStackDebugContext ctx;
    (void)legacy_retention_result(check_dependency_between_impl(owner, target, ctx));
}
/// @exceptionsonly
inline void check_dependency(const CResourceList& target) {
    CCallStackDebugContext ctx;
    (void)legacy_retention_result(check_dependency_impl(target, ctx));
}
#endif
template <class... D> bool permits_tag(ilcpl::CTypeId t, CDependencies<D...>) noexcept {
    (void)t;
    return ((t == ilcpl::type_id<D>()) || ...);
}
} // namespace lo6rs::resources::catalog_detail
