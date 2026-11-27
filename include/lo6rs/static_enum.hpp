#pragma once
#include <lo6rs/reflection.hpp>

namespace lo6rs {
// Compile-time enum label definitions. These are not resource catalogs:
// values are immutable, declared order is meaningful, and no residency or
// ownership policy applies. Use static-lifetime strings for label storage.
template <class E>
    requires std::is_enum_v<E>
struct EnumLabel {
    E value;
    std::string_view programmatic, human;
};

template <class E, std::size_t N>
    requires std::is_enum_v<E>
class StaticEnumLabels {
    std::array<EnumLabel<E>, N> entries_;

public:
    consteval explicit StaticEnumLabels(std::array<EnumLabel<E>, N> entries) : entries_(entries) {
        if (N == 0)
            throw "empty static enum labels";
        for (std::size_t i = 0; i < N; ++i) {
            const auto& a = entries_[i];
            if (a.programmatic.empty() || a.human.empty())
                throw "empty static enum name";
            for (std::size_t j = 0; j < i; ++j) {
                const auto& b = entries_[j];
                if (a.value == b.value || a.programmatic == b.programmatic || a.human == b.human)
                    throw "duplicate static enum label";
            }
        }
    }
    constexpr std::size_t size() const noexcept {
        return N;
    }
    constexpr const auto& entries() const noexcept {
        return entries_;
    }
    constexpr auto begin() const noexcept {
        return entries_.begin();
    }
    constexpr auto end() const noexcept {
        return entries_.end();
    }
    constexpr std::optional<E> find(std::string_view name, bool human = false) const noexcept {
        for (auto& e : entries_)
            if ((human ? e.human : e.programmatic) == name)
                return e.value;
        return std::nullopt;
    }
    constexpr std::optional<std::string_view> name(E value, bool human = false) const noexcept {
        for (auto& e : entries_)
            if (e.value == value)
                return human ? e.human : e.programmatic;
        return std::nullopt;
    }
};
// Reuse the ordinary semantic enum descriptor rather than introduce a second
// serialization/editor representation. The descriptor owns its label strings.
template <class E, std::size_t N>
TypedType<E> enum_type(const StaticEnumLabels<E, N>& labels,
                       std::type_identity_t<std::optional<E>> initial = {}) {
    std::vector<std::pair<E, Name>> values;
    values.reserve(N);
    for (auto& e : labels)
        values.emplace_back(e.value, Name{std::string(e.programmatic), std::string(e.human)});
    return enum_type<E>(std::move(values), initial);
}
} // namespace lo6rs

// Capture the unqualified enumerator symbol without repeating its spelling.
#define LO6RS_ENUM_LABEL(TYPE, MEMBER, HUMAN)                                                      \
    ::lo6rs::EnumLabel {                                                                           \
        TYPE::MEMBER, #MEMBER, HUMAN                                                               \
    }
