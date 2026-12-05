#pragma once
#include <lo6rs/reflection/native_type.hpp>
#include <cstdint>

namespace lo6rs {
namespace detail {
// Avoid instantiating underlying_type_t for a non-enum.
template <class T, bool = std::is_enum_v<T>> struct CBitfieldInteger {
    using type = T;
};
template <class T> struct CBitfieldInteger<T, true> {
    using type = std::underlying_type_t<T>;
};
constexpr std::uint64_t bitfield_mask(std::size_t width) {
    return width == 64 ? UINT64_MAX : (std::uint64_t{1} << width) - 1;
}
} // namespace detail

// Typed construction, erased operations. A field is a value, not an address.
class CBitfieldField {
    template <std::unsigned_integral U>
        requires(!std::same_as<U, bool> && sizeof(U) <= 8)
    friend class CBitfieldType;
    CBitfieldMember member_;
    std::function<std::uint64_t(const memory::any&)> encode_;
    std::function<memory::any(std::uint64_t)> decode_;

public:
    template <class T>
        requires(std::integral<T> || std::is_enum_v<T>)
    CBitfieldField(Name name, std::size_t offset, std::size_t width, TypedType<T> type)
        : member_{std::move(name), offset, width, type} {
        using I = typename detail::CBitfieldInteger<T>::type;
        constexpr auto bits = std::numeric_limits<I>::digits + std::is_signed_v<I>;
        member_.name.validate();
        if (!type || width == 0 || width > bits || width > 64 || offset >= 64 ||
            width > 64 - offset)
            throw std::invalid_argument("invalid bitfield width or offset");
        if constexpr (std::is_enum_v<T>) {
            if (type->kind() != TypeKind::enumeration)
                throw std::invalid_argument("enumerated bitfield requires enum descriptor");
        } else if constexpr (!std::same_as<T, bool>) {
            if (type->kind() != TypeKind::integer && type->kind() != TypeKind::enumeration)
                throw std::invalid_argument("integer bitfield requires integer or enum descriptor");
        }
        encode_ = [type, width](const memory::any& boxed) {
            const auto mask = detail::bitfield_mask(width);
            type->validate_boxed(boxed);
            auto v = static_cast<I>(memory::any_cast<const T&>(boxed));
            if constexpr (std::is_signed_v<I>) {
                if (width < 64) {
                    auto half = std::int64_t{1} << (width - 1);
                    if (v < -half || v >= half)
                        throw std::out_of_range("signed bitfield value does not fit");
                }
            } else if (static_cast<std::uint64_t>(v) > mask)
                throw std::out_of_range("unsigned bitfield value does not fit");
            return static_cast<std::uint64_t>(v) & mask;
        };
        decode_ = [type, width](std::uint64_t raw) -> memory::any {
            const auto mask = detail::bitfield_mask(width);
            raw &= mask;
            I v{};
            if constexpr (std::is_signed_v<I>) {
                if (raw & (std::uint64_t{1} << (width - 1)))
                    v = static_cast<I>(-static_cast<std::int64_t>((~raw) & mask) - 1);
                else
                    v = static_cast<I>(raw);
            } else
                v = static_cast<I>(raw);
            T result = static_cast<T>(v);
            type->validate(&result);
            return result;
        };
        // Reject declarations whose default or any enumerator cannot fit.
        (void)encode_(type->default_value());
        for (auto& choice : type->choices())
            (void)encode_(type->enum_value(choice.programmatic));
    }
};

template <std::unsigned_integral U>
    requires(!std::same_as<U, bool> && sizeof(U) <= 8)
class CBitfieldType final : public CNativeType<U> {
    std::vector<CBitfieldField> fields_;
    std::vector<CBitfieldMember> members_;
    std::uint64_t used_{};
    U default_{};
    bool semantic_encoding(const serialization::Format& f) const {
        return f.human_readable ||
               (f.named_enumerations &&
                std::any_of(members_.begin(), members_.end(), [](const CBitfieldMember& m) {
                    return m.type->kind() == TypeKind::enumeration;
                }));
    }
    const CBitfieldField& field(std::string_view name) const {
        for (auto& f : fields_)
            if (f.member_.name.programmatic == name)
                return f;
        throw std::out_of_range("unknown bitfield member");
    }
    static std::uint64_t mask(const CBitfieldField& f) {
        return detail::bitfield_mask(f.member_.width) << f.member_.offset;
    }
    static U put(U value, const CBitfieldField& f, const memory::any& next) {
        return static_cast<U>((static_cast<std::uint64_t>(value) & ~mask(f)) |
                              (f.encode_(next) << f.member_.offset));
    }

public:
    explicit CBitfieldType(std::vector<CBitfieldField> fields) : fields_(std::move(fields)) {
        if (fields_.empty())
            throw std::invalid_argument("empty bitfield");
        for (auto& f : fields_) {
            auto& m = f.member_;
            if (m.offset + m.width > std::numeric_limits<U>::digits || (used_ & mask(f)))
                throw std::invalid_argument("overlapping or out-of-range bitfield member");
            for (auto& previous : members_)
                if (previous.name.programmatic == m.name.programmatic ||
                    previous.name.human == m.name.human)
                    throw std::invalid_argument("duplicate bitfield member name");
            used_ |= mask(f);
            default_ = put(default_, f, m.type->default_value());
            members_.push_back(m);
        }
        validate(&default_);
    }
    TypeKind kind() const noexcept override {
        return TypeKind::bitfield;
    }
    std::span<const CBitfieldMember> bitfield_members() const noexcept override {
        return members_;
    }
    memory::any default_value() const override {
        return default_;
    }
    bool equals(const CType& other) const noexcept override {
        auto p = dynamic_cast<const CBitfieldType*>(&other);
        if (!p || members_.size() != p->members_.size())
            return false;
        for (std::size_t i = 0; i < members_.size(); ++i) {
            auto& a = members_[i];
            auto& b = p->members_[i];
            if (a.name != b.name || a.offset != b.offset || a.width != b.width ||
                !a.type->equals(*b.type))
                return false;
        }
        return true;
    }
    void validate(const void* p) const override {
        auto value = static_cast<std::uint64_t>(*static_cast<const U*>(p));
        if (value & ~used_)
            throw std::out_of_range("nonzero reserved bitfield bits");
        for (auto& f : fields_)
            (void)f.decode_(value >> f.member_.offset);
    }
    memory::any bitfield_get(const memory::any& value, std::string_view name) const override {
        auto v = memory::any_cast<U>(value);
        validate(&v);
        auto& f = field(name);
        return f.decode_(static_cast<std::uint64_t>(v) >> f.member_.offset);
    }
    memory::any bitfield_set(const memory::any& value, std::string_view name,
                             const memory::any& next) const override {
        auto v = memory::any_cast<U>(value);
        validate(&v);
        v = put(v, field(name), next);
        validate(&v);
        return v;
    }
    void write(std::ostream& s, const void* p, const serialization::Format& f,
               const serialization::Context& c) const override {
        if (!semantic_encoding(f)) {
            CNativeType<U>::write(s, p, f, c);
            return;
        }
        validate(p);
        auto value = static_cast<std::uint64_t>(*static_cast<const U*>(p));
        auto child = c.nested();
        if (fields_.size() > c.max_collection)
            throw serialization::Error("bitfield field limit exceeded");
        f.begin_write(s);
        for (auto& field : fields_) {
            auto& m = field.member_;
            f.field_write(s, m.name.human);
            m.type->write_value(s, field.decode_(value >> m.offset), f, child);
            f.field_end_write(s);
        }
        f.end_write(s);
    }
    void read(std::istream& s, void* p, const serialization::Format& f,
              const serialization::Context& c) const override {
        if (!semantic_encoding(f)) {
            CNativeType<U>::read(s, p, f, c);
            return;
        }
        auto child = c.nested();
        U next = default_;
        if (fields_.size() > c.max_collection)
            throw serialization::Error("bitfield field limit exceeded");
        f.begin_read(s);
        if (f.next_field) {
            std::vector<bool> seen(fields_.size());
            while (auto name = f.next_field(s, child)) {
                std::size_t i = 0;
                while (i < fields_.size() &&
                       fields_[i].member_.name.human != std::string_view(*name))
                    ++i;
                if (i == fields_.size() || seen[i])
                    throw serialization::Error("unknown or duplicate bitfield field");
                seen[i] = true;
                auto& field = fields_[i];
                next = put(next, field, field.member_.type->read_default(s, f, child));
                f.field_end_read(s);
            }
            if (std::find(seen.begin(), seen.end(), false) != seen.end())
                throw serialization::Error("missing bitfield field");
        } else
            for (auto& field : fields_) {
                f.field_read(s, field.member_.name.human);
                next = put(next, field, field.member_.type->read_default(s, f, child));
                f.field_end_read(s);
            }
        f.end_read(s);
        validate(&next);
        *static_cast<U*>(p) = next;
    }
};

template <std::unsigned_integral U>
    requires(!std::same_as<U, bool> && sizeof(U) <= 8)
TypedType<U> bitfield_type(std::vector<CBitfieldField> fields) {
    return make_type<CBitfieldType<U>>(std::move(fields));
}
} // namespace lo6rs
