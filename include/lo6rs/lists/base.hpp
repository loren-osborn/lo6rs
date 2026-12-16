/** @file
 * @brief Type-erased list contract and registration lifetime.
 */
#pragma once
#include <lo6rs/lists/virtual_list.hpp>
#include <algorithm>
#include <ilcpl/type_identity.hpp>
#include <cstdint>
#include <optional>

namespace lo6rs {
class CListBase;
struct CRetentionInfo {
    std::uint32_t m_count;
    bool m_bResident;
};
namespace detail {
inline auto& lists() {
    static memory::Vector<const CListBase*> v;
    return v;
}
} // namespace detail
inline const auto& list_registry() {
    return detail::lists();
}
/// A list may be globally published for legacy applications, or owned by an
/// independent asset environment without claiming a process-wide name.
enum class ListRegistration { GLOBAL, CONTEXT_LOCAL };
/// A type-erased view of a named list; its IDs belong to that list.
class CListBase : public CVirtualList {
    CName m_name;

protected:
    explicit CListBase(CName n, ListRegistration registration = ListRegistration::GLOBAL)
        : m_name(std::move(n)) {
        m_name.validate();
        if (registration == ListRegistration::CONTEXT_LOCAL)
            return;
        for (auto list_ptr : list_registry())
            if (list_ptr->name().m_programmatic == m_name.m_programmatic ||
                list_ptr->name().m_human == m_name.m_human)
                throw std::invalid_argument("duplicate list name");
        detail::lists().push_back(this);
    }

public:
    CListBase(const CListBase&) = delete;
    CListBase& operator=(const CListBase&) = delete;
    ~CListBase() override {
        auto& v = detail::lists();
        v.erase(std::remove(v.begin(), v.end(), this), v.end());
    }
    const CName& name() const noexcept {
        return m_name;
    }
    ListIndexSemantics indexSemantics() const noexcept override {
        return ListIndexSemantics::STABLE_SLOTS;
    }
    /// Retention information, when supported by this list.
    virtual std::optional<CRetentionInfo> retentionInfo(std::int32_t) const {
        return std::nullopt;
    }
    /// Exact ordinary named-list value/tag contract, not a native cast.
    virtual bool matchesNamedList(ilcpl::CTypeId, ilcpl::CTypeId) const noexcept {
        return false;
    }
    /// Checked named access is opt-in; legacy application lists are not silently
    /// invoked through their throwing virtual operations.
    virtual CResult<const CName*> itemNameImpl(std::int32_t, CCallStackDebugContext& ctx) const {
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "named list access not migrated"));
    }
    virtual CResult<std::int32_t> findIdImpl(std::string_view, bool,
                                             CCallStackDebugContext& ctx) const {
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "named list lookup not migrated"));
    }
    virtual const CName& itemName(std::int32_t) const = 0;
    virtual std::int32_t findId(std::string_view, bool human_bool = false) const = 0;
    virtual std::int32_t insertValue(CName, const memory::any&) {
        throw std::logic_error("read-only list");
    }
};
} // namespace lo6rs
