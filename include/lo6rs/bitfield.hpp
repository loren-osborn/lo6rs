#pragma once
#include <lo6rs/reflection/native_type.hpp>
#include <cstdint>

namespace lo6rs {
namespace detail {
// Avoid instantiating underlying_type_t for a non-enum.
template <class T, bool = std::is_enum_v<T>> struct CBitfieldInteger {
    using Type = T;
};
template <class T> struct CBitfieldInteger<T, true> {
    using Type = std::underlying_type_t<T>;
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
    CBitfieldMember m_member;
    std::function<std::uint64_t(const memory::any&)> m_encode;
    std::function<memory::any(std::uint64_t)> m_decode;

    template <class D>
    CBitfieldField(CName name, std::size_t offset, std::size_t width, std::shared_ptr<D> type,
                   std::in_place_t)
        : m_member{std::move(name), offset, width, type} {
        using T = typename D::Native;
        using I = typename detail::CBitfieldInteger<T>::Type;
        constexpr auto BITS = std::numeric_limits<I>::digits + std::is_signed_v<I>;
        m_member.m_name.validate();
        if (!type || width == 0 || width > BITS || width > 64 || offset >= 64 ||
            width > 64 - offset)
            throw std::invalid_argument("invalid bitfield width or offset");
        if constexpr (!PackedFieldDescriptor<D> && std::is_enum_v<T>) {
            if (type->kind() != TypeKind::ENUMERATION)
                throw std::invalid_argument("enumerated bitfield requires enum descriptor");
        } else if constexpr (!PackedFieldDescriptor<D> && !std::same_as<T, bool>) {
            if (type->kind() != TypeKind::INTEGER && type->kind() != TypeKind::ENUMERATION)
                throw std::invalid_argument("integer bitfield requires integer or enum descriptor");
        }
        m_encode = [type, width](const memory::any& boxed) {
            const auto mask = detail::bitfield_mask(width);
            type->validateBoxed(boxed);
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
        m_decode = [type, width](std::uint64_t raw) -> memory::any {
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
        (void)m_encode(type->defaultValue());
        if constexpr (EnumerationDescriptor<D>) {
            for (auto& choice : type->capChoices())
                (void)m_encode(type->capEnumValue(choice.m_programmatic));
        } else if constexpr (!PackedFieldDescriptor<D>) {
            for (auto& choice : type->choices())
                (void)m_encode(type->enumValue(choice.m_programmatic));
        }
    }

public:
    // A concrete descriptor is checked by the concept at compilation. The
    // existing TypedType overload retains runtime checks when already erased.
    template <class D>
        requires PackedFieldDescriptor<D> &&
                 std::derived_from<std::remove_const_t<D>, CNativeTypeBase<typename D::Native>> &&
                 (!std::same_as<std::remove_const_t<D>, CNativeTypeBase<typename D::Native>>)
    CBitfieldField(CName name, std::size_t offset, std::size_t width, std::shared_ptr<D> type)
        : CBitfieldField(std::move(name), offset, width, std::move(type), std::in_place) {}
    template <PackedFieldStorage T>
    CBitfieldField(CName name, std::size_t offset, std::size_t width, TypedType<T> type)
        : CBitfieldField(std::move(name), offset, width, std::move(type), std::in_place) {}
};

template <std::unsigned_integral U>
    requires(!std::same_as<U, bool> && sizeof(U) <= 8)
class CBitfieldType final : public CCapabilityType<CBitfieldType<U>, CNativeTypeBase<U>> {
    std::vector<CBitfieldField> m_fields;
    std::vector<CBitfieldMember> m_members;
    std::uint64_t m_used{};
    U m_default{};
    bool semanticEncoding(const serialization::CFormat& f) const {
        return f.m_bHumanReadable ||
               (f.m_bNamedEnumerations &&
                std::any_of(m_members.begin(), m_members.end(), [](const CBitfieldMember& m) {
                    return m.m_pType->kind() == TypeKind::ENUMERATION;
                }));
    }
    const CBitfieldField& field(std::string_view name) const {
        for (auto& f : m_fields)
            if (f.m_member.m_name.m_programmatic == name)
                return f;
        throw std::out_of_range("unknown bitfield member");
    }
    static std::uint64_t mask(const CBitfieldField& f) {
        return detail::bitfield_mask(f.m_member.m_width) << f.m_member.m_offset;
    }
    static U put(U value, const CBitfieldField& f, const memory::any& next) {
        return static_cast<U>((static_cast<std::uint64_t>(value) & ~mask(f)) |
                              (f.m_encode(next) << f.m_member.m_offset));
    }

public:
    explicit CBitfieldType(std::vector<CBitfieldField> fields) : m_fields(std::move(fields)) {
        if (m_fields.empty())
            throw std::invalid_argument("empty bitfield");
        for (auto& f : m_fields) {
            auto& m = f.m_member;
            if (m.m_offset + m.m_width > std::numeric_limits<U>::digits || (m_used & mask(f)))
                throw std::invalid_argument("overlapping or out-of-range bitfield member");
            for (auto& previous : m_members)
                if (previous.m_name.m_programmatic == m.m_name.m_programmatic ||
                    previous.m_name.m_human == m.m_name.m_human)
                    throw std::invalid_argument("duplicate bitfield member name");
            m_used |= mask(f);
            m_default = put(m_default, f, m.m_pType->defaultValue());
            m_members.push_back(m);
        }
        validate(&m_default);
    }
    TypeKind kind() const noexcept override {
        return TypeKind::BITFIELD;
    }
    std::span<const CBitfieldMember> capBitfieldMembers() const noexcept {
        return m_members;
    }
    memory::any defaultValue() const override {
        return m_default;
    }
    bool equals(const CType& other) const noexcept override {
        auto p = object_cast<const CBitfieldType>(&other);
        if (!p || m_members.size() != p->m_members.size())
            return false;
        for (std::size_t i = 0; i < m_members.size(); ++i) {
            auto& a = m_members[i];
            auto& b = p->m_members[i];
            if (a.m_name != b.m_name || a.m_offset != b.m_offset || a.m_width != b.m_width ||
                !a.m_pType->equals(*b.m_pType))
                return false;
        }
        return true;
    }
    void validate(const void* ptr) const override {
        auto value = static_cast<std::uint64_t>(*static_cast<const U*>(ptr));
        if (value & ~m_used)
            throw std::out_of_range("nonzero reserved bitfield bits");
        for (auto& f : m_fields)
            (void)f.m_decode(value >> f.m_member.m_offset);
    }
    memory::any capBitfieldGet(const memory::any& value, std::string_view name) const {
        auto v = memory::any_cast<U>(value);
        validate(&v);
        auto& f = field(name);
        return f.m_decode(static_cast<std::uint64_t>(v) >> f.m_member.m_offset);
    }
    memory::any capBitfieldSet(const memory::any& value, std::string_view name,
                               const memory::any& next) const {
        auto v = memory::any_cast<U>(value);
        validate(&v);
        v = put(v, field(name), next);
        validate(&v);
        return v;
    }
    void write(std::ostream& s, const void* ptr, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        if (!semanticEncoding(f)) {
            CNativeTypeBase<U>::write(s, ptr, f, c);
            return;
        }
        validate(ptr);
        auto value = static_cast<std::uint64_t>(*static_cast<const U*>(ptr));
        auto child = c.nested();
        if (m_fields.size() > c.limits().m_maxCollection)
            throw serialization::CLegacyException("bitfield field limit exceeded");
        f.m_pBeginWrite(s);
        for (auto& field : m_fields) {
            auto& m = field.m_member;
            f.m_pFieldWrite(s, m.m_name.m_human);
            m.m_pType->writeValue(s, field.m_decode(value >> m.m_offset), f, child);
            f.m_pFieldEndWrite(s);
        }
        f.m_pEndWrite(s);
    }
    void read(std::istream& s, void* ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        if (!semanticEncoding(f)) {
            CNativeTypeBase<U>::read(s, ptr, f, c);
            return;
        }
        auto child = c.nested();
        U next = m_default;
        if (m_fields.size() > c.limits().m_maxCollection)
            throw serialization::CLegacyException("bitfield field limit exceeded");
        f.m_pBeginRead(s);
        if (f.m_pNextField) {
            std::vector<bool> seen(m_fields.size());
            while (auto name = f.m_pNextField(s, child)) {
                std::size_t i = 0;
                while (i < m_fields.size() &&
                       m_fields[i].m_member.m_name.m_human != std::string_view(*name))
                    ++i;
                if (i == m_fields.size() || seen[i])
                    throw serialization::CLegacyException("unknown or duplicate bitfield field");
                seen[i] = true;
                auto& field = m_fields[i];
                next = put(next, field, field.m_member.m_pType->readDefault(s, f, child));
                f.m_pFieldEndRead(s);
            }
            if (std::find(seen.begin(), seen.end(), false) != seen.end())
                throw serialization::CLegacyException("missing bitfield field");
        } else
            for (auto& field : m_fields) {
                f.m_pFieldRead(s, field.m_member.m_name.m_human);
                next = put(next, field, field.m_member.m_pType->readDefault(s, f, child));
                f.m_pFieldEndRead(s);
            }
        f.m_pEndRead(s);
        validate(&next);
        *static_cast<U*>(ptr) = next;
    }
};

template <std::unsigned_integral U>
    requires(!std::same_as<U, bool> && sizeof(U) <= 8)
TypedType<U> bitfield_type(std::vector<CBitfieldField> fields) {
    return make_type<CBitfieldType<U>>(std::move(fields));
}
} // namespace lo6rs
