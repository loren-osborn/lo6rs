/** @file
 * @brief Integer, floating-point, Boolean and explicitly defaulted value descriptors.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>
#include <limits>

namespace lo6rs {
template <std::integral T>
    requires(!std::same_as<T, bool>)
class CIntegerType final : public CNativeType<T> {
    T min_, max_, default_;

public:
    CIntegerType(T min, T max, std::optional<T> initial = {})
        : min_(min), max_(max), default_(initial.value_or(min > 0   ? min
                                                          : max < 0 ? max
                                                                    : T{})) {
        if (max < min)
            throw std::invalid_argument("inverted bounds");
        validate(&default_);
    }
    memory::any default_value() const override {
        return default_;
    }
    void construct_default_owned_value(void* p) const override {
        this->construct_native_copy(p, default_);
    }
    bool supports_direct_native_assignment() const noexcept override {
        return this->native_assignment_possible;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::integer;
    }
    std::optional<CNumericBounds> numeric_bounds() const noexcept override {
        return CNumericBounds{static_cast<long double>(min_), static_cast<long double>(max_)};
    }
    T minimum() const noexcept {
        return min_;
    }
    T maximum() const noexcept {
        return max_;
    }
    bool equals(const CType& rhs) const noexcept override {
        auto p = dynamic_cast<const CIntegerType*>(&rhs);
        return p && p->min_ == min_ && p->max_ == max_ && p->default_ == default_;
    }
    void validate(const void* value) const override {
        const T v = *static_cast<const T*>(value);
        if (v < min_ || v > max_)
            throw std::out_of_range("integer outside semantic range");
    }
};
template <std::integral T>
    requires(!std::same_as<T, bool>)
TypedType<T> integer_type(T min = std::numeric_limits<T>::lowest(),
                          T max = std::numeric_limits<T>::max(),
                          std::type_identity_t<std::optional<T>> initial = {}) {
    return make_type<CIntegerType<T>>(min, max, initial);
}
inline TypedType<std::string> string_type() {
    return make_type<CNativeType<std::string>>();
}
template <std::floating_point T> class CFloatType final : public CNativeType<T> {
    T min_, max_, default_;

public:
    CFloatType(T min, T max, std::optional<T> initial = {})
        : min_(min), max_(max), default_(initial.value_or(min > 0   ? min
                                                          : max < 0 ? max
                                                                    : T{})) {
        if (!(min <= max))
            throw std::invalid_argument("invalid floating bounds");
        validate(&default_);
    }
    memory::any default_value() const override {
        return default_;
    }
    void construct_default_owned_value(void* p) const override {
        this->construct_native_copy(p, default_);
    }
    bool supports_direct_native_assignment() const noexcept override {
        return this->native_assignment_possible;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::floating;
    }
    std::optional<CNumericBounds> numeric_bounds() const noexcept override {
        return CNumericBounds{static_cast<long double>(min_), static_cast<long double>(max_)};
    }
    T minimum() const noexcept {
        return min_;
    }
    T maximum() const noexcept {
        return max_;
    }
    bool equals(const CType& r) const noexcept override {
        auto p = dynamic_cast<const CFloatType*>(&r);
        return p && p->min_ == min_ && p->max_ == max_ && p->default_ == default_;
    }
    void validate(const void* v) const override {
        auto x = *static_cast<const T*>(v);
        if (!(x >= min_ && x <= max_))
            throw std::out_of_range("float outside semantic range");
    }
};
template <std::floating_point T>
TypedType<T> float_type(T min = std::numeric_limits<T>::lowest(),
                        T max = std::numeric_limits<T>::max(),
                        std::type_identity_t<std::optional<T>> initial = {}) {
    return make_type<CFloatType<T>>(min, max, initial);
}
inline TypedType<void> void_type() {
    return value_type<void>();
}
template <class T>
    requires std::copy_constructible<T> && std::equality_comparable<T>
class CDefaultValueType final : public CNativeType<T> {
    T default_;
    static T store(T value) {
        if constexpr (memory::is_pmr_value<T>)
            return T(value, memory::resource());
        else
            return value;
    }

public:
    explicit CDefaultValueType(T value) : default_(store(std::move(value))) {}
    memory::any default_value() const override {
        return this->copy_value(&default_);
    }
    void construct_default_owned_value(void* p) const override {
        if constexpr (std::is_same_v<T, memory::any>)
            CType::construct_default_owned_value(p);
        else
            this->construct_native_copy(p, default_);
    }
    bool supports_direct_native_assignment() const noexcept override {
        return this->native_assignment_possible;
    }
    bool equals(const CType& other) const noexcept override {
        auto p = dynamic_cast<const CDefaultValueType*>(&other);
        if (!p)
            return false;
        try {
            return p->default_ == default_;
        } catch (...) {
            return false;
        }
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
inline TypedType<bool> boolean_type(bool initial) {
    return initial ? value_type(true) : boolean_type();
}
} // namespace lo6rs
