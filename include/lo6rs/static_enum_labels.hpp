#pragma once
#include <array>
#include <cstddef>
#include <optional>
#include <string_view>
#include <type_traits>

namespace lo6rs {
// Compile-time enum label definitions. These are not resource catalogs:
// values are immutable, declared order is meaningful, and no residency or
// ownership policy applies. Use static-lifetime strings for label storage.
template <class E>
    requires std::is_enum_v<E>
struct CEnumLabel {
    E m_value;
    std::string_view m_programmatic, m_human;
};

template <class E, std::size_t N>
    requires std::is_enum_v<E>
class CStaticEnumLabels {
    std::array<CEnumLabel<E>, N> m_entries;

public:
    consteval explicit CStaticEnumLabels(std::array<CEnumLabel<E>, N> entries)
        : m_entries(entries) {
        static_assert(N != 0, "empty static enum labels");
        for (std::size_t i = 0; i < N; ++i) {
            const auto& a = m_entries[i];
            if (a.m_programmatic.empty() || a.m_human.empty())
                throw "empty static enum name";
            for (std::size_t j = 0; j < i; ++j) {
                const auto& b = m_entries[j];
                if (a.m_value == b.m_value || a.m_programmatic == b.m_programmatic ||
                    a.m_human == b.m_human)
                    throw "duplicate static enum label";
            }
        }
    }
    constexpr std::size_t size() const noexcept {
        return N;
    }
    constexpr const auto& entries() const noexcept {
        return m_entries;
    }
    constexpr auto begin() const noexcept {
        return m_entries.begin();
    }
    constexpr auto end() const noexcept {
        return m_entries.end();
    }
    constexpr std::optional<E> find(std::string_view name, bool human_bool = false) const noexcept {
        for (auto& e : m_entries)
            if ((human_bool ? e.m_human : e.m_programmatic) == name)
                return e.m_value;
        return std::nullopt;
    }
    constexpr std::optional<std::string_view> name(E value,
                                                   bool human_bool = false) const noexcept {
        for (auto& e : m_entries)
            if (e.m_value == value)
                return human_bool ? e.m_human : e.m_programmatic;
        return std::nullopt;
    }
};
} // namespace lo6rs

// Capture the unqualified enumerator symbol without repeating its spelling.
#define LO6RS_ENUM_LABEL(TYPE, MEMBER, HUMAN)                                                      \
    ::lo6rs::CEnumLabel {                                                                          \
        TYPE::MEMBER, #MEMBER, HUMAN                                                               \
    }
