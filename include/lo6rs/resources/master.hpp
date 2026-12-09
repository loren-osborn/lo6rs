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
        contains_dependency<All>(typename From::Dependencies{})...};
}
template <class... Tags> consteval auto sort_tags(CDependencies<Tags...> all) {
    constexpr auto TAG_COUNT = sizeof...(Tags);
    static_assert((known_dependencies(all, typename Tags::Dependencies{}) && ...),
                  "missing resource list prerequisite");
    std::array<std::array<bool, TAG_COUNT>, TAG_COUNT> edges{row<Tags>(all)...};
    std::array<std::size_t, TAG_COUNT> order{};
    std::array<bool, TAG_COUNT> done{};
    std::size_t k = 0;
    for (; k < TAG_COUNT; ++k) {
        std::size_t i = 0;
        for (; i < TAG_COUNT; ++i) {
            if (done[i])
                continue;
            bool ready = true;
            for (std::size_t j = 0; j < TAG_COUNT; ++j)
                if (edges[i][j] && !done[j])
                    ready = false;
            if (ready)
                break;
        }
        if (i == TAG_COUNT)
            break;
        done[i] = true;
        order[k] = i;
    }
    return std::pair{order, k};
}
} // namespace catalog_detail
/// Enumerates prerequisite catalogs first and purges them in reverse order.
template <class... Lists> class CMasterResourceList : public CListBase {
    using Tags = CDependencies<typename Lists::TagType...>;
    static_assert(catalog_detail::CUniqueTags<typename Lists::TagType...>::value,
                  "duplicate resource list tag");
    static constexpr auto SORTED = catalog_detail::sort_tags(Tags{});
    static_assert(SORTED.second == sizeof...(Lists), "cyclic resource list dependency");
    std::array<CResourceList*, sizeof...(Lists)> m_order;
    TypedType<CResourceList*> m_pElement = value_type<CResourceList*>();
    void check(std::int32_t i) const {
        if (!validId(i))
            throw std::out_of_range("invalid master catalog index");
    }

public:
    explicit CMasterResourceList(Lists&... lists)
        : CMasterResourceList(CName{"lo6rs.resources", "Resource Lists"}, lists...) {}
    explicit CMasterResourceList(CName name, Lists&... lists) : CListBase(std::move(name)) {
        std::array<CResourceList*, sizeof...(Lists)> all{&lists...};
        for (std::size_t i = 0; i < all.size(); ++i) {
            for (std::size_t j = 0; j < i; ++j)
                if (all[i]->tagType() == all[j]->tagType())
                    throw std::invalid_argument("duplicate resource list tag");
            m_order[i] = all[SORTED.first[i]];
        }
    }
    ListIndexSemantics indexSemantics() const noexcept override {
        return ListIndexSemantics::POSITIONAL;
    }
    std::optional<std::size_t> fixedExtent() const noexcept override {
        return sizeof...(Lists);
    }
    std::size_t size() const noexcept override {
        return m_order.size();
    }
    bool validId(std::int32_t i) const noexcept override {
        return i >= 0 && static_cast<std::size_t>(i) < size();
    }
    std::vector<std::int32_t> ids() const override {
        std::vector<std::int32_t> out;
        out.reserve(size());
        for (std::size_t i = 0; i < size(); ++i)
            out.push_back(static_cast<std::int32_t>(i));
        return out;
    }
    const CName& itemName(std::int32_t i) const override {
        check(i);
        return m_order[i]->name();
    }
    const void* itemAddress(std::int32_t i) const override {
        check(i);
        return &m_order[i];
    }
    const CType& elementType() const noexcept override {
        return *m_pElement;
    }
    std::int32_t findId(std::string_view n, bool human_bool = false) const override {
        for (auto i : ids()) {
            auto& name = itemName(i);
            if ((human_bool ? name.m_human : name.m_programmatic) == n)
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
    void preloadAll() {
        for (auto list : m_order)
            for (auto id : list->orderedIds())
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
