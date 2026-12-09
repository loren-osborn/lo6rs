#pragma once

#include <ilcpl/native_call.hpp>

namespace ilcpl {
namespace object_call_detail {

// Free and member functions share argument preparation and ranking.
template <auto Function, ReturnLifetime Lifetime, class R, bool Noexcept, class... Args>
struct CFreeFunctionBinding : CSignature<R, Noexcept, Args...> {
    static_assert(
        (Lifetime == ReturnLifetime::NONE &&
         (std::is_void_v<R> || function_detail::DIRECT_TYPE<R> || OWNED_CLASS_RETURN<R>)) ||
            (Lifetime == ReturnLifetime::REGISTERED_OBJECT && INDIRECT_RETURN<R>),
        "non-owning free-function results require the registered_object lifetime contract");
    static constexpr bool REQUIRES_REGISTRY =
        !(function_detail::DIRECT_TYPE<Args> && ...) ||
        (!std::is_void_v<R> && !function_detail::DIRECT_TYPE<R>);
    static void registerTypes(CTypeCatalog& catalog) {
        CSignature<R, Noexcept, Args...>::registerTypes(catalog);
        catalog.registerType<decltype(Function)>();
    }
    static CInvocationResult invoke(CObjectRegistry* objects_ptr,
                                    std::span<const BoundaryValue> arguments,
                                    CConversionPolicy policy,
                                    std::pmr::memory_resource* resource_ptr) {
        if (arguments.size() != sizeof...(Args))
            return failure(InvocationError::WRONG_ARITY);
        if (REQUIRES_REGISTRY && !objects_ptr)
            return failure(InvocationError::MISSING_OBJECT_REGISTRY);
        auto callable = [&](auto&&... args) -> CInvocationResult {
            if constexpr (std::is_void_v<R>) {
                Function(std::forward<decltype(args)>(args)...);
                return {};
            } else if constexpr (function_detail::DIRECT_TYPE<R>) {
                return function_detail::return_value<R>(
                    Function(std::forward<decltype(args)>(args)...), resource_ptr);
            } else if constexpr (INDIRECT_RETURN<R>) {
                return reference_result<R, Lifetime>(
                    *objects_ptr, Function(std::forward<decltype(args)>(args)...));
            } else {
                return owned_result<R>(*objects_ptr,
                                       Function(std::forward<decltype(args)>(args)...));
            }
        };
        if (objects_ptr)
            return object_call_detail::invoke<Args...>(*objects_ptr, callable, arguments, policy);
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
        try {
            return call<Args...>(callable, arguments, policy, std::index_sequence_for<Args...>{});
        } catch (...) {
            return failure(InvocationError::NATIVE_EXCEPTION);
        }
#else
        return call<Args...>(callable, arguments, policy, std::index_sequence_for<Args...>{});
#endif
    }
};

template <auto Function, ReturnLifetime Lifetime, class Pointer = decltype(Function)>
struct CFunctionBinding;
template <auto Function, ReturnLifetime Lifetime, class R, class... Args>
struct CFunctionBinding<Function, Lifetime, R (*)(Args...)>
    : CFreeFunctionBinding<Function, Lifetime, R, false, Args...> {};
template <auto Function, ReturnLifetime Lifetime, class R, class... Args>
struct CFunctionBinding<Function, Lifetime, R (*)(Args...) noexcept>
    : CFreeFunctionBinding<Function, Lifetime, R, true, Args...> {};

} // namespace object_call_detail

/// Descriptor of an explicitly registered ordinary C++ free/static function.
/// The exact typed function is selected by the application at compile time.
/// Signature metadata has static storage and does not borrow the catalog.
class CFunction {
public:
    template <auto Function, ReturnLifetime Lifetime = ReturnLifetime::NONE>
    [[nodiscard]] static CFunction bind(CTypeCatalog& catalog) {
        static_assert(Function != nullptr, "A registered function must not be null");
        using B = object_call_detail::CFunctionBinding<Function, Lifetime>;
        B::registerTypes(catalog);
        return CFunction{&B::SIGNATURE, &B::invoke, &B::assess};
    }
    [[nodiscard]] const CFunctionSignature& signature() const noexcept {
        return *m_pSignature;
    }
    [[nodiscard]] CArgumentMatch assessArgument(std::size_t index, const BoundaryValue& value,
                                                CConversionPolicy policy = {}) const {
        return m_pAssess(index, value, policy);
    }
    [[nodiscard]] CInvocationResult
    invoke(std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
           std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) const {
        return m_pInvoke(nullptr, arguments, policy, resource_ptr);
    }
    [[nodiscard]] CInvocationResult
    invoke(CObjectRegistry& objects, std::span<const BoundaryValue> arguments,
           CConversionPolicy policy = {},
           std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) const {
        return m_pInvoke(&objects, arguments, policy, resource_ptr);
    }

private:
    using Invoker = CInvocationResult (*)(CObjectRegistry*, std::span<const BoundaryValue>,
                                          CConversionPolicy, std::pmr::memory_resource*);
    using Assessor = CArgumentMatch (*)(std::size_t, const BoundaryValue&, CConversionPolicy);
    CFunction(const CFunctionSignature* signature_ptr, Invoker invoke_ptr,
              Assessor assess_ptr) noexcept
        : m_pSignature(signature_ptr), m_pInvoke(invoke_ptr), m_pAssess(assess_ptr) {}
    const CFunctionSignature* m_pSignature;
    Invoker m_pInvoke;
    Assessor m_pAssess;
};

} // namespace ilcpl
