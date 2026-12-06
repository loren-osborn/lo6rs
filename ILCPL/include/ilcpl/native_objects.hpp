#pragma once

#include <ilcpl/native_function.hpp>

#include <functional>

namespace ilcpl {
namespace object_call_detail {

template <auto Method, ReturnLifetime Lifetime, class Receiver, class R, bool Noexcept,
          class... Args>
struct CMethodBinding : CSignature<R, Noexcept, Args...> {
    static_assert((Lifetime == ReturnLifetime::NONE &&
                   (std::is_void_v<R> || function_detail::DIRECT_TYPE<R> ||
                    OWNED_CLASS_RETURN<R>)) ||
                      (Lifetime != ReturnLifetime::NONE && INDIRECT_RETURN<R>),
                  "reference and pointer returns require an explicit lifetime contract");
    static void registerTypes(CTypeCatalog& catalog) {
        CSignature<R, Noexcept, Args...>::registerTypes(catalog);
        catalog.registerType<Receiver>();
        catalog.registerType<decltype(Method)>();
    }
    static CArgumentMatch assessReceiver(const CObjectHandle& receiver) {
        if (!receiver.template getCompatible<Receiver>())
            return {{}, ConversionError::INCOMPATIBLE};
        const bool qualification_bool = std::is_const_v<Receiver> && !receiver.isConst();
        if (receiver.type() != type_id<std::remove_const_t<Receiver>>()) {
            CArgumentMatch match{{ConversionRank::LOSSLESS}, ConversionError::NONE};
            match.m_score.m_qualificationPenalty = qualification_bool ? 1u : 0u;
            return match;
        }
        return {{qualification_bool ? ConversionRank::PROMOTION : ConversionRank::PREFERRED},
                ConversionError::NONE};
    }
    static CInvocationResult invoke(CObjectRegistry& objects, const CObjectHandle& receiver,
                                    std::span<const BoundaryValue> arguments,
                                    CConversionPolicy policy,
                                    std::pmr::memory_resource* resource_ptr) {
        auto retained = receiver;
        auto* self_ptr = retained.template getCompatible<Receiver>();
        if (!self_ptr)
            return failure(InvocationError::INVALID_RECEIVER);
        if constexpr (Lifetime == ReturnLifetime::RECEIVER)
            if (!objects.contains(receiver))
                return failure(InvocationError::INVALID_RETURN_LIFETIME);
        return object_call_detail::invoke<Args...>(
            objects,
            [&](auto&&... args) -> CInvocationResult {
                if constexpr (std::is_void_v<R>) {
                    std::invoke(Method, *self_ptr, std::forward<decltype(args)>(args)...);
                    return {};
                } else if constexpr (function_detail::DIRECT_TYPE<R>) {
                    return function_detail::return_value<R>(
                        std::invoke(Method, *self_ptr, std::forward<decltype(args)>(args)...),
                        resource_ptr);
                } else if constexpr (INDIRECT_RETURN<R>) {
                    return reference_result<R, Lifetime>(
                        objects,
                        std::invoke(Method, *self_ptr, std::forward<decltype(args)>(args)...),
                        retained);
                } else {
                    return owned_result<R>(
                        objects,
                        std::invoke(Method, *self_ptr, std::forward<decltype(args)>(args)...));
                }
            },
            arguments, policy);
    }
};

template <auto Method, ReturnLifetime Lifetime, class Pointer = decltype(Method)>
struct CMethodTraits;
template <auto Method, ReturnLifetime Lifetime, class C, class R, class... Args>
struct CMethodTraits<Method, Lifetime, R (C::*)(Args...)>
    : CMethodBinding<Method, Lifetime, C, R, false, Args...> {
    using Receiver = C;
};
template <auto Method, ReturnLifetime Lifetime, class C, class R, class... Args>
struct CMethodTraits<Method, Lifetime, R (C::*)(Args...) const>
    : CMethodBinding<Method, Lifetime, const C, R, false, Args...> {
    using Receiver = const C;
};
template <auto Method, ReturnLifetime Lifetime, class C, class R, class... Args>
struct CMethodTraits<Method, Lifetime, R (C::*)(Args...) noexcept>
    : CMethodBinding<Method, Lifetime, C, R, true, Args...> {
    using Receiver = C;
};
template <auto Method, ReturnLifetime Lifetime, class C, class R, class... Args>
struct CMethodTraits<Method, Lifetime, R (C::*)(Args...) const noexcept>
    : CMethodBinding<Method, Lifetime, const C, R, true, Args...> {
    using Receiver = const C;
};

template <class T, class... Args>
struct CConstructorBinding : CSignature<T, std::is_nothrow_constructible_v<T, Args...>, Args...> {
    static_assert(std::is_constructible_v<T, Args...>);
    static CInvocationResult invoke(CObjectRegistry& objects,
                                    std::span<const BoundaryValue> arguments,
                                    CConversionPolicy policy) {
        return object_call_detail::invoke<Args...>(
            objects,
            [&](auto&&... args) {
                return handle_result(objects.make<T>(std::forward<decltype(args)>(args)...));
            },
            arguments, policy);
    }
};
} // namespace object_call_detail

/// An explicitly registered C++ member function. A receiver is checked before
/// argument conversion; const views cannot invoke mutable methods.
class CMethod {
public:
    template <auto Method, ReturnLifetime Lifetime = ReturnLifetime::NONE>
    static CMethod bind(CTypeCatalog& catalog) {
        static_assert(Method != nullptr);
        using B = object_call_detail::CMethodTraits<Method, Lifetime>;
        B::registerTypes(catalog);
        return {&native_type<typename B::Receiver>(), &B::SIGNATURE, &B::assessReceiver, &B::assess,
                &B::invoke};
    }
    [[nodiscard]] const CNativeType& receiverType() const noexcept {
        return *m_pReceiver;
    }
    [[nodiscard]] const CFunctionSignature& signature() const noexcept {
        return *m_pSignature;
    }
    [[nodiscard]] CArgumentMatch assessReceiver(const CObjectHandle& receiver) const {
        return m_pReceiverAssessor(receiver);
    }
    [[nodiscard]] CArgumentMatch assessArgument(std::size_t index, const BoundaryValue& value,
                                                CConversionPolicy policy = {}) const {
        return m_pAssessor(index, value, policy);
    }
    [[nodiscard]] CInvocationResult
    invoke(CObjectRegistry& objects, const CObjectHandle& receiver,
           std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
           std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) const {
        return m_pInvoker(objects, receiver, arguments, policy, resource_ptr);
    }

private:
    using ReceiverAssessor = CArgumentMatch (*)(const CObjectHandle&);
    using Assessor = CArgumentMatch (*)(std::size_t, const BoundaryValue&, CConversionPolicy);
    using Invoker = CInvocationResult (*)(CObjectRegistry&, const CObjectHandle&,
                                          std::span<const BoundaryValue>, CConversionPolicy,
                                          std::pmr::memory_resource*);
    CMethod(const CNativeType* receiver_ptr, const CFunctionSignature* signature_ptr,
            ReceiverAssessor receiver_assessor_ptr, Assessor assessor_ptr,
            Invoker invoker_ptr) noexcept
        : m_pReceiver(receiver_ptr), m_pSignature(signature_ptr),
          m_pReceiverAssessor(receiver_assessor_ptr), m_pAssessor(assessor_ptr),
          m_pInvoker(invoker_ptr) {}
    const CNativeType* m_pReceiver;
    const CFunctionSignature* m_pSignature;
    ReceiverAssessor m_pReceiverAssessor;
    Assessor m_pAssessor;
    Invoker m_pInvoker;
};

/// An explicitly exposed native construction signature. The result is an owned
/// handle. Construction occurs only after every argument has been validated.
class CConstructor {
public:
    template <class T, class... Args> static CConstructor bind(CTypeCatalog& catalog) {
        using B = object_call_detail::CConstructorBinding<T, Args...>;
        B::registerTypes(catalog);
        return {&B::SIGNATURE, &B::assess, &B::invoke};
    }
    [[nodiscard]] const CFunctionSignature& signature() const noexcept {
        return *m_pSignature;
    }
    [[nodiscard]] CArgumentMatch assessArgument(std::size_t index, const BoundaryValue& value,
                                                CConversionPolicy policy = {}) const {
        return m_pAssessor(index, value, policy);
    }
    [[nodiscard]] CInvocationResult invoke(CObjectRegistry& objects,
                                           std::span<const BoundaryValue> arguments,
                                           CConversionPolicy policy = {}) const {
        return m_pInvoker(objects, arguments, policy);
    }

private:
    using Assessor = CArgumentMatch (*)(std::size_t, const BoundaryValue&, CConversionPolicy);
    using Invoker = CInvocationResult (*)(CObjectRegistry&, std::span<const BoundaryValue>,
                                          CConversionPolicy);
    CConstructor(const CFunctionSignature* signature_ptr, Assessor assessor_ptr,
                 Invoker invoker_ptr) noexcept
        : m_pSignature(signature_ptr), m_pAssessor(assessor_ptr), m_pInvoker(invoker_ptr) {}
    const CFunctionSignature* m_pSignature;
    Assessor m_pAssessor;
    Invoker m_pInvoker;
};
} // namespace ilcpl
