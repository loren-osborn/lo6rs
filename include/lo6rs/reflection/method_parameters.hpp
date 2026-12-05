/** @file
 * @brief Method signature policies, parameters and native argument conversion.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>
#include <lo6rs/reflection/object.hpp>

namespace lo6rs {
/// Native method calling convention, separate from semantic value type.
enum class Passing { VALUE, MUTABLE_REFERENCE, CONST_REFERENCE };

/// Policy for a generated virtual override. Unknown-class behavior is supplied
/// separately by the method row's explicit fallback body.
enum class RuntimeOverride { REQUIRED, FALLBACK_ALLOWED };
namespace detail {
// Token-pasted identifiers give a useful diagnostic for invalid policy tokens,
// including C++ keywords such as true/false on compilers with short macro traces.
inline constexpr auto RuntimeOverride_required = RuntimeOverride::REQUIRED;
inline constexpr auto RuntimeOverride_fallback_allowed = RuntimeOverride::FALLBACK_ALLOWED;
} // namespace detail

struct CObjectRef {
    const CObject* object{};
    bool read_only{};
};
/// A named invocation parameter; an absent default makes the argument required.
struct Parameter {
    TypePtr type;
    Passing passing;
    memory::String internal_name;
    std::optional<memory::any> default_value;
};
template <class T> struct CNamedParameter {
    TypedType<T> type;
    memory::String internal_name;
    std::optional<memory::any> default_value;
};
template <class T> CNamedParameter<T> parameter(std::string_view name, TypedType<T> type) {
    return {std::move(type), memory::String(name), std::nullopt};
}
template <class T>
CNamedParameter<T> parameter(std::string_view name, TypedType<T> type,
                            std::type_identity_t<T> initial) {
    return {std::move(type), memory::String(name), memory::any(std::move(initial))};
}
namespace detail {
template <class T>
constexpr Passing passing =
    std::is_lvalue_reference_v<T>
        ? (std::is_const_v<std::remove_reference_t<T>> ? Passing::CONST_REFERENCE
                                                       : Passing::MUTABLE_REFERENCE)
        : Passing::VALUE;
template <class T> using storage_t = std::remove_cvref_t<T>;
template <class A> class CArgumentHolder {
    using T = storage_t<A>;
    std::conditional_t<std::is_abstract_v<T>, std::nullptr_t, std::optional<T>> own_{};
    const T* ptr_{};
    T* mutable_ptr_{};

public:
    CArgumentHolder(const memory::any& a, const CType& type) {
        static_assert(!std::is_rvalue_reference_v<A>, "rvalue reference methods are not supported");
        if constexpr (passing<A> == Passing::MUTABLE_REFERENCE) {
            if (auto p = memory::any_cast<std::reference_wrapper<T>>(&a))
                mutable_ptr_ = &p->get();
            else if constexpr (std::derived_from<T, CObject>) {
                auto r = memory::any_cast<CObjectRef>(&a);
                if (!r || r->read_only || !r->object)
                    throw std::invalid_argument("mutable object reference required");
                auto object = dynamic_cast<const T*>(r->object);
                if (!object)
                    throw std::invalid_argument("incompatible object reference");
                mutable_ptr_ = const_cast<T*>(object);
            } else
                throw std::invalid_argument("mutable argument requires a native reference");
            ptr_ = mutable_ptr_;
        } else {
            if (auto p = memory::any_cast<T>(&a))
                ptr_ = p;
            else if (auto reference = memory::any_cast<std::reference_wrapper<T>>(&a))
                ptr_ = &reference->get();
            else if (auto constant_reference =
                         memory::any_cast<std::reference_wrapper<const T>>(&a))
                ptr_ = &constant_reference->get();
            else if constexpr (passing<A> == Passing::CONST_REFERENCE &&
                               std::derived_from<T, CObject>) {
                auto r = memory::any_cast<CObjectRef>(&a);
                if (!r || !r->object)
                    throw std::invalid_argument("object reference required");
                ptr_ = dynamic_cast<const T*>(r->object);
                if (!ptr_)
                    throw std::invalid_argument("incompatible object reference");
            } else if constexpr (std::is_pointer_v<T> &&
                                 std::derived_from<std::remove_cv_t<std::remove_pointer_t<T>>,
                                                   CObject>) {
                if (auto r = memory::any_cast<CObjectRef>(&a)) {
                    if (r->read_only && !std::is_const_v<std::remove_pointer_t<T>>)
                        throw std::invalid_argument("const object argument");
                    auto object = dynamic_cast<T>(const_cast<CObject*>(r->object));
                    if (r->object && !object)
                        throw std::invalid_argument("incompatible object argument");
                    own_.emplace(object);
                } else
                    throw std::invalid_argument("argument native type mismatch");
            } else
                throw std::invalid_argument("argument native type mismatch");
        }
        if constexpr (!(std::is_lvalue_reference_v<A> && std::derived_from<T, CObject>))
            type.validate(ptr_ ? ptr_ : &*own_);
    }
    decltype(auto) get() {
        if constexpr (passing<A> == Passing::MUTABLE_REFERENCE)
            return *mutable_ptr_;
        else if constexpr (passing<A> == Passing::CONST_REFERENCE) {
            if constexpr (std::is_abstract_v<T>)
                return static_cast<const T&>(*ptr_);
            else
                return static_cast<const T&>(ptr_ ? *ptr_ : *own_);
        } else
            return T(ptr_ ? *ptr_ : *own_);
    }
};
} // namespace detail
} // namespace lo6rs
