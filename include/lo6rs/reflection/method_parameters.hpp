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
    const CObject* m_pObject{};
    bool m_bReadOnly{};
};
/// A named invocation parameter; an absent default makes the argument required.
struct CParameter {
    TypePtr m_pType;
    Passing m_passing;
    memory::String m_internalName;
    std::optional<memory::any> m_defaultValue;
};
template <class T> struct CNamedParameter {
    TypedType<T> m_pType;
    memory::String m_internalName;
    std::optional<memory::any> m_defaultValue;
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
template <class T> using StorageType = std::remove_cvref_t<T>;
template <class A> class CArgumentHolder {
    using T = StorageType<A>;
    std::conditional_t<std::is_abstract_v<T>, std::nullptr_t, std::optional<T>> m_own{};
    const T* m_pPtr{};
    T* m_pMutablePtr{};

public:
    CArgumentHolder(const memory::any& a, const CType& type) {
        static_assert(!std::is_rvalue_reference_v<A>, "rvalue reference methods are not supported");
        if constexpr (passing<A> == Passing::MUTABLE_REFERENCE) {
            if (auto p = memory::any_cast<std::reference_wrapper<T>>(&a))
                m_pMutablePtr = &p->get();
            else if constexpr (std::derived_from<T, CObject>) {
                auto reference_ptr = memory::any_cast<CObjectRef>(&a);
                if (!reference_ptr || reference_ptr->m_bReadOnly || !reference_ptr->m_pObject)
                    throw std::invalid_argument("mutable object reference required");
                auto object = dynamic_cast<const T*>(reference_ptr->m_pObject);
                if (!object)
                    throw std::invalid_argument("incompatible object reference");
                m_pMutablePtr = const_cast<T*>(object);
            } else
                throw std::invalid_argument("mutable argument requires a native reference");
            m_pPtr = m_pMutablePtr;
        } else {
            if (auto p = memory::any_cast<T>(&a))
                m_pPtr = p;
            else if (auto reference = memory::any_cast<std::reference_wrapper<T>>(&a))
                m_pPtr = &reference->get();
            else if (auto constant_reference =
                         memory::any_cast<std::reference_wrapper<const T>>(&a))
                m_pPtr = &constant_reference->get();
            else if constexpr (passing<A> == Passing::CONST_REFERENCE &&
                               std::derived_from<T, CObject>) {
                auto reference_ptr = memory::any_cast<CObjectRef>(&a);
                if (!reference_ptr || !reference_ptr->m_pObject)
                    throw std::invalid_argument("object reference required");
                m_pPtr = dynamic_cast<const T*>(reference_ptr->m_pObject);
                if (!m_pPtr)
                    throw std::invalid_argument("incompatible object reference");
            } else if constexpr (std::is_pointer_v<T> &&
                                 std::derived_from<std::remove_cv_t<std::remove_pointer_t<T>>,
                                                   CObject>) {
                if (auto reference_ptr = memory::any_cast<CObjectRef>(&a)) {
                    if (reference_ptr->m_bReadOnly && !std::is_const_v<std::remove_pointer_t<T>>)
                        throw std::invalid_argument("const object argument");
                    auto object = dynamic_cast<T>(const_cast<CObject*>(reference_ptr->m_pObject));
                    if (reference_ptr->m_pObject && !object)
                        throw std::invalid_argument("incompatible object argument");
                    m_own.emplace(object);
                } else
                    throw std::invalid_argument("argument native type mismatch");
            } else
                throw std::invalid_argument("argument native type mismatch");
        }
        if constexpr (!(std::is_lvalue_reference_v<A> && std::derived_from<T, CObject>))
            type.validate(m_pPtr ? m_pPtr : &*m_own);
    }
    decltype(auto) get() {
        if constexpr (passing<A> == Passing::MUTABLE_REFERENCE)
            return *m_pMutablePtr;
        else if constexpr (passing<A> == Passing::CONST_REFERENCE) {
            if constexpr (std::is_abstract_v<T>)
                return static_cast<const T&>(*m_pPtr);
            else
                return static_cast<const T&>(m_pPtr ? *m_pPtr : *m_own);
        } else
            return T(m_pPtr ? *m_pPtr : *m_own);
    }
};
} // namespace detail
} // namespace lo6rs
