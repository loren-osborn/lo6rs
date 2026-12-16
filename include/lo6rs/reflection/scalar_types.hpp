/** @file
 * @brief Integer, floating-point, Boolean and explicitly defaulted value descriptors.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>
#include <limits>

namespace lo6rs {
template <std::integral T>
    requires(!std::same_as<T, bool>)
class CIntegerType final : public CCapabilityType<CIntegerType<T>, CNativeTypeBase<T>> {
    T m_min, m_max, m_default;

    class CValidated {
        friend class CIntegerType;
        CValidated() = default;
    };
    static T defaultFor(T min, T max, std::optional<T> initial) {
        return initial.value_or(min > 0 ? min : max < 0 ? max : T{});
    }

public:
    CIntegerType(CValidated, T min, T max, T initial)
        : m_min(min), m_max(max), m_default(initial) {}
    [[nodiscard]] static CResult<TypedType<T>> tryCreate(T min, T max, std::optional<T> initial) {
        CCallStackDebugContext ctx;
        if (max < min)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "inverted bounds"));
        const T value = defaultFor(min, max, initial);
        if (!(value >= min && value <= max))
            LO6RS_FAIL(
                ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "integer outside semantic range"));
        return make_type<CIntegerType>(CValidated{}, min, max, value);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CIntegerType(T min, T max, std::optional<T> initial = {})
        : m_min(min), m_max(max), m_default(initial.value_or(min > 0   ? min
                                                             : max < 0 ? max
                                                                       : T{})) {
        if (max < min)
            throw std::invalid_argument("inverted bounds");
        validate(&m_default);
    }
    /// @exceptionsonly
    memory::any defaultValue() const override {
        return m_default;
    }
#endif
    CResult<memory::any> defaultValueImpl(CCallStackDebugContext& ctx) const override {
        if (!supportsResultValueOperations())
            return CType::defaultValueImpl(ctx);
        return memory::any(m_default);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void constructDefaultOwnedValue(void* ptr) const override {
        this->constructNativeCopy(ptr, m_default);
    }
#endif
    bool supportsDirectNativeAssignment() const noexcept override {
        return this->NATIVE_ASSIGNMENT_POSSIBLE;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::INTEGER;
    }
    std::optional<CNumericBounds> capNumericBounds() const noexcept {
        return CNumericBounds{static_cast<long double>(m_min), static_cast<long double>(m_max)};
    }
    T minimum() const noexcept {
        return m_min;
    }
    T maximum() const noexcept {
        return m_max;
    }
    T initialValue() const noexcept {
        return m_default;
    }
    bool equals(const CType& rhs) const noexcept override {
        auto p = object_cast<const CIntegerType>(&rhs);
        return p && p->m_min == m_min && p->m_max == m_max && p->m_default == m_default;
    }
    bool supportsResultValueOperations() const noexcept override {
        return serialization::detail::NativeBinaryScalar<T>;
    }
    typename CType::OperationResult validateImpl(const void* value_ptr,
                                                 CCallStackDebugContext& ctx) const override {
        if (!supportsResultValueOperations() || !value_ptr)
            return CNativeTypeBase<T>::validateImpl(value_ptr, ctx);
        const T v = *static_cast<const T*>(value_ptr);
        if (v < m_min || v > m_max)
            LO6RS_FAIL(
                ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "integer outside semantic range"));
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void validate(const void* value_ptr) const override {
        const T v = *static_cast<const T*>(value_ptr);
        if (v < m_min || v > m_max)
            throw std::out_of_range("integer outside semantic range");
    }
#endif
};
template <std::integral T>
    requires(!std::same_as<T, bool>)
[[nodiscard]] CResult<TypedType<T>>
tryIntegerType(T min = std::numeric_limits<T>::lowest(), T max = std::numeric_limits<T>::max(),
               std::type_identity_t<std::optional<T>> initial = {}) {
    return CIntegerType<T>::tryCreate(min, max, initial);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <std::integral T>
    requires(!std::same_as<T, bool>)
TypedType<T> integer_type(T min = std::numeric_limits<T>::lowest(),
                          T max = std::numeric_limits<T>::max(),
                          std::type_identity_t<std::optional<T>> initial = {}) {
    return make_type<CIntegerType<T>>(min, max, initial);
}
#endif
inline TypedType<std::string> string_type() {
    return make_type<CNativeType<std::string>>();
}
template <std::floating_point T>
class CFloatType final : public CCapabilityType<CFloatType<T>, CNativeTypeBase<T>> {
    T m_min, m_max, m_default;

    class CValidated {
        friend class CFloatType;
        CValidated() = default;
    };
    static T defaultFor(T min, T max, std::optional<T> initial) {
        return initial.value_or(min > 0 ? min : max < 0 ? max : T{});
    }

public:
    CFloatType(CValidated, T min, T max, T initial) : m_min(min), m_max(max), m_default(initial) {}
    [[nodiscard]] static CResult<TypedType<T>> tryCreate(T min, T max, std::optional<T> initial) {
        CCallStackDebugContext ctx;
        if (!(min <= max))
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "invalid floating bounds"));
        const T value = defaultFor(min, max, initial);
        if (!(value >= min && value <= max))
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "float outside semantic range"));
        return make_type<CFloatType>(CValidated{}, min, max, value);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CFloatType(T min, T max, std::optional<T> initial = {})
        : m_min(min), m_max(max), m_default(initial.value_or(min > 0   ? min
                                                             : max < 0 ? max
                                                                       : T{})) {
        if (!(min <= max))
            throw std::invalid_argument("invalid floating bounds");
        validate(&m_default);
    }
    /// @exceptionsonly
    memory::any defaultValue() const override {
        return m_default;
    }
#endif
    CResult<memory::any> defaultValueImpl(CCallStackDebugContext& ctx) const override {
        if (!supportsResultValueOperations())
            return CType::defaultValueImpl(ctx);
        return memory::any(m_default);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void constructDefaultOwnedValue(void* ptr) const override {
        this->constructNativeCopy(ptr, m_default);
    }
#endif
    bool supportsDirectNativeAssignment() const noexcept override {
        return this->NATIVE_ASSIGNMENT_POSSIBLE;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::FLOATING;
    }
    std::optional<CNumericBounds> capNumericBounds() const noexcept {
        return CNumericBounds{static_cast<long double>(m_min), static_cast<long double>(m_max)};
    }
    T minimum() const noexcept {
        return m_min;
    }
    T maximum() const noexcept {
        return m_max;
    }
    T initialValue() const noexcept {
        return m_default;
    }
    bool equals(const CType& r) const noexcept override {
        auto p = object_cast<const CFloatType>(&r);
        return p && p->m_min == m_min && p->m_max == m_max && p->m_default == m_default;
    }
    bool supportsResultValueOperations() const noexcept override {
        return serialization::detail::NativeBinaryScalar<T>;
    }
    typename CType::OperationResult validateImpl(const void* v_ptr,
                                                 CCallStackDebugContext& ctx) const override {
        if (!supportsResultValueOperations() || !v_ptr)
            return CNativeTypeBase<T>::validateImpl(v_ptr, ctx);
        const auto x = *static_cast<const T*>(v_ptr);
        if (!(x >= m_min && x <= m_max))
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "float outside semantic range"));
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void validate(const void* v_ptr) const override {
        auto x = *static_cast<const T*>(v_ptr);
        if (!(x >= m_min && x <= m_max))
            throw std::out_of_range("float outside semantic range");
    }
#endif
};
template <std::floating_point T>
[[nodiscard]] CResult<TypedType<T>>
tryFloatType(T min = std::numeric_limits<T>::lowest(), T max = std::numeric_limits<T>::max(),
             std::type_identity_t<std::optional<T>> initial = {}) {
    return CFloatType<T>::tryCreate(min, max, initial);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <std::floating_point T>
TypedType<T> float_type(T min = std::numeric_limits<T>::lowest(),
                        T max = std::numeric_limits<T>::max(),
                        std::type_identity_t<std::optional<T>> initial = {}) {
    return make_type<CFloatType<T>>(min, max, initial);
}
#endif
inline TypedType<void> void_type() {
    return value_type<void>();
}
template <class T>
    requires std::copy_constructible<T> && std::equality_comparable<T>
class CDefaultValueType final : public CNativeTypeBase<T> {
    T m_default;
    static T store(T value) {
        if constexpr (memory::is_pmr_value<T>)
            return T(value, memory::resource());
        else
            return value;
    }

public:
    LO6RS_DECLARE_NATIVE_CAST(CDefaultValueType, CNativeTypeBase<T>);
    bool supportsResultValueOperations() const noexcept override {
        return detail::result_native_scalar<T>;
    }
    explicit CDefaultValueType(T value) : m_default(store(std::move(value))) {}
    const T& initialValue() const noexcept {
        return m_default;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    memory::any defaultValue() const override {
        return this->copyValue(&m_default);
    }
#endif
    CResult<memory::any> defaultValueImpl(CCallStackDebugContext& ctx) const override {
        return this->copyValueImpl(&m_default, ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void constructDefaultOwnedValue(void* ptr) const override {
        if constexpr (std::is_same_v<T, memory::any>)
            CType::constructDefaultOwnedValue(ptr);
        else
            this->constructNativeCopy(ptr, m_default);
    }
#endif
    bool supportsDirectNativeAssignment() const noexcept override {
        return this->NATIVE_ASSIGNMENT_POSSIBLE;
    }
    bool equals(const CType& other) const noexcept override {
        auto p = object_cast<const CDefaultValueType>(&other);
        if (!p)
            return false;
#if LO6RS_HAS_EXCEPTIONS
        try {
            return p->m_default == m_default;
        } catch (...) {
            return false;
        }
#else
        return p->m_default == m_default;
#endif
    }
};
template <class T>
    requires std::copy_constructible<T> && std::equality_comparable<T>
TypedType<T> value_type(T initial) {
    return make_type<CDefaultValueType<T>>(std::move(initial));
}
inline TypedType<bool> boolean_type() {
    return value_type<bool>();
}
inline TypedType<bool> boolean_type(bool initial_bool) {
    return initial_bool ? value_type(true) : boolean_type();
}
} // namespace lo6rs
