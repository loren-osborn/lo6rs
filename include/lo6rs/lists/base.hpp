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
/// A registered, type-erased view of a named list; its IDs belong to that list.
class CListBase {
    CName m_name;

protected:
    explicit CListBase(CName n) : m_name(std::move(n)) {
        m_name.validate();
        for (auto pP : list_registry())
            if (pP->name().programmatic == m_name.programmatic || pP->name().human == m_name.human)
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
    virtual bool valid_id(std::int32_t) const noexcept = 0;
    virtual const CName& item_name(std::int32_t) const = 0;
    virtual const void* item_address(std::int32_t) const = 0;
    virtual const CType& elementType() const noexcept = 0;
    virtual std::int32_t find_id(std::string_view, bool human = false) const = 0;
    virtual bool editable() const noexcept {
        return false;
    }
    memory::any copy_item(std::int32_t id) const {
        return elementType().copyValue(item_address(id));
    }
    virtual std::int32_t insert_value(CName, const memory::any&) {
        throw std::logic_error("read-only list");
    }
    virtual void assign_item(std::int32_t, const memory::any&) {
        throw std::logic_error("read-only list");
    }
    virtual void erase_id(std::int32_t) {
        throw std::logic_error("read-only list");
    }
};
} // namespace lo6rs
