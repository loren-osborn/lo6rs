/** @file
 * @brief Type-erased list contract and registration lifetime.
 */
#pragma once
#include <lo6rs/reflection/type.hpp>
#include <algorithm>
#include <cstdint>

namespace lo6rs {
class CListBase;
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
class CListBase {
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
    virtual ~CListBase() {
        auto& v = detail::lists();
        v.erase(std::remove(v.begin(), v.end(), this), v.end());
    }
    const CName& name() const noexcept {
        return m_name;
    }
    virtual std::size_t size() const noexcept = 0;
    virtual std::vector<std::int32_t> ids() const = 0;
    virtual bool validId(std::int32_t) const noexcept = 0;
    virtual const CName& itemName(std::int32_t) const = 0;
    virtual const void* itemAddress(std::int32_t) const = 0;
    virtual const CType& elementType() const noexcept = 0;
    virtual std::int32_t findId(std::string_view, bool human_bool = false) const = 0;
    virtual bool editable() const noexcept {
        return false;
    }
    memory::any copyItem(std::int32_t id) const {
        return elementType().copyValue(itemAddress(id));
    }
    virtual std::int32_t insertValue(CName, const memory::any&) {
        throw std::logic_error("read-only list");
    }
    virtual void assignItem(std::int32_t, const memory::any&) {
        throw std::logic_error("read-only list");
    }
    virtual void eraseId(std::int32_t) {
        throw std::logic_error("read-only list");
    }
};
} // namespace lo6rs
