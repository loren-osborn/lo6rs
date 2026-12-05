/** @file
 * @brief Named enum and integral-choice descriptors.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs {
template <class T>
concept EnumerationStorage = std::is_enum_v<T> || (std::integral<T> && !std::same_as<T, bool>);
template <EnumerationStorage T> class CEnumeratedType final : public CNativeType<T> {
    std::vector<std::pair<T, Name>> choices_;
    T default_{};
    const Name& name_of(T v) const {
        for (auto& [x, n] : choices_)
            if (x == v)
                return n;
        throw std::out_of_range("invalid enum value");
    }

public:
    explicit CEnumeratedType(std::vector<std::pair<T, Name>> values, std::optional<T> initial = {})
        : choices_(std::move(values)) {
        if (choices_.empty())
            throw std::invalid_argument("empty enumeration");
        default_ = initial.value_or(choices_.front().first);
        for (const auto& choice : choices_)
            choice.second.validate();
        for (std::size_t i = 0; i < choices_.size(); ++i)
            for (std::size_t j = 0; j < i; ++j)
                if (choices_[i].first == choices_[j].first ||
                    choices_[i].second.programmatic == choices_[j].second.programmatic ||
                    choices_[i].second.human == choices_[j].second.human)
                    throw std::invalid_argument("duplicate enum choice");
        validate(&default_);
    }
    memory::any default_value() const override {
        return default_;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::ENUMERATION;
    }
    std::vector<Name> choices() const override {
        std::vector<Name> n;
        for (auto& [v, name] : choices_)
            n.push_back(name);
        return n;
    }
    std::string enum_name(const memory::any& a) const override {
        return std::string(name_of(memory::any_cast<T>(a)).programmatic);
    }
    memory::any enum_value(std::string_view n) const override {
        for (auto& [v, name] : choices_)
            if (name.programmatic == n)
                return v;
        throw std::out_of_range("unknown enumeration name");
    }
    bool equals(const CType& r) const noexcept override {
        auto p = dynamic_cast<const CEnumeratedType*>(&r);
        return p && p->choices_ == choices_ && p->default_ == default_;
    }
    void validate(const void* p) const override {
        (void)name_of(*static_cast<const T*>(p));
    }
    void write(std::ostream& s, const void* p, const serialization::Format& f,
               const serialization::Context& c) const override {
        if (f.human_readable || f.named_enumerations) {
            auto& n = name_of(*static_cast<const T*>(p));
            if (f.type == typeid(serialization::Binary) && c.binary_document)
                c.binary_document->write_string(s, n.programmatic, c,
                                                serialization::BinaryStringRole::ENUM_NAME);
            else
                serialization::write_dispatch(
                    static_cast<serialization::ConfiguredFormats*>(nullptr), f, s,
                    f.human_readable ? n.human : n.programmatic, c);
        } else
            CNativeType<T>::write(s, p, f, c);
    }
    void read(std::istream& s, void* p, const serialization::Format& f,
              const serialization::Context& c) const override {
        if (!f.human_readable && !f.named_enumerations) {
            CNativeType<T>::read(s, p, f, c);
            return;
        }
        auto n =
            f.type == typeid(serialization::Binary) && c.binary_document
                ? c.binary_document->read_string(s, c, serialization::BinaryStringRole::ENUM_NAME)
                : serialization::read_dispatch<std::string>(
                      static_cast<serialization::ConfiguredFormats*>(nullptr), f, s, c);
        for (auto& [v, name] : choices_)
            if (std::string_view(n) == (f.human_readable ? name.human : name.programmatic)) {
                *static_cast<T*>(p) = v;
                return;
            }
        throw serialization::Error("unknown enum choice");
    }
};
template <EnumerationStorage T> using CEnumType = CEnumeratedType<T>;
template <EnumerationStorage T>
TypedType<T> enum_type(std::vector<std::pair<T, Name>> values,
                       std::type_identity_t<std::optional<T>> initial = {}) {
    return make_type<CEnumeratedType<T>>(std::move(values), initial);
}
} // namespace lo6rs
