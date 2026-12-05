#pragma once

#include <ilcpl/native_function.hpp>

#include <functional>

namespace ilcpl {
namespace object_call_detail {

template <auto Method, ReturnLifetime Lifetime, class Receiver, class R, bool Noexcept,
          class... Args>
struct MethodBinding : Signature<R, Noexcept, Args...> {
    static_assert((Lifetime == ReturnLifetime::none &&
                   (std::is_void_v<R> || function_detail::direct_type<R> ||
                    owned_class_return<R>)) ||
                      (Lifetime != ReturnLifetime::none && indirect_return<R>),
                  "reference and pointer returns require an explicit lifetime contract");
    static void register_types(CTypeCatalog& catalog) {
        Signature<R, Noexcept, Args...>::register_types(catalog);
        catalog.registerType<Receiver>();
        catalog.registerType<decltype(Method)>();
    }
    static ArgumentMatch assess_receiver(const ObjectHandle& receiver) {
        if (!receiver.template get_compatible<Receiver>())
            return {{}, ConversionError::incompatible};
        const bool qualification = std::is_const_v<Receiver> && !receiver.is_const();
        if (receiver.type() != type_id<std::remove_const_t<Receiver>>()) {
            ArgumentMatch match{{ConversionRank::lossless}, ConversionError::none};
            match.score.qualification_penalty = qualification ? 1u : 0u;
            return match;
        }
        return {{qualification ? ConversionRank::promotion : ConversionRank::preferred},
                ConversionError::none};
    }
    static InvocationResult invoke(ObjectRegistry& objects, const ObjectHandle& receiver,
                                   std::span<const BoundaryValue> arguments,
                                   ConversionPolicy policy, std::pmr::memory_resource* resource) {
        auto retained = receiver;
        auto* self = retained.template get_compatible<Receiver>();
        if (!self)
            return failure(InvocationError::invalid_receiver);
        if constexpr (Lifetime == ReturnLifetime::receiver)
            if (!objects.contains(receiver))
                return failure(InvocationError::invalid_return_lifetime);
        return object_call_detail::invoke<Args...>(
            objects,
            [&](auto&&... args) -> InvocationResult {
                if constexpr (std::is_void_v<R>) {
                    std::invoke(Method, *self, std::forward<decltype(args)>(args)...);
                    return {};
                } else if constexpr (function_detail::direct_type<R>) {
                    return function_detail::return_value<R>(
                        std::invoke(Method, *self, std::forward<decltype(args)>(args)...),
                        resource);
                } else if constexpr (indirect_return<R>) {
                    return reference_result<R, Lifetime>(
                        objects, std::invoke(Method, *self, std::forward<decltype(args)>(args)...),
                        retained);
                } else {
                    return owned_result<R>(
                        objects, std::invoke(Method, *self, std::forward<decltype(args)>(args)...));
                }
            },
            arguments, policy);
    }
};

template <auto Method, ReturnLifetime Lifetime, class Pointer = decltype(Method)>
struct MethodTraits;
template <auto Method, ReturnLifetime Lifetime, class C, class R, class... Args>
struct MethodTraits<Method, Lifetime, R (C::*)(Args...)>
    : MethodBinding<Method, Lifetime, C, R, false, Args...> {
    using Receiver = C;
};
template <auto Method, ReturnLifetime Lifetime, class C, class R, class... Args>
struct MethodTraits<Method, Lifetime, R (C::*)(Args...) const>
    : MethodBinding<Method, Lifetime, const C, R, false, Args...> {
    using Receiver = const C;
};
template <auto Method, ReturnLifetime Lifetime, class C, class R, class... Args>
struct MethodTraits<Method, Lifetime, R (C::*)(Args...) noexcept>
    : MethodBinding<Method, Lifetime, C, R, true, Args...> {
    using Receiver = C;
};
template <auto Method, ReturnLifetime Lifetime, class C, class R, class... Args>
struct MethodTraits<Method, Lifetime, R (C::*)(Args...) const noexcept>
    : MethodBinding<Method, Lifetime, const C, R, true, Args...> {
    using Receiver = const C;
};

template <class T, class... Args>
struct ConstructorBinding : Signature<T, std::is_nothrow_constructible_v<T, Args...>, Args...> {
    static_assert(std::is_constructible_v<T, Args...>);
    static InvocationResult invoke(ObjectRegistry& objects,
                                   std::span<const BoundaryValue> arguments,
                                   ConversionPolicy policy) {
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
    template <auto Method, ReturnLifetime Lifetime = ReturnLifetime::none>
    static CMethod bind(CTypeCatalog& catalog) {
        static_assert(Method != nullptr);
        using B = object_call_detail::MethodTraits<Method, Lifetime>;
        B::register_types(catalog);
        return {&native_type<typename B::Receiver>(), &B::signature, &B::assess_receiver,
                &B::assess, &B::invoke};
    }
    [[nodiscard]] const CNativeType& receiver_type() const noexcept {
        return *receiver_;
    }
    [[nodiscard]] const CFunctionSignature& signature() const noexcept {
        return *signature_;
    }
    [[nodiscard]] ArgumentMatch assess_receiver(const ObjectHandle& receiver) const {
        return receiver_assessor_(receiver);
    }
    [[nodiscard]] ArgumentMatch assess_argument(std::size_t index, const BoundaryValue& value,
                                                ConversionPolicy policy = {}) const {
        return assessor_(index, value, policy);
    }
    [[nodiscard]] InvocationResult
    invoke(ObjectRegistry& objects, const ObjectHandle& receiver,
           std::span<const BoundaryValue> arguments, ConversionPolicy policy = {},
           std::pmr::memory_resource* resource = std::pmr::get_default_resource()) const {
        return invoker_(objects, receiver, arguments, policy, resource);
    }

private:
    using ReceiverAssessor = ArgumentMatch (*)(const ObjectHandle&);
    using Assessor = ArgumentMatch (*)(std::size_t, const BoundaryValue&, ConversionPolicy);
    using Invoker = InvocationResult (*)(ObjectRegistry&, const ObjectHandle&,
                                         std::span<const BoundaryValue>, ConversionPolicy,
                                         std::pmr::memory_resource*);
    CMethod(const CNativeType* receiver, const CFunctionSignature* signature,
            ReceiverAssessor receiver_assessor, Assessor assessor, Invoker invoker) noexcept
        : receiver_(receiver), signature_(signature), receiver_assessor_(receiver_assessor),
          assessor_(assessor), invoker_(invoker) {}
    const CNativeType* receiver_;
    const CFunctionSignature* signature_;
    ReceiverAssessor receiver_assessor_;
    Assessor assessor_;
    Invoker invoker_;
};

/// An explicitly exposed native construction signature. The result is an owned
/// handle. Construction occurs only after every argument has been validated.
class CConstructor {
public:
    template <class T, class... Args> static CConstructor bind(CTypeCatalog& catalog) {
        using B = object_call_detail::ConstructorBinding<T, Args...>;
        B::register_types(catalog);
        return {&B::signature, &B::assess, &B::invoke};
    }
    [[nodiscard]] const CFunctionSignature& signature() const noexcept {
        return *signature_;
    }
    [[nodiscard]] ArgumentMatch assess_argument(std::size_t index, const BoundaryValue& value,
                                                ConversionPolicy policy = {}) const {
        return assessor_(index, value, policy);
    }
    [[nodiscard]] InvocationResult invoke(ObjectRegistry& objects,
                                          std::span<const BoundaryValue> arguments,
                                          ConversionPolicy policy = {}) const {
        return invoker_(objects, arguments, policy);
    }

private:
    using Assessor = ArgumentMatch (*)(std::size_t, const BoundaryValue&, ConversionPolicy);
    using Invoker = InvocationResult (*)(ObjectRegistry&, std::span<const BoundaryValue>,
                                         ConversionPolicy);
    CConstructor(const CFunctionSignature* signature, Assessor assessor, Invoker invoker) noexcept
        : signature_(signature), assessor_(assessor), invoker_(invoker) {}
    const CFunctionSignature* signature_;
    Assessor assessor_;
    Invoker invoker_;
};
} // namespace ilcpl
