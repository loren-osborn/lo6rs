/** @file
 * @brief Standard-compatible type-erased value storage.
 */
#pragma once
#include <lo6rs/config.hpp>
#include <any>

#if defined(LO6RS_USE_BOOST_ANY) && LO6RS_USE_BOOST_ANY
#include <boost/any.hpp>
#include <initializer_list>
#include <type_traits>
#if LO6RS_HAS_RTTI
#include <typeinfo>
#endif
#include <utility>

namespace lo6rs::memory {
using std::bad_any_cast;

class any;
template <class T> T* any_cast(any*) noexcept;
template <class T> const T* any_cast(const any*) noexcept;

namespace detail {
template <class T> inline constexpr bool is_any_in_place = false;
template <class T> inline constexpr bool is_any_in_place<std::in_place_type_t<T>> = true;
} // namespace detail

// Temporary compatibility backend. Boost.Any owns and copies the payload.
class any {
    boost::any m_value;

    template <class T> friend T* any_cast(any*) noexcept;
    template <class T> friend const T* any_cast(const any*) noexcept;

    template <class T, class... Args> T& replace(Args&&... args) {
        reset();
        // Boost.Any has no native emplacement API. Construct a temporary and
        // transfer it, using a copy if the type does not support moves.
        T temporary(std::forward<Args>(args)...);
        if constexpr (std::is_move_constructible_v<T>)
            m_value = std::move(temporary);
        else
            m_value = std::as_const(temporary);
        return *boost::any_cast<T>(&m_value);
    }

public:
    any() noexcept = default;
    any(const any&) = default;
    any(any&&) noexcept = default;
    any& operator=(const any&) = default;
    any& operator=(any&&) noexcept = default;

    template <class T, class U = std::decay_t<T>>
        requires(!std::is_same_v<U, any> && !detail::is_any_in_place<U> &&
                 std::is_copy_constructible_v<U> && std::is_constructible_v<U, T>)
    any(T&& value) : m_value(std::forward<T>(value)) {}

    template <class T, class... Args, class U = std::decay_t<T>>
        requires(std::is_copy_constructible_v<U> && std::is_constructible_v<U, Args...>)
    explicit any(std::in_place_type_t<T>, Args&&... args) {
        replace<U>(std::forward<Args>(args)...);
    }

    template <class T, class E, class... Args, class U = std::decay_t<T>>
        requires(std::is_copy_constructible_v<U> &&
                 std::is_constructible_v<U, std::initializer_list<E>&, Args...>)
    explicit any(std::in_place_type_t<T>, std::initializer_list<E> list, Args&&... args) {
        replace<U>(list, std::forward<Args>(args)...);
    }

    template <class T, class U = std::decay_t<T>>
        requires(!std::is_same_v<U, any> && std::is_copy_constructible_v<U> &&
                 std::is_constructible_v<U, T>)
    any& operator=(T&& value) {
        any(std::forward<T>(value)).swap(*this);
        return *this;
    }

    template <class T, class... Args, class U = std::decay_t<T>>
        requires(std::is_copy_constructible_v<U> && std::is_constructible_v<U, Args...>)
    U& emplace(Args&&... args) {
        return replace<U>(std::forward<Args>(args)...);
    }

    template <class T, class E, class... Args, class U = std::decay_t<T>>
        requires(std::is_copy_constructible_v<U> &&
                 std::is_constructible_v<U, std::initializer_list<E>&, Args...>)
    U& emplace(std::initializer_list<E> list, Args&&... args) {
        return replace<U>(list, std::forward<Args>(args)...);
    }

    void reset() noexcept {
        m_value.clear();
    }
    void swap(any& other) noexcept {
        m_value.swap(other.m_value);
    }
    bool has_value() const noexcept {
        return !m_value.empty();
    }
#if LO6RS_HAS_RTTI
    const std::type_info& type() const noexcept {
        return m_value.type();
    }
#endif
};

inline void swap(any& left, any& right) noexcept {
    left.swap(right);
}

template <class T> T* any_cast(any* value) noexcept {
    static_assert(std::is_object_v<T>);
    // Boost's cast instantiates a holder for T even if T cannot be stored.
    // Such types can never match; std::any permits this query.
    using U = std::remove_cv_t<T>;
    if constexpr (!std::is_copy_constructible_v<U> || !std::is_same_v<std::decay_t<T>, U>)
        return nullptr;
    else
        return value ? boost::any_cast<U>(&value->m_value) : nullptr;
}
template <class T> const T* any_cast(const any* value) noexcept {
    static_assert(std::is_object_v<T>);
    // Boost's cast instantiates a holder for T even if T cannot be stored.
    // Such types can never match; std::any permits this query.
    using U = std::remove_cv_t<T>;
    if constexpr (!std::is_copy_constructible_v<U> || !std::is_same_v<std::decay_t<T>, U>)
        return nullptr;
    else
        return value ? boost::any_cast<U>(&value->m_value) : nullptr;
}

template <class T> T any_cast(any& value) {
    auto* p = any_cast<std::remove_cvref_t<T>>(&value);
    if (!p)
        throw bad_any_cast();
    return static_cast<T>(*p);
}
template <class T> T any_cast(const any& value) {
    const auto* p = any_cast<std::remove_cvref_t<T>>(&value);
    if (!p)
        throw bad_any_cast();
    return static_cast<T>(*p);
}
template <class T> T any_cast(any&& value) {
    auto* p = any_cast<std::remove_cvref_t<T>>(&value);
    if (!p)
        throw bad_any_cast();
    return static_cast<T>(std::move(*p));
}

template <class T, class... Args>
    requires(std::is_copy_constructible_v<std::decay_t<T>> &&
             std::is_constructible_v<std::decay_t<T>, Args...>)
any make_any(Args&&... args) {
    return any(std::in_place_type<T>, std::forward<Args>(args)...);
}
template <class T, class E, class... Args>
    requires(std::is_copy_constructible_v<std::decay_t<T>> &&
             std::is_constructible_v<std::decay_t<T>, std::initializer_list<E>&, Args...>)
any make_any(std::initializer_list<E> list, Args&&... args) {
    return any(std::in_place_type<T>, list, std::forward<Args>(args)...);
}
} // namespace lo6rs::memory
#else
namespace lo6rs::memory {
/// Type-erased value storage; currently identical to the standard-library type.
using any = std::any;
using std::any_cast;
using std::bad_any_cast;
using std::make_any;
} // namespace lo6rs::memory
#endif
