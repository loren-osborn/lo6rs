/** @file
 * @brief Read-only registry adapters and built-in list publication.
 */
#pragma once
#include <lo6rs/resources/class_catalog.hpp>
#include <lo6rs/reflection/native_type.hpp>
#include <climits>

namespace lo6rs {
// Read-only registry adapters. Their IDs are enumeration positions, not
// persistent reference identities; clients must not retain addresses across
// registration or removal of another list.
template <class T, class Source> class CRegistryList final : public CListBase {
    TypedType<const T*> m_pElement = value_type<const T*>();
    const auto& entries() const {
        return Source::entries();
    }

public:
    explicit CRegistryList(CName n) : CListBase(std::move(n)) {}
    std::size_t size() const noexcept override {
        return entries().size();
    }
    bool valid_id(std::int32_t id) const noexcept override {
        return id >= 0 && static_cast<std::size_t>(id) < size();
    }
    std::vector<std::int32_t> ids() const override {
        std::vector<std::int32_t> out;
        if (size() > static_cast<std::size_t>(INT32_MAX))
            throw std::overflow_error("registry too large");
        for (std::size_t i = 0; i < size(); ++i)
            out.push_back(static_cast<std::int32_t>(i));
        return out;
    }
    const CName& item_name(std::int32_t id) const override {
        if (!valid_id(id))
            throw std::out_of_range("registry index");
        return entries()[static_cast<std::size_t>(id)]->name();
    }
    const void* item_address(std::int32_t id) const override {
        if (!valid_id(id))
            throw std::out_of_range("registry index");
        return &entries()[static_cast<std::size_t>(id)];
    }
    const CType& elementType() const noexcept override {
        return *m_pElement;
    }
    std::int32_t find_id(std::string_view n, bool human = false) const override {
        for (auto id : ids()) {
            auto& name = item_name(id);
            if ((human ? name.human : name.programmatic) == n)
                return id;
        }
        throw std::out_of_range("unknown registry name");
    }
};
namespace detail {
struct CListSource {
    static const auto& entries() {
        return list_registry();
    }
};
} // namespace detail
inline resources::CClassResourceList& class_list() {
    static resources::CClassResourceList list;
    return list;
}
inline const CListBase& list_list() {
    static CRegistryList<CListBase, detail::CListSource> list({"lo6rs.lists", "Lists"});
    return list;
}
namespace detail {
inline const auto* const class_list_registration = &class_list();
inline const auto* const list_list_registration = &list_list();
} // namespace detail
} // namespace lo6rs
