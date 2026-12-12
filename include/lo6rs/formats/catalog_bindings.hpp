/** @file
 * @brief Typed, context-local catalog bindings and synchronous construction scope.
 */
#pragma once
#include <lo6rs/memory.hpp>
#include <memory>
#include <ilcpl/type_identity.hpp>
#include <algorithm>
#include <utility>

namespace lo6rs {
class CListBase;
namespace serialization::detail {
// The concrete catalog type includes its tag. One catalog of each type may be
// bound per environment. Different contexts may bind the same type/name.
class CCatalogBindings {
    memory::Vector<std::pair<ilcpl::CTypeId, std::shared_ptr<CListBase>>> m_catalogs;

    template <class List> auto position() const {
        return std::find_if(m_catalogs.begin(), m_catalogs.end(), [](const auto& entry) {
            return entry.first == ilcpl::type_id<List>();
        });
    }

public:
    template <class List> void bind(std::shared_ptr<List> list_ptr) {
        if (!list_ptr)
            throw std::invalid_argument("null asset catalog");
        if (position<List>() != m_catalogs.end())
            throw std::invalid_argument("asset catalog type already bound");
        m_catalogs.emplace_back(ilcpl::type_id<List>(), std::move(list_ptr));
    }
    template <class List> std::shared_ptr<List> find() const {
        auto i = position<List>();
        return i == m_catalogs.end() ? nullptr : std::static_pointer_cast<List>(i->second);
    }
};
// Constructors have no CContext parameter. Only a synchronous read/factory
// scope selects their default catalogs; individual indices retain the actual
// owner, so ordinary access and destruction never depend on the active scope.
inline thread_local const CCatalogBindings* g_pConstructionCatalogs = nullptr;
class CCatalogScope {
    const CCatalogBindings* m_pPrevious;

public:
    explicit CCatalogScope(const CCatalogBindings* bindings_ptr) noexcept
        : m_pPrevious(std::exchange(g_pConstructionCatalogs, bindings_ptr)) {}
    CCatalogScope(const CCatalogScope&) = delete;
    CCatalogScope& operator=(const CCatalogScope&) = delete;
    ~CCatalogScope() {
        g_pConstructionCatalogs = m_pPrevious;
    }
};
template <class List> std::shared_ptr<List> construction_catalog() {
    return g_pConstructionCatalogs ? g_pConstructionCatalogs->find<List>() : nullptr;
}
} // namespace serialization::detail
} // namespace lo6rs
