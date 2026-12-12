/** @file
 * @brief Method signature policies, parameters and native argument conversion.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>
#include <lo6rs/reflection/object.hpp>
#include <lo6rs/reflection/native_call_value.hpp>

namespace lo6rs {
/// Policy for a generated virtual override. Unknown-class behavior is supplied
/// separately by the method row's explicit fallback body.
enum class RuntimeOverride { REQUIRED, FALLBACK_ALLOWED };
namespace detail {
// Token-pasted identifiers give a useful diagnostic for invalid policy tokens,
// including C++ keywords such as true/false on compilers with short macro traces.
inline constexpr auto RuntimeOverride_required = RuntimeOverride::REQUIRED;
inline constexpr auto RuntimeOverride_fallback_allowed = RuntimeOverride::FALLBACK_ALLOWED;
} // namespace detail

/// Explicit marker for a generated virtual method whose value signature needs
/// no semantic descriptors. Follow it with optional native_parameter rows.
struct CNativeMethodSignature {};
inline constexpr CNativeMethodSignature NATIVE_METHOD_SIGNATURE{};
/// A named invocation parameter; an absent default makes the argument required.
struct CParameter : CObject {
    TypePtr m_pType;
    Passing m_passing;
    memory::String m_internalName;
    std::optional<memory::any> m_defaultValue;
    const CNativeCallValue* m_pNativeValue{};

    CParameter(TypePtr type_ptr = {}, Passing passing = Passing::VALUE, memory::String name = {},
               std::optional<memory::any> default_value = {},
               const CNativeCallValue* native_ptr = nullptr)
        : CObject(ReflectionAccess::DEFINITION), m_pType(std::move(type_ptr)), m_passing(passing),
          m_internalName(std::move(name)), m_defaultValue(std::move(default_value)),
          m_pNativeValue(native_ptr) {}
    static const CClassInfo& staticClassInfo() {
        return detail::descriptor_class<CParameter>();
    }
    LO6RS_DECLARE_NATIVE_CAST(CParameter, CObject);
    const CClassInfo& classInfo() const override {
        return staticClassInfo();
    }
    bool hasDefault() const noexcept {
        return m_defaultValue.has_value();
    }
    /// Owned snapshot, preserving the method's established copy contract.
    std::optional<memory::any> defaultArgument() const {
        if (!m_defaultValue)
            return std::nullopt;
        if (m_pType)
            return m_pType->copyBoxed(*m_defaultValue);
        if (!m_pNativeValue || !m_pNativeValue->m_pCopyBoxed)
            throw std::logic_error("parameter default has no copy contract");
        return m_pNativeValue->m_pCopyBoxed(*m_defaultValue);
    }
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
template <class T> struct CNativeNamedParameter {
    memory::String m_internalName;
    std::optional<memory::any> m_defaultValue;
};
template <class T> CNativeNamedParameter<T> native_parameter(std::string_view name) {
    return {memory::String(name), {}};
}
template <class T>
CNativeNamedParameter<T> native_parameter(std::string_view name, std::type_identity_t<T> initial) {
    return {memory::String(name), memory::any(std::move(initial))};
}
namespace detail {
template <class T>
constexpr Passing passing =
    std::is_lvalue_reference_v<T>
        ? (std::is_const_v<std::remove_reference_t<T>> ? Passing::CONST_REFERENCE
                                                       : Passing::MUTABLE_REFERENCE)
        : Passing::VALUE;
template <class T> using StorageType = std::remove_cvref_t<T>;
template <class A> const CNativeCallValue& native_call_value() {
    using T = StorageType<A>;
    using Object =
        std::remove_cv_t<std::conditional_t<std::is_pointer_v<T>, std::remove_pointer_t<T>, T>>;
    static const CNativeCallValue VALUE = [] {
        CNativeCallValue value{&ilcpl::native_type<T>()};
        if constexpr (std::is_void_v<T>) {
            value.m_pCopyBoxed = [](const memory::any& boxed) -> memory::any {
                if (boxed.has_value())
                    throw std::invalid_argument("void result cannot contain a native value");
                return {};
            };
        } else if constexpr (std::copy_constructible<T> && !std::is_abstract_v<T>) {
            value.m_pCopyBoxed = [](const memory::any& boxed) -> memory::any {
                auto value_ptr = memory::any_cast<T>(&boxed);
                if (!value_ptr)
                    throw std::invalid_argument("native value type mismatch");
                if constexpr (memory::is_pmr_value<T>)
                    return T(*value_ptr, memory::resource());
                else
                    return T(*value_ptr);
            };
        }
        if constexpr (((std::is_pointer_v<T> && !std::is_reference_v<A>) ||
                       (std::is_lvalue_reference_v<A> && !std::is_pointer_v<T>)) &&
                      std::derived_from<Object, CObject>) {
            value.m_pObjectClass = &Object::staticClassInfo;
            value.m_bObjectPointer = std::is_pointer_v<T>;
            value.m_bObjectConst = std::is_pointer_v<T>
                                       ? std::is_const_v<std::remove_pointer_t<T>>
                                       : std::is_const_v<std::remove_reference_t<A>>;
            if constexpr (std::is_pointer_v<T>) {
                value.m_pBoxObject = [](CObjectRef ref) -> memory::any {
                    if (ref.m_bReadOnly && !std::is_const_v<std::remove_pointer_t<T>>)
                        throw std::invalid_argument("const object argument");
                    auto object_ptr =
                        object_cast<std::remove_pointer_t<T>>(const_cast<CObject*>(ref.m_pObject));
                    if (ref.m_pObject && !object_ptr)
                        throw std::invalid_argument("incompatible object argument");
                    return object_ptr;
                };
            }
            value.m_pObjectResult = [](const memory::any& boxed) -> const CObject* {
                if constexpr (std::is_pointer_v<T>)
                    return memory::any_cast<T>(boxed);
                else
                    return &memory::any_cast<std::reference_wrapper<std::remove_reference_t<A>>>(
                                boxed)
                                .get();
            };
        } else if constexpr (std::is_lvalue_reference_v<A> && std::copy_constructible<T>) {
            value.m_pCopyReference = [](const memory::any& boxed) -> memory::any {
                const auto& ref =
                    memory::any_cast<std::reference_wrapper<std::remove_reference_t<A>>>(boxed)
                        .get();
                if constexpr (memory::is_pmr_value<T>)
                    return T(ref, memory::resource());
                else
                    return T(ref);
            };
        }
        return value;
    }();
    return VALUE;
}
template <class A> class CArgumentHolder {
    using T = StorageType<A>;
    std::conditional_t<std::is_abstract_v<T>, std::nullptr_t, std::optional<T>> m_own{};
    const T* m_pPtr{};
    T* m_pMutablePtr{};

public:
    CArgumentHolder(const memory::any& a, const CType* type_ptr) {
        static_assert(!std::is_rvalue_reference_v<A>, "rvalue reference methods are not supported");
        if constexpr (passing<A> == Passing::MUTABLE_REFERENCE) {
            if (auto p = memory::any_cast<std::reference_wrapper<T>>(&a))
                m_pMutablePtr = &p->get();
            else if constexpr (std::derived_from<T, CObject>) {
                auto reference_ptr = memory::any_cast<CObjectRef>(&a);
                if (!reference_ptr || reference_ptr->m_bReadOnly || !reference_ptr->m_pObject)
                    throw std::invalid_argument("mutable object reference required");
                auto object = object_cast<const T>(reference_ptr->m_pObject);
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
                m_pPtr = object_cast<const T>(reference_ptr->m_pObject);
                if (!m_pPtr)
                    throw std::invalid_argument("incompatible object reference");
            } else if constexpr (std::is_pointer_v<T> &&
                                 std::derived_from<std::remove_cv_t<std::remove_pointer_t<T>>,
                                                   CObject>) {
                if (auto reference_ptr = memory::any_cast<CObjectRef>(&a)) {
                    if (reference_ptr->m_bReadOnly && !std::is_const_v<std::remove_pointer_t<T>>)
                        throw std::invalid_argument("const object argument");
                    auto object = object_cast<std::remove_pointer_t<T>>(
                        const_cast<CObject*>(reference_ptr->m_pObject));
                    if (reference_ptr->m_pObject && !object)
                        throw std::invalid_argument("incompatible object argument");
                    m_own.emplace(object);
                } else
                    throw std::invalid_argument("argument native type mismatch");
            } else
                throw std::invalid_argument("argument native type mismatch");
        }
        if constexpr (!(std::is_lvalue_reference_v<A> && std::derived_from<T, CObject>))
            if (type_ptr)
                type_ptr->validate(m_pPtr ? m_pPtr : &*m_own);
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
