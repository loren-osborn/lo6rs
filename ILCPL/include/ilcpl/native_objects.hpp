#pragma once

#include <ilcpl/native_function.hpp>

#include <functional>

namespace ilcpl {
namespace object_call_detail {

// Direct primitives use the existing conversion machinery. Native references,
// pointers and copyable class values bind a compatible retained handle instead.
// No copies of native objects are made while assessing overload candidates.
template <class T> struct Argument {
    using U = std::remove_reference_t<T>;
    static constexpr bool direct = function_detail::direct_type<T>;
    static constexpr bool pointer = std::is_pointer_v<T>;
    static constexpr bool reference = std::is_lvalue_reference_v<T>;
    using Target = std::conditional_t<pointer, std::remove_pointer_t<T>,
        std::conditional_t<reference, U, const U>>;
    using Storage = std::conditional_t<direct, T, Target*>;
    static_assert(direct || (!std::is_rvalue_reference_v<T> && std::is_object_v<Target> &&
        !std::is_volatile_v<Target> && !std::is_array_v<Target> &&
        (pointer || reference || std::is_copy_constructible_v<T>)), "unsupported native object argument");
    ConversionResult<Storage> converted;
    ObjectHandle retained;

    static Argument prepare(const BoundaryValue& value, ConversionPolicy policy) {
        using namespace conversion_detail;
        if constexpr (direct) {
            return {convert<T>(value, policy), {}};
        } else {
            if (!valid_policy(policy))
                return {failure<Storage>(ConversionError::invalid_policy), {}};
            if constexpr (pointer) {
                if (std::holds_alternative<Null>(value))
                    return {success(static_cast<Storage>(nullptr), ConversionRank::lossless), {}};
            }
            if (const auto* handle = std::get_if<ObjectHandle>(&value)) {
                if (auto* address = handle->template get_compatible<Target>()) {
                    const auto rank = handle->type() != type_id<std::remove_const_t<Target>>()
                        ? ConversionRank::lossless
                        : (pointer || reference) && std::is_const_v<Target> && !handle->is_const()
                            ? ConversionRank::promotion : ConversionRank::preferred;
                    return {success(address, rank), *handle};
                }
            }
            return {failure<Storage>(ConversionError::incompatible), {}};
        }
    }
    static ArgumentMatch assess(const BoundaryValue& value, ConversionPolicy policy) {
        if constexpr (direct) {
            return function_detail::assess<T>(value, policy);
        } else {
            const auto argument = prepare(value, policy);
            ArgumentMatch match{{argument.converted.rank}, argument.converted.error};
            if constexpr ((pointer || reference) && std::is_const_v<Target>) {
                if (match && argument.retained && !argument.retained.is_const() &&
                    argument.converted.rank == ConversionRank::lossless)
                    match.score.qualification_penalty = 1;
            }
            return match;
        }
    }
    decltype(auto) get() {
        if constexpr (direct || pointer)
            return *converted.value;
        else if constexpr (reference)
            return static_cast<T>(**converted.value);
        else
            return static_cast<const U&>(**converted.value);
    }
};

template <class R, bool Noexcept, class... Args> struct Signature {
    static inline constexpr std::array<CParameter, sizeof...(Args)> parameters{{{&native_type<Args>()}...}};
    static inline constexpr CFunctionSignature signature{&native_type<R>(), parameters, Noexcept};
    static void register_types(TypeCatalog& catalog) {
        catalog.register_type<R>();
        (catalog.register_type<Args>(), ...);
    }
    static ArgumentMatch assess(std::size_t index, const BoundaryValue& value, ConversionPolicy policy) {
        using Assessor = ArgumentMatch (*)(const BoundaryValue&, ConversionPolicy);
        constexpr std::array<Assessor, sizeof...(Args)> assessors{&Argument<Args>::assess...};
        if (index >= assessors.size())
            return {{}, ConversionError::incompatible};
        return assessors[index](value, policy);
    }
};

inline InvocationResult failure(InvocationError error) {
    return {{}, error, {}, ConversionError::none};
}

// Prepare all arguments before executing user code. The callable returns a
// neutral invocation result, allowing constructors to use the same path.
template <class... Args, class Callable, std::size_t... I>
InvocationResult call(Callable&& callable, [[maybe_unused]] std::span<const BoundaryValue> values,
                      [[maybe_unused]] ConversionPolicy policy, std::index_sequence<I...>) {
    [[maybe_unused]] auto prepared = std::tuple{Argument<Args>::prepare(values[I], policy)...};
    InvocationResult result;
    ([&] {
        const auto& converted = std::get<I>(prepared).converted;
        if (!converted && result) {
            result.error = InvocationError::argument_conversion;
            result.argument_index = I;
            result.conversion_error = converted.error;
        }
    }(), ...);
    if (!result)
        return result;
    return std::forward<Callable>(callable)(std::get<I>(prepared).get()...);
}

template <class... Args, class Callable>
InvocationResult invoke(ObjectRegistry& objects, Callable&& callable, std::span<const BoundaryValue> values,
                        ConversionPolicy policy) {
    if (values.size() != sizeof...(Args))
        return failure(InvocationError::wrong_arity);
    auto execution = objects.execution();
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    try {
        return call<Args...>(std::forward<Callable>(callable), values, policy, std::index_sequence_for<Args...>{});
    } catch (...) {
        return failure(InvocationError::native_exception);
    }
#else
    return call<Args...>(std::forward<Callable>(callable), values, policy, std::index_sequence_for<Args...>{});
#endif
}

inline InvocationResult handle_result(ObjectHandle handle) {
    if (!handle)
        return failure(InvocationError::handle_exhausted);
    return {BoundaryValue{std::move(handle)}, InvocationError::none, {}, ConversionError::none};
}

template <auto Method, class Receiver, class R, bool Noexcept, class... Args>
struct MethodBinding : Signature<R, Noexcept, Args...> {
    static_assert(std::is_void_v<R> || function_detail::direct_type<R> ||
        (std::is_class_v<R> && !std::is_const_v<R> && std::is_move_constructible_v<R>),
        "reference, pointer and other native returns require an explicit lifetime contract");
    static void register_types(TypeCatalog& catalog) {
        Signature<R, Noexcept, Args...>::register_types(catalog);
        catalog.register_type<Receiver>();
        catalog.register_type<decltype(Method)>();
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
        return {{qualification ? ConversionRank::promotion : ConversionRank::preferred}, ConversionError::none};
    }
    static InvocationResult invoke(ObjectRegistry& objects, const ObjectHandle& receiver,
                                   std::span<const BoundaryValue> arguments, ConversionPolicy policy,
                                   std::pmr::memory_resource* resource) {
        auto retained = receiver;
        auto* self = retained.template get_compatible<Receiver>();
        if (!self)
            return failure(InvocationError::invalid_receiver);
        return object_call_detail::invoke<Args...>(objects, [&](auto&&... args) -> InvocationResult {
            if constexpr (std::is_void_v<R>) {
                std::invoke(Method, *self, std::forward<decltype(args)>(args)...);
                return {};
            } else if constexpr (function_detail::direct_type<R>) {
                return function_detail::return_value<R>(std::invoke(Method, *self, std::forward<decltype(args)>(args)...), resource);
            } else {
                return handle_result(objects.make<R>(std::invoke(Method, *self, std::forward<decltype(args)>(args)...)));
            }
        }, arguments, policy);
    }
};

template <auto Method, class Pointer = decltype(Method)> struct MethodTraits;
template <auto Method, class C, class R, class... Args>
struct MethodTraits<Method, R (C::*)(Args...)> : MethodBinding<Method, C, R, false, Args...> { using Receiver = C; };
template <auto Method, class C, class R, class... Args>
struct MethodTraits<Method, R (C::*)(Args...) const> : MethodBinding<Method, const C, R, false, Args...> { using Receiver = const C; };
template <auto Method, class C, class R, class... Args>
struct MethodTraits<Method, R (C::*)(Args...) noexcept> : MethodBinding<Method, C, R, true, Args...> { using Receiver = C; };
template <auto Method, class C, class R, class... Args>
struct MethodTraits<Method, R (C::*)(Args...) const noexcept> : MethodBinding<Method, const C, R, true, Args...> { using Receiver = const C; };

template <class T, class... Args> struct ConstructorBinding : Signature<T, std::is_nothrow_constructible_v<T, Args...>, Args...> {
    static_assert(std::is_constructible_v<T, Args...>);
    static InvocationResult invoke(ObjectRegistry& objects, std::span<const BoundaryValue> arguments, ConversionPolicy policy) {
        return object_call_detail::invoke<Args...>(objects, [&](auto&&... args) {
            return handle_result(objects.make<T>(std::forward<decltype(args)>(args)...));
        }, arguments, policy);
    }
};
} // namespace object_call_detail

/// An explicitly registered C++ member function. A receiver is checked before
/// argument conversion; const views cannot invoke mutable methods.
class CMethod {
public:
    template <auto Method> static CMethod bind(TypeCatalog& catalog) {
        static_assert(Method != nullptr);
        using B = object_call_detail::MethodTraits<Method>;
        B::register_types(catalog);
        return {&native_type<typename B::Receiver>(), &B::signature, &B::assess_receiver, &B::assess, &B::invoke};
    }
    [[nodiscard]] const CNativeType& receiver_type() const noexcept { return *receiver_; }
    [[nodiscard]] const CFunctionSignature& signature() const noexcept { return *signature_; }
    [[nodiscard]] ArgumentMatch assess_receiver(const ObjectHandle& receiver) const { return receiver_assessor_(receiver); }
    [[nodiscard]] ArgumentMatch assess_argument(std::size_t index, const BoundaryValue& value, ConversionPolicy policy = {}) const {
        return assessor_(index, value, policy);
    }
    [[nodiscard]] InvocationResult invoke(ObjectRegistry& objects, const ObjectHandle& receiver,
            std::span<const BoundaryValue> arguments, ConversionPolicy policy = {},
            std::pmr::memory_resource* resource = std::pmr::get_default_resource()) const {
        return invoker_(objects, receiver, arguments, policy, resource);
    }
private:
    using ReceiverAssessor = ArgumentMatch (*)(const ObjectHandle&);
    using Assessor = ArgumentMatch (*)(std::size_t, const BoundaryValue&, ConversionPolicy);
    using Invoker = InvocationResult (*)(ObjectRegistry&, const ObjectHandle&, std::span<const BoundaryValue>, ConversionPolicy, std::pmr::memory_resource*);
    CMethod(const CNativeType* receiver, const CFunctionSignature* signature, ReceiverAssessor receiver_assessor,
            Assessor assessor, Invoker invoker) noexcept
        : receiver_(receiver), signature_(signature), receiver_assessor_(receiver_assessor), assessor_(assessor), invoker_(invoker) {}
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
    template <class T, class... Args> static CConstructor bind(TypeCatalog& catalog) {
        using B = object_call_detail::ConstructorBinding<T, Args...>;
        B::register_types(catalog);
        return {&B::signature, &B::assess, &B::invoke};
    }
    [[nodiscard]] const CFunctionSignature& signature() const noexcept { return *signature_; }
    [[nodiscard]] ArgumentMatch assess_argument(std::size_t index, const BoundaryValue& value, ConversionPolicy policy = {}) const {
        return assessor_(index, value, policy);
    }
    [[nodiscard]] InvocationResult invoke(ObjectRegistry& objects, std::span<const BoundaryValue> arguments, ConversionPolicy policy = {}) const {
        return invoker_(objects, arguments, policy);
    }
private:
    using Assessor = ArgumentMatch (*)(std::size_t, const BoundaryValue&, ConversionPolicy);
    using Invoker = InvocationResult (*)(ObjectRegistry&, std::span<const BoundaryValue>, ConversionPolicy);
    CConstructor(const CFunctionSignature* signature, Assessor assessor, Invoker invoker) noexcept
        : signature_(signature), assessor_(assessor), invoker_(invoker) {}
    const CFunctionSignature* signature_;
    Assessor assessor_;
    Invoker invoker_;
};
} // namespace ilcpl
