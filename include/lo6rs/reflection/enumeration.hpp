/** @file
 * @brief Named enum and integral-choice descriptors.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs {
template <class T>
concept EnumerationStorage = std::is_enum_v<T> || (std::integral<T> && !std::same_as<T, bool>);
template <EnumerationStorage T> class CEnumeratedType final : public CNativeType<T> {
    std::vector<std::pair<T, CName>> m_choices;
    T m_default{};
    const CName& nameOf(T v) const {
        for (auto& [x, n] : m_choices)
            if (x == v)
                return n;
        throw std::out_of_range("invalid enum value");
    }

public:
    explicit CEnumeratedType(std::vector<std::pair<T, CName>> values, std::optional<T> initial = {})
        : m_choices(std::move(values)) {
        if (m_choices.empty())
            throw std::invalid_argument("empty enumeration");
        m_default = initial.value_or(m_choices.front().first);
        for (const auto& choice : m_choices)
            choice.second.validate();
        for (std::size_t i = 0; i < m_choices.size(); ++i)
            for (std::size_t j = 0; j < i; ++j)
                if (m_choices[i].first == m_choices[j].first ||
                    m_choices[i].second.m_programmatic == m_choices[j].second.m_programmatic ||
                    m_choices[i].second.m_human == m_choices[j].second.m_human)
                    throw std::invalid_argument("duplicate enum choice");
        validate(&m_default);
    }
    memory::any defaultValue() const override {
        return m_default;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::ENUMERATION;
    }
    std::vector<CName> choices() const override {
        std::vector<CName> n;
        for (auto& [v, name] : m_choices)
            n.push_back(name);
        return n;
    }
    std::string enumName(const memory::any& a) const override {
        return std::string(nameOf(memory::any_cast<T>(a)).m_programmatic);
    }
    memory::any enumValue(std::string_view n) const override {
        for (auto& [v, name] : m_choices)
            if (name.m_programmatic == n)
                return v;
        throw std::out_of_range("unknown enumeration name");
    }
    bool equals(const CType& r) const noexcept override {
        auto p = dynamic_cast<const CEnumeratedType*>(&r);
        return p && p->m_choices == m_choices && p->m_default == m_default;
    }
    void validate(const void* pP) const override {
        (void)nameOf(*static_cast<const T*>(pP));
    }
    void write(std::ostream& s, const void* pP, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        if (f.m_humanReadable || f.m_namedEnumerations) {
            auto& n = nameOf(*static_cast<const T*>(pP));
            if (f.m_type == typeid(serialization::CBinary) && c.m_pBinaryDocument)
                c.m_pBinaryDocument->write_string(s, n.m_programmatic, c,
                                                serialization::BinaryStringRole::ENUM_NAME);
            else
                serialization::write_dispatch(
                    static_cast<serialization::ConfiguredFormats*>(nullptr), f, s,
                    f.m_humanReadable ? n.m_human : n.m_programmatic, c);
        } else
            CNativeType<T>::write(s, pP, f, c);
    }
    void read(std::istream& s, void* pP, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        if (!f.m_humanReadable && !f.m_namedEnumerations) {
            CNativeType<T>::read(s, pP, f, c);
            return;
        }
        auto n =
            f.m_type == typeid(serialization::CBinary) && c.m_pBinaryDocument
                ? c.m_pBinaryDocument->read_string(s, c, serialization::BinaryStringRole::ENUM_NAME)
                : serialization::read_dispatch<std::string>(
                      static_cast<serialization::ConfiguredFormats*>(nullptr), f, s, c);
        for (auto& [v, name] : m_choices)
            if (std::string_view(n) == (f.m_humanReadable ? name.m_human : name.m_programmatic)) {
                *static_cast<T*>(pP) = v;
                return;
            }
        throw serialization::CError("unknown enum choice");
    }
};
template <EnumerationStorage T> using CEnumType = CEnumeratedType<T>;
template <EnumerationStorage T>
TypedType<T> enum_type(std::vector<std::pair<T, CName>> values,
                       std::type_identity_t<std::optional<T>> initial = {}) {
    return make_type<CEnumeratedType<T>>(std::move(values), initial);
}
} // namespace lo6rs
