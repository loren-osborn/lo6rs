/** @file
 * @brief Named enum and integral-choice descriptors.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs {
template <class T>
concept EnumerationStorage = std::is_enum_v<T> || (std::integral<T> && !std::same_as<T, bool>);
template <EnumerationStorage T>
class CEnumeratedType final : public CCapabilityType<CEnumeratedType<T>, CNativeTypeBase<T>> {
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
    CResult<memory::any> defaultValueImpl(CCallStackDebugContext& ctx) const override {
        if (!supportsResultValueOperations())
            return CType::defaultValueImpl(ctx);
        return memory::any(m_default);
    }
    TypeKind kind() const noexcept override {
        return TypeKind::ENUMERATION;
    }
    std::vector<CName> capChoices() const {
        std::vector<CName> n;
        for (auto& [v, name] : m_choices)
            n.push_back(name);
        return n;
    }
    CResult<std::string> capEnumNameImpl(const memory::any& a, CCallStackDebugContext& ctx) const {
        const auto* value_ptr = memory::any_cast<T>(&a);
        if (!value_ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                   "wrong boxed enumeration type"));
        for (const auto& [value, name] : m_choices)
            if (value == *value_ptr)
                return std::string(name.m_programmatic);
        LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "invalid enum value"));
    }
    CResult<memory::any> capEnumValueImpl(std::string_view n, CCallStackDebugContext& ctx) const {
        for (const auto& [value, name] : m_choices)
            if (name.m_programmatic == n)
                return memory::any(value);
        LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "unknown enumeration name"));
    }
    // Encoded enum values (not ordinals) are canonical, including shifted
    // bitfield values and negative enumerators. Decode through declared choices
    // instead of casting unchecked integers into an enum.
    std::uint64_t capFallbackWord(const memory::any& value) const
        requires(sizeof(T) <= sizeof(std::uint64_t))
    {
        const auto native = memory::any_cast<T>(value);
        validate(&native);
        return static_cast<std::uint64_t>(native);
    }
    memory::any capFallbackFromWord(std::uint64_t bits) const
        requires(sizeof(T) <= sizeof(std::uint64_t))
    {
        for (const auto& choice : m_choices)
            if (static_cast<std::uint64_t>(choice.first) == bits)
                return choice.first;
        throw std::out_of_range("unknown fallback enumeration value");
    }
    bool equals(const CType& r) const noexcept override {
        auto p = object_cast<const CEnumeratedType>(&r);
        return p && p->m_choices == m_choices && p->m_default == m_default;
    }
    bool supportsResultValueOperations() const noexcept override {
        return true;
    }
    bool supportsResultIO(const serialization::CFormat& f,
                          const serialization::CContext& c) const noexcept override {
        if (f.m_bHumanReadable || f.m_bNamedEnumerations)
            return serialization::detail::supports_string_result(f, c);
        return CNativeTypeBase<T>::supportsResultIO(f, c);
    }
    typename CType::OperationResult validateImpl(const void* ptr,
                                                 CCallStackDebugContext& ctx) const override {
        if (!ptr)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null enumeration storage"));
        for (const auto& choice : m_choices)
            if (choice.first == *static_cast<const T*>(ptr))
                return std::monostate{};
        LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "invalid enum value"));
    }
    CResult<memory::any> readDefaultImpl(std::istream& in, const serialization::CFormat& f,
                                         const serialization::CContext& c,
                                         CCallStackDebugContext& ctx) const override {
        if (!f.m_bHumanReadable && !f.m_bNamedEnumerations)
            return CNativeTypeBase<T>::readDefaultImpl(in, f, c, ctx);
        const auto name = serialization::detail::read_string_result(
            in, std::string{}, f, c, ctx, serialization::StreamStringRole::ENUM_NAME);
        if (name.encounteredError())
            return CResult<memory::any>::propagateFailure(name);
        for (const auto& choice : m_choices)
            if (std::string_view(name.value()) ==
                (f.m_bHumanReadable ? choice.second.m_human : choice.second.m_programmatic))
                return memory::any(choice.first);
        LO6RS_FAIL(ctx, CError("unknown enum choice"));
    }
    typename CType::OperationResult writeImpl(std::ostream& out, const void* ptr,
                                              const serialization::CFormat& f,
                                              const serialization::CContext& c,
                                              CCallStackDebugContext& ctx) const override {
        if (!f.m_bHumanReadable && !f.m_bNamedEnumerations)
            return CNativeTypeBase<T>::writeImpl(out, ptr, f, c, ctx);
        if (!ptr)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null enumeration storage"));
        for (const auto& choice : m_choices)
            if (choice.first == *static_cast<const T*>(ptr))
                return serialization::detail::write_string_result(
                    out, f.m_bHumanReadable ? choice.second.m_human : choice.second.m_programmatic,
                    f, c, ctx, serialization::StreamStringRole::ENUM_NAME);
        LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "invalid enum value"));
    }
    void validate(const void* ptr) const override {
        (void)nameOf(*static_cast<const T*>(ptr));
    }
    void write(std::ostream& s, const void* ptr, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(writeImpl(s, ptr, f, c, ctx));
            return;
        }
        if (f.m_bHumanReadable || f.m_bNamedEnumerations) {
            auto& n = nameOf(*static_cast<const T*>(ptr));
            if (f.m_type == ilcpl::type_id<serialization::CBinary>() &&
                lo6rs::serialization::detail::context_execution(c).m_pBinaryDocument)
                lo6rs::serialization::detail::context_execution(c).m_pBinaryDocument->writeString(
                    s, n.m_programmatic, c, serialization::StreamStringRole::ENUM_NAME);
            else
                serialization::write_dispatch(
                    static_cast<serialization::ConfiguredFormats*>(nullptr), f, s,
                    f.m_bHumanReadable ? n.m_human : n.m_programmatic, c);
        } else
            CNativeTypeBase<T>::write(s, ptr, f, c);
    }
    void read(std::istream& s, void* ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(this->readImpl(s, ptr, f, c, ctx));
            return;
        }
        if (!f.m_bHumanReadable && !f.m_bNamedEnumerations) {
            CNativeTypeBase<T>::read(s, ptr, f, c);
            return;
        }
        auto n =
            f.m_type == ilcpl::type_id<serialization::CBinary>() &&
                    lo6rs::serialization::detail::context_execution(c).m_pBinaryDocument
                ? lo6rs::serialization::detail::context_execution(c).m_pBinaryDocument->readString(
                      s, c, serialization::StreamStringRole::ENUM_NAME)
                : serialization::read_dispatch<std::string>(
                      static_cast<serialization::ConfiguredFormats*>(nullptr), f, s, c);
        for (auto& [v, name] : m_choices)
            if (std::string_view(n) == (f.m_bHumanReadable ? name.m_human : name.m_programmatic)) {
                *static_cast<T*>(ptr) = v;
                return;
            }
        throw serialization::CLegacyException("unknown enum choice");
    }
};
template <EnumerationStorage T> using CEnumType = CEnumeratedType<T>;
template <EnumerationStorage T>
TypedType<T> enum_type(std::vector<std::pair<T, CName>> values,
                       std::type_identity_t<std::optional<T>> initial = {}) {
    return make_type<CEnumeratedType<T>>(std::move(values), initial);
}
} // namespace lo6rs
