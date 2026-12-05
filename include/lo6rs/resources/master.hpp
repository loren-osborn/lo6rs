/** @file
 * @brief Dependency-ordered catalog enumeration, preload and purge.
 */
#pragma once
#include <lo6rs/resources/list.hpp>
#include <lo6rs/reflection/native_type.hpp>
#include <array>

namespace lo6rs::resources {
namespace catalog_detail {
template <class... All, class... D>
consteval bool known_dependencies(CDependencies<All...>, CDependencies<D...>) {
    return (contains_dependency<D>(CDependencies<All...>{}) && ...);
}
template <class... T> struct CUniqueTags;
template <> struct CUniqueTags<> : std::true_type {};
template <class T, class... U>
struct CUniqueTags<T, U...>
    : std::bool_constant<(!(std::same_as<T, U> || ...)) && CUniqueTags<U...>::value> {};
template <class From, class... All> consteval auto row(CDependencies<All...>) {
    return std::array<bool, sizeof...(All)>{
        contains_dependency<All>(typename From::dependencies{})...};
}
template <class... Tags> consteval auto sort_tags(CDependencies<Tags...> all) {
    constexpr auto n = sizeof...(Tags);
    static_assert((known_dependencies(all, typename Tags::dependencies{}) && ...),
                  "missing resource list prerequisite");
    std::array<std::array<bool, n>, n> edges{row<Tags>(all)...};
    std::array<std::size_t, n> order{};
    std::array<bool, n> done{};
    std::size_t k = 0;
    for (; k < n; ++k) {
        std::size_t i = 0;
        for (; i < n; ++i) {
            if (done[i])
                continue;
            bool ready = true;
            for (std::size_t j = 0; j < n; ++j)
                if (edges[i][j] && !done[j])
                    ready = false;
            if (ready)
                break;
        }
        if (i == n)
            break;
        done[i] = true;
        order[k] = i;
    }
    return std::pair{order, k};
}
} // namespace catalog_detail
/// Enumerates prerequisite catalogs first and purges them in reverse order.
template <class... Lists> class CMasterResourceList : public CListBase {
    using Tags = CDependencies<typename Lists::tag...>;
    static_assert(catalog_detail::CUniqueTags<typename Lists::tag...>::value,
                  "duplicate resource list tag");
    static constexpr auto sorted = catalog_detail::sort_tags(Tags{});
    static_assert(sorted.second == sizeof...(Lists), "cyclic resource list dependency");
    std::array<CResourceList*, sizeof...(Lists)> m_order;
    TypedType<CResourceList*> m_pElement = value_type<CResourceList*>();
    void check(std::int32_t i) const {
        if (!valid_id(i))
            throw std::out_of_range("invalid master catalog index");
    }

public:
    explicit CMasterResourceList(Lists&... lists)
        : CMasterResourceList(CName{"lo6rs.resources", "Resource Lists"}, lists...) {}
    explicit CMasterResourceList(CName name, Lists&... lists) : CListBase(std::move(name)) {
        std::array<CResourceList*, sizeof...(Lists)> all{&lists...};
        for (std::size_t i = 0; i < all.size(); ++i) {
            for (std::size_t j = 0; j < i; ++j)
                if (all[i]->tag_type() == all[j]->tag_type())
                    throw std::invalid_argument("duplicate resource list tag");
            m_order[i] = all[sorted.first[i]];
        }
    }
    std::size_t size() const noexcept override {
        return m_order.size();
    }
    bool valid_id(std::int32_t i) const noexcept override {
        return i >= 0 && static_cast<std::size_t>(i) < size();
    }
    std::vector<std::int32_t> ids() const override {
        std::vector<std::int32_t> out;
        out.reserve(size());
        for (std::size_t i = 0; i < size(); ++i)
            out.push_back(static_cast<std::int32_t>(i));
        return out;
    }
    const CName& item_name(std::int32_t i) const override {
        check(i);
        return m_order[i]->name();
    }
    const void* item_address(std::int32_t i) const override {
        check(i);
        return &m_order[i];
    }
    const CType& elementType() const noexcept override {
        return *m_pElement;
    }
    std::int32_t find_id(std::string_view n, bool human = false) const override {
        for (auto i : ids()) {
            auto& name = item_name(i);
            if ((human ? name.human : name.programmatic) == n)
                return i;
        }
        throw std::out_of_range("unknown master catalog entry");
    }
    const auto& order() const noexcept {
        return m_order;
    }
    auto begin() const noexcept {
        return m_order.begin();
    }
    auto end() const noexcept {
        return m_order.end();
    }
    auto rbegin() const noexcept {
        return m_order.rbegin();
    }
    auto rend() const noexcept {
        return m_order.rend();
    }
    void preload_all() {
        for (auto list : m_order)
            for (auto id : list->ordered_ids())
                list->preload(id);
    }
    std::size_t purge() {
        std::size_t n = 0;
        for (auto i = rbegin(); i != rend(); ++i)
            n += (*i)->purge();
        return n;
    }
};
template <class... L> CMasterResourceList(CName, L&...) -> CMasterResourceList<L...>;
} // namespace lo6rs::resources
