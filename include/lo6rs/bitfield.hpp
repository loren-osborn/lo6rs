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
// Width checks are shared by both declaration-era adapters and native results.
template <class I>
CResult<std::uint64_t> encode_bitfield_impl(I value, std::size_t width,
                                            CCallStackDebugContext& ctx) {
    const auto mask = bitfield_mask(width);
    if constexpr (std::is_signed_v<I>) {
        if (width < 64) {
            auto half = std::int64_t{1} << (width - 1);
            if (value < -half || value >= half)
                LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION,
                                       "signed bitfield value does not fit"));
        }
    } else if (static_cast<std::uint64_t>(value) > mask)
        LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION,
                               "unsigned bitfield value does not fit"));
    return static_cast<std::uint64_t>(value) & mask;
}
template <class I> I decode_bitfield(std::uint64_t raw, std::size_t width) {
    const auto mask = bitfield_mask(width);
    raw &= mask;
    if constexpr (std::is_signed_v<I>) {
        if (raw & (std::uint64_t{1} << (width - 1)))
            return static_cast<I>(-static_cast<std::int64_t>((~raw) & mask) - 1);
    }
    return static_cast<I>(raw);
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
    std::function<CResult<std::uint64_t>(const memory::any&, CCallStackDebugContext&)>
        m_encodeResult;
    std::function<CResult<memory::any>(std::uint64_t, CCallStackDebugContext&)> m_decodeResult;
    std::function<CType::OperationResult(std::ostream&, const memory::any&,
                                         const serialization::CFormat&,
                                         const serialization::CContext&, CCallStackDebugContext&)>
        m_writeResult;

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
        auto encode = [type, width](const memory::any& boxed,
                                    CCallStackDebugContext& ctx) -> CResult<std::uint64_t> {
            auto valid = type->validateBoxedImpl(boxed, ctx);
            if (valid.encounteredError())
                return CResult<std::uint64_t>::propagateFailure(valid);
            const auto* ptr = memory::any_cast<T>(&boxed);
            if (!ptr)
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                       "wrong boxed bitfield member type"));
            return detail::encode_bitfield_impl(static_cast<I>(*ptr), width, ctx);
        };
        auto decode = [type, width](std::uint64_t raw,
                                    CCallStackDebugContext& ctx) -> CResult<memory::any> {
            T result = static_cast<T>(detail::decode_bitfield<I>(raw, width));
            auto valid = type->validateImpl(&result, ctx);
            if (valid.encounteredError())
                return CResult<memory::any>::propagateFailure(valid);
            return memory::any(result);
        };
        m_encodeResult = encode;
        m_decodeResult = decode;
        m_encode = [type, width, encode](const memory::any& boxed) {
            CCallStackDebugContext ctx;
            if (type->supportsResultValueOperations())
                return detail::legacy_property_result(encode(boxed, ctx));
            type->validateBoxed(boxed);
            return detail::legacy_property_result(detail::encode_bitfield_impl(
                static_cast<I>(memory::any_cast<const T&>(boxed)), width, ctx));
        };
        m_decode = [type, width, decode](std::uint64_t raw) -> memory::any {
            if (type->supportsResultValueOperations()) {
                CCallStackDebugContext ctx;
                return detail::legacy_property_result(decode(raw, ctx));
            }
            T result = static_cast<T>(detail::decode_bitfield<I>(raw, width));
            type->validate(&result);
            return result;
        };
        m_writeResult = [type](std::ostream& out, const memory::any& boxed,
                               const serialization::CFormat& f, const serialization::CContext& c,
                               CCallStackDebugContext& ctx) -> CType::OperationResult {
            const auto* ptr = memory::any_cast<T>(&boxed);
            if (!ptr)
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                       "wrong boxed bitfield member type"));
            return type->writeImpl(out, ptr, f, c, ctx);
        };
        // Reject declarations whose default or any enumerator cannot fit.
        (void)m_encode(type->defaultValue());
        if constexpr (EnumerationDescriptor<D>) {
            CCallStackDebugContext ctx;
            for (auto& choice : type->capChoices())
                (void)m_encode(detail::legacy_property_result(
                    type->capEnumValueImpl(choice.m_programmatic, ctx)));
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
    const CBitfieldField* findField(std::string_view name) const noexcept {
        for (const auto& f : m_fields)
            if (f.m_member.m_name.m_programmatic == name)
                return &f;
        return nullptr;
    }
    const CBitfieldField& field(std::string_view name) const {
        if (auto* ptr = findField(name))
            return *ptr;
        throw std::out_of_range("unknown bitfield member");
    }
    static std::uint64_t mask(const CBitfieldField& f) {
        return detail::bitfield_mask(f.m_member.m_width) << f.m_member.m_offset;
    }
    static U put(U value, const CBitfieldField& f, const memory::any& next) {
        return static_cast<U>((static_cast<std::uint64_t>(value) & ~mask(f)) |
                              (f.m_encode(next) << f.m_member.m_offset));
    }
    static CResult<U> putImpl(U value, const CBitfieldField& f, const memory::any& next,
                              CCallStackDebugContext& ctx) {
        auto encoded = f.m_encodeResult(next, ctx);
        if (encoded.encounteredError())
            return CResult<U>::propagateFailure(encoded);
        return static_cast<U>((static_cast<std::uint64_t>(value) & ~mask(f)) |
                              (encoded.value() << f.m_member.m_offset));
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
    CResult<memory::any> defaultValueImpl(CCallStackDebugContext& ctx) const override {
        if (!supportsResultValueOperations())
            return CType::defaultValueImpl(ctx);
        return memory::any(m_default);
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
    bool supportsResultValueOperations() const noexcept override {
        return std::all_of(m_fields.begin(), m_fields.end(), [](const auto& field) {
            return field.m_member.m_pType->supportsResultValueOperations();
        });
    }
    bool supportsResultIO(const serialization::CFormat& f,
                          const serialization::CContext& c) const noexcept override {
        if (!semanticEncoding(f))
            return CNativeTypeBase<U>::supportsResultIO(f, c);
        if (!supportsResultValueOperations() || !f.m_pResultFields ||
            (f.m_pNextField && !f.m_pResultFields->m_pNextField &&
             !f.m_pResultFields->m_pNextHeader))
            return false;
        return std::all_of(m_fields.begin(), m_fields.end(), [&](const auto& field) {
            return field.m_member.m_pType->supportsResultIO(f, c);
        });
    }
    CType::OperationResult validateImpl(const void* ptr,
                                        CCallStackDebugContext& ctx) const override {
        if (!supportsResultValueOperations())
            return CType::validateImpl(ptr, ctx);
        if (!ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null bitfield storage"));
        auto value = static_cast<std::uint64_t>(*static_cast<const U*>(ptr));
        if (value & ~m_used)
            LO6RS_FAIL(
                ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "nonzero reserved bitfield bits"));
        for (const auto& f : m_fields) {
            CCallStackDebugContext::CFrame frame(
                ctx,
                {"validate bitfield member", {}, std::string(f.m_member.m_name.m_programmatic)});
            auto decoded = f.m_decodeResult(value >> f.m_member.m_offset, ctx);
            if (decoded.encounteredError())
                return CType::OperationResult::propagateFailure(decoded);
        }
        return std::monostate{};
    }
    CResult<memory::any> capBitfieldGetImpl(const memory::any& value, std::string_view name,
                                            CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(ctx, {"read bitfield member", {}, std::string(name)});
        const auto* ptr = memory::any_cast<U>(&value);
        if (!ptr)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE, "wrong boxed bitfield type"));
        auto valid = validateImpl(ptr, ctx);
        if (valid.encounteredError())
            return CResult<memory::any>::propagateFailure(valid);
        const auto* field_ptr = findField(name);
        if (!field_ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "unknown bitfield member"));
        return field_ptr->m_decodeResult(
            static_cast<std::uint64_t>(*ptr) >> field_ptr->m_member.m_offset, ctx);
    }
    CResult<memory::any> capBitfieldSetImpl(const memory::any& value, std::string_view name,
                                            const memory::any& next,
                                            CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(ctx, {"set bitfield member", {}, std::string(name)});
        const auto* ptr = memory::any_cast<U>(&value);
        if (!ptr)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE, "wrong boxed bitfield type"));
        auto valid = validateImpl(ptr, ctx);
        if (valid.encounteredError())
            return CResult<memory::any>::propagateFailure(valid);
        const auto* field_ptr = findField(name);
        if (!field_ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "unknown bitfield member"));
        auto changed = putImpl(*ptr, *field_ptr, next, ctx);
        if (changed.encounteredError())
            return CResult<memory::any>::propagateFailure(changed);
        auto checked = validateImpl(&changed.value(), ctx);
        if (checked.encounteredError())
            return CResult<memory::any>::propagateFailure(checked);
        return memory::any(changed.value());
    }
    void validate(const void* ptr) const override {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(validateImpl(ptr, ctx));
            return;
        }
        auto value = static_cast<std::uint64_t>(*static_cast<const U*>(ptr));
        if (value & ~m_used)
            throw std::out_of_range("nonzero reserved bitfield bits");
        for (auto& f : m_fields)
            (void)f.m_decode(value >> f.m_member.m_offset);
    }
    memory::any capBitfieldGet(const memory::any& value, std::string_view name) const {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            return detail::legacy_property_result(capBitfieldGetImpl(value, name, ctx));
        }
        auto v = memory::any_cast<U>(value);
        validate(&v);
        auto& f = field(name);
        return f.m_decode(static_cast<std::uint64_t>(v) >> f.m_member.m_offset);
    }
    memory::any capBitfieldSet(const memory::any& value, std::string_view name,
                               const memory::any& next) const {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            return detail::legacy_property_result(capBitfieldSetImpl(value, name, next, ctx));
        }
        auto v = memory::any_cast<U>(value);
        validate(&v);
        v = put(v, field(name), next);
        validate(&v);
        return v;
    }
    CType::OperationResult writeImpl(std::ostream& out, const void* ptr,
                                     const serialization::CFormat& f,
                                     const serialization::CContext& c,
                                     CCallStackDebugContext& ctx) const override {
        using namespace serialization::detail;
        using Status = CType::OperationResult;
        if (!semanticEncoding(f))
            return CNativeTypeBase<U>::writeImpl(out, ptr, f, c, ctx);
        if (!supportsResultIO(f, c))
            return CType::writeImpl(out, ptr, f, c, ctx);
        CCallStackDebugContext::CFrame frame(
            ctx, {"write named bitfield", {}, std::string(c.field().m_name)});
        auto valid = validateImpl(ptr, ctx);
        if (valid.encounteredError())
            return valid;
        if (m_fields.size() > c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("bitfield field limit exceeded"));
        auto child = c.nestedImpl(ctx);
        if (child.encounteredError())
            return Status::propagateFailure(child);
        // Bitfields historically use the format's ordinary field grammar, not
        // document-level field framing. The nested payload retains its context.
        serialization::CContext framing;
        framing.limits() = child.value().limits();
        auto opening = object_begin_write_impl(out, f, framing, ctx);
        if (opening.encounteredError())
            return opening;
        auto value = static_cast<std::uint64_t>(*static_cast<const U*>(ptr));
        for (const auto& field : m_fields) {
            const auto& member = field.m_member;
            CCallStackDebugContext::CFrame item_frame(
                ctx, {"write bitfield member", {}, std::string(member.m_name.m_programmatic)});
            auto decoded = field.m_decodeResult(value >> member.m_offset, ctx);
            if (decoded.encounteredError())
                return Status::propagateFailure(decoded);
            auto begin = object_field_write_impl(out, f, member.m_name.m_human, framing, ctx);
            if (begin.encounteredError())
                return begin;
            auto written = field.m_writeResult(out, decoded.value(), f, child.value(), ctx);
            if (written.encounteredError())
                return written;
            auto end = object_field_end_write_impl(out, f, framing, ctx);
            if (end.encounteredError())
                return end;
        }
        return object_end_write_impl(out, f, framing, ctx);
    }
    CResult<memory::any> readDefaultImpl(std::istream& in, const serialization::CFormat& f,
                                         const serialization::CContext& c,
                                         CCallStackDebugContext& ctx) const override {
        using namespace serialization::detail;
        using Result = CResult<memory::any>;
        using Status = CType::OperationResult;
        if (!semanticEncoding(f))
            return CNativeTypeBase<U>::readDefaultImpl(in, f, c, ctx);
        if (!supportsResultIO(f, c))
            return CType::readDefaultImpl(in, f, c, ctx);
        CCallStackDebugContext::CFrame frame(
            ctx, {"read named bitfield", {}, std::string(c.field().m_name)});
        if (m_fields.size() > c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("bitfield field limit exceeded"));
        auto child = c.nestedImpl(ctx);
        if (child.encounteredError())
            return Result::propagateFailure(child);
        serialization::CContext framing;
        framing.limits() = child.value().limits();
        auto opening = object_begin_read_impl(in, f, framing, ctx);
        if (opening.encounteredError())
            return Result::propagateFailure(opening);
        U next = m_default;
        auto read_field = [&](const CBitfieldField& field) -> Status {
            const auto& member = field.m_member;
            CCallStackDebugContext::CFrame item_frame(
                ctx, {"read bitfield member", {}, std::string(member.m_name.m_programmatic)});
            auto value = member.m_pType->readDefaultImpl(in, f, child.value(), ctx);
            if (value.encounteredError())
                return Status::propagateFailure(value);
            auto changed = putImpl(next, field, value.value(), ctx);
            if (changed.encounteredError())
                return Status::propagateFailure(changed);
            auto end = object_field_end_read_impl(in, f, framing, ctx);
            if (end.encounteredError())
                return end;
            next = changed.value();
            return std::monostate{};
        };
        if (f.m_pResultFields->m_pNextField || f.m_pResultFields->m_pNextHeader) {
            std::vector<bool> seen(m_fields.size());
            for (;;) {
                auto name = object_next_field_impl(in, f, framing, ctx);
                if (name.encounteredError())
                    return Result::propagateFailure(name);
                if (!name.value())
                    break;
                std::size_t i = 0;
                while (i < m_fields.size() &&
                       m_fields[i].m_member.m_name.m_human != std::string_view(*name.value()))
                    ++i;
                if (i == m_fields.size() || seen[i])
                    LO6RS_FAIL(ctx, CError("unknown or duplicate bitfield field"));
                auto read = read_field(m_fields[i]);
                if (read.encounteredError())
                    return Result::propagateFailure(read);
                seen[i] = true;
            }
            if (std::find(seen.begin(), seen.end(), false) != seen.end())
                LO6RS_FAIL(ctx, CError("missing bitfield field"));
        } else {
            for (const auto& field : m_fields) {
                auto begin =
                    object_field_read_impl(in, f, field.m_member.m_name.m_human, framing, ctx);
                if (begin.encounteredError())
                    return Result::propagateFailure(begin);
                auto read = read_field(field);
                if (read.encounteredError())
                    return Result::propagateFailure(read);
            }
        }
        auto end = object_end_read_impl(in, f, framing, ctx);
        if (end.encounteredError())
            return Result::propagateFailure(end);
        auto valid = validateImpl(&next, ctx);
        if (valid.encounteredError())
            return Result::propagateFailure(valid);
        return memory::any(next);
    }
    void write(std::ostream& s, const void* ptr, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(writeImpl(s, ptr, f, c, ctx));
            return;
        }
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
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(this->readImpl(s, ptr, f, c, ctx));
            return;
        }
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
