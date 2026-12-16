#pragma once

#include <ilcpl/native_function.hpp>

#include <functional>
#include <exception>

namespace ilcpl {

/// Binding-neutral categories. A real engine binding translates these to its
/// native error mechanism, regardless of native C++ exception configuration.
enum class ScriptErrorCategory { NONE, TYPE_ERROR, REFERENCE_ERROR, RUNTIME_ERROR };
[[nodiscard]] constexpr ScriptErrorCategory script_error_category(InvocationError error) noexcept {
    switch (error) {
    case InvocationError::NONE:
        return ScriptErrorCategory::NONE;
    case InvocationError::WRONG_ARITY:
    case InvocationError::ARGUMENT_CONVERSION:
    case InvocationError::NO_VIABLE_OVERLOAD:
    case InvocationError::AMBIGUOUS_OVERLOAD:
    case InvocationError::READ_ONLY_MEMBER:
    case InvocationError::RETURN_CONVERSION:
    case InvocationError::MISSING_RESULT:
    case InvocationError::UNEXPECTED_RESULT:
        return ScriptErrorCategory::TYPE_ERROR;
    case InvocationError::INVALID_RECEIVER:
    case InvocationError::UNKNOWN_MEMBER:
    case InvocationError::INVALID_CALLABLE:
    case InvocationError::INVALID_RETURN_LIFETIME:
        return ScriptErrorCategory::REFERENCE_ERROR;
    case InvocationError::NATIVE_EXCEPTION:
    case InvocationError::SCRIPT_EXCEPTION:
    case InvocationError::HANDLE_EXHAUSTED:
    case InvocationError::MISSING_OBJECT_REGISTRY:
        return ScriptErrorCategory::RUNTIME_ERROR;
    }
    return ScriptErrorCategory::RUNTIME_ERROR;
}

/// Stable, engine-independent descriptions for bindings that do not have a
/// richer diagnostic message from the invocation itself.
[[nodiscard]] constexpr const char* invocation_error_message(InvocationError error) noexcept {
    switch (error) {
    case InvocationError::NONE:
        return "No invocation error";
    case InvocationError::WRONG_ARITY:
        return "Incorrect number of arguments";
    case InvocationError::ARGUMENT_CONVERSION:
        return "Argument cannot be converted to the native parameter type";
    case InvocationError::NATIVE_EXCEPTION:
        return "Native invocation failed";
    case InvocationError::NO_VIABLE_OVERLOAD:
        return "No viable native overload";
    case InvocationError::AMBIGUOUS_OVERLOAD:
        return "Ambiguous native overload";
    case InvocationError::INVALID_RECEIVER:
        return "Invalid or incompatible native receiver";
    case InvocationError::HANDLE_EXHAUSTED:
        return "Native handle identities exhausted";
    case InvocationError::MISSING_OBJECT_REGISTRY:
        return "Native signature requires an object registry";
    case InvocationError::UNKNOWN_MEMBER:
        return "Unknown native member";
    case InvocationError::READ_ONLY_MEMBER:
        return "Native member is read-only";
    case InvocationError::INVALID_CALLABLE:
        return "Invalid or expired callable";
    case InvocationError::INVALID_RETURN_LIFETIME:
        return "Native return does not satisfy its registered lifetime contract";
    case InvocationError::SCRIPT_EXCEPTION:
        return "Scripting invocation failed";
    case InvocationError::RETURN_CONVERSION:
        return "Result cannot be converted to the destination type";
    case InvocationError::MISSING_RESULT:
        return "Expected a result but the callable returned none";
    case InvocationError::UNEXPECTED_RESULT:
        return "Unexpected result from a void callable";
    }
    return "ILCPL invocation failed";
}

namespace callable_detail {
class CTarget {
public:
    virtual ~CTarget() = default;
    // BoundaryValue targets have no application-specific transport signature.
    virtual std::optional<CTypeId> adaptedSignature() const noexcept {
        return {};
    }
    virtual CInvocationResult invoke(std::span<const BoundaryValue>,
                                     std::pmr::memory_resource*) = 0;
};
template <class F> class CTargetModel final : public CTarget {
public:
    template <class U>
    explicit CTargetModel(U&& callable) : m_callable(std::forward<U>(callable)) {}
    CInvocationResult invoke(std::span<const BoundaryValue> arguments,
                             std::pmr::memory_resource* resource_ptr) override {
        return std::invoke(m_callable, arguments, resource_ptr);
    }

private:
    F m_callable;
};
// Exact typed transport extension: an adapter is still a retained callable
// identity, but is deliberately not callable via the BoundaryValue ABI.
template <class Signature> class CAdaptedTarget;
template <class R, class... Args> class CAdaptedTarget<R(Args...)> : public CTarget {
public:
    std::optional<CTypeId> adaptedSignature() const noexcept final {
        return type_id<R(Args...)>();
    }
    CInvocationResult invoke(std::span<const BoundaryValue>, std::pmr::memory_resource*) final {
        return {{}, InvocationError::INVALID_CALLABLE, {}, ConversionError::NONE};
    }
    virtual R invokeAdapted(Args... args) = 0;
};
template <class Signature, class F> class CAdaptedTargetModel;
template <class R, class... Args, class F>
class CAdaptedTargetModel<R(Args...), F> final : public CAdaptedTarget<R(Args...)> {
public:
    template <class U>
    explicit CAdaptedTargetModel(U&& callable) : m_callable(std::forward<U>(callable)) {}
    R invokeAdapted(Args... args) override {
        if constexpr (std::is_void_v<R>)
            (void)std::invoke(m_callable, std::forward<Args>(args)...);
        else
            return std::invoke(m_callable, std::forward<Args>(args)...);
    }

private:
    F m_callable;
};
inline CallableId g_lastId = 0;
struct CAccess {
    static CCallableHandle create(std::shared_ptr<CTarget> target_ptr) noexcept {
        if (g_lastId == std::numeric_limits<CallableId>::max())
            return {};
        return CCallableHandle(std::move(target_ptr), ++g_lastId);
    }
    static std::shared_ptr<CTarget> target(const CCallableHandle& handle) noexcept {
        return handle.m_pTarget;
    }
};
inline CInvocationResult failure(InvocationError error) {
    return {{}, error, {}, ConversionError::NONE};
}
} // namespace callable_detail

/// Retain a callable (including a move-only engine lease). The closure must
/// accept neutral arguments and a result memory resource. A language exception
/// must be returned as script_exception by the binding, not escape as a C++ exception.
template <class F>
[[nodiscard]] CCallableHandle
make_callable(F&& callable,
              std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) {
    using Model = callable_detail::CTargetModel<std::decay_t<F>>;
    return callable_detail::CAccess::create(std::allocate_shared<Model>(
        std::pmr::polymorphic_allocator<Model>(resource_ptr), std::forward<F>(callable)));
}

[[nodiscard]] inline CInvocationResult
invoke_callable(const CCallableHandle& callable, std::span<const BoundaryValue> arguments,
                std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) {
    // A named call may rebind itself while running. Retain the selected target.
    auto target_ptr = callable_detail::CAccess::target(callable);
    if (!target_ptr)
        return callable_detail::failure(InvocationError::INVALID_CALLABLE);
    return ::ilcpl::detail::invoke_guarded(
        [&]() {
            return target_ptr->invoke(arguments, resource_ptr);
        },
        [&]() { return callable_detail::failure(InvocationError::NATIVE_EXCEPTION); });
}

/// Preserve void (empty optional) separately from a successful CNull value.
[[nodiscard]] inline CValueOrError<std::optional<BoundaryValue>>
try_invoke_callable(const CCallableHandle& callable, std::span<const BoundaryValue> arguments,
                    std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) {
    using Result = CValueOrError<std::optional<BoundaryValue>>;
    auto result = invoke_callable(callable, arguments, resource_ptr);
    if (result)
        return Result(std::move(result.m_value));
    std::optional<std::string> message;
    if (result.m_message)
        message.emplace(result.m_message->data(), result.m_message->size());
    return Result::failure(CError(result.m_error, result.m_argumentIndex,
                                  result.m_conversionError, std::move(message)));
}

/// Exact typed transport for application adapters with their own argument,
/// result and error conventions. Uses the same retained CCallableHandle and
/// directory as BoundaryValue callables, without exposing an unchecked cast.
/// A neutral call to this handle returns INVALID_CALLABLE. A mismatched
/// signature cannot be reconstructed. Adapter exceptions propagate unchanged;
/// the adapter owns error translation at its language boundary.
template <class Signature> class CAdaptedCallable;
template <class R, class... Args> class CAdaptedCallable<R(Args...)> {
public:
    template <class F>
        requires(
            std::is_invocable_r_v<R, F&, Args...> &&
            (!std::is_reference_v<R> ||
             (std::is_reference_v<std::invoke_result_t<F&, Args...>> &&
              std::is_convertible_v<
                  std::add_pointer_t<std::remove_reference_t<std::invoke_result_t<F&, Args...>>>,
                  std::add_pointer_t<std::remove_reference_t<R>>>)))
    [[nodiscard]] static std::optional<CAdaptedCallable>
    bind(F&& callable, std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) {
        using Stored = std::decay_t<F>;
        if constexpr (std::is_pointer_v<Stored> || std::is_member_pointer_v<Stored> ||
                      std::same_as<Stored, std::function<R(Args...)>>)
            if (!callable)
                return {};
        using Model = callable_detail::CAdaptedTargetModel<R(Args...), Stored>;
        auto handle = callable_detail::CAccess::create(std::allocate_shared<Model>(
            std::pmr::polymorphic_allocator<Model>(resource_ptr), std::forward<F>(callable)));
        return fromHandle(std::move(handle));
    }
    [[nodiscard]] static std::optional<CAdaptedCallable>
    fromHandle(CCallableHandle handle) noexcept {
        const auto target_ptr = callable_detail::CAccess::target(handle);
        if (!target_ptr || target_ptr->adaptedSignature() != type_id<R(Args...)>())
            return {};
        return CAdaptedCallable(std::move(handle));
    }
    [[nodiscard]] const CCallableHandle& handle() const noexcept {
        return m_handle;
    }
    using CheckedValue = std::conditional_t<std::is_void_v<R>, std::monostate,
        std::conditional_t<std::is_reference_v<R>,
                           std::reference_wrapper<std::remove_reference_t<R>>, R>>;
    /// References remain borrowed. As with operator(), the referent must outlive use.
    [[nodiscard]] CValueOrError<CheckedValue> tryInvoke(Args... args) const {
        using Result = CValueOrError<CheckedValue>;
        auto target_ptr = callable_detail::CAccess::target(m_handle);
        if (!target_ptr)
            return Result::failure(CError(InvocationError::INVALID_CALLABLE));
        using Target = callable_detail::CAdaptedTarget<R(Args...)>;
        auto& target = static_cast<Target&>(*target_ptr);
        return detail::invoke_guarded(
            [&]() -> Result {
                if constexpr (std::is_void_v<R>) {
                    target.invokeAdapted(std::forward<Args>(args)...);
                    return Result(std::monostate{});
                } else if constexpr (std::is_reference_v<R>) {
                    auto&& ref = target.invokeAdapted(std::forward<Args>(args)...);
                    return Result(std::ref(ref));
                } else {
                    return Result(target.invokeAdapted(std::forward<Args>(args)...));
                }
            },
            [] { return Result::failure(CError(InvocationError::NATIVE_EXCEPTION)); });
    }
    /// Invoke a successfully bound/reconstructed, non-moved-from adapter.
    /// The local target retains the closure even if its directory entry changes.
    R operator()(Args... args) const {
        auto target_ptr = callable_detail::CAccess::target(m_handle);
        if (!target_ptr) {
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
            throw std::bad_function_call();
#else
            std::terminate();
#endif
        }
        using Target = callable_detail::CAdaptedTarget<R(Args...)>;
        // fromHandle checked this exact signature before constructing the wrapper.
        return static_cast<Target&>(*target_ptr).invokeAdapted(std::forward<Args>(args)...);
    }

private:
    explicit CAdaptedCallable(CCallableHandle handle) noexcept : m_handle(std::move(handle)) {}
    CCallableHandle m_handle;
};

/// Binding-owned name table. Lookup is late-bound and collision-safe; retained
/// references continue to invoke the original closure after replacement.
class CCallableDirectory {
public:
    explicit CCallableDirectory(
        std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource())
        : m_entries(resource_ptr) {}
    bool set(std::string_view name, CCallableHandle handle) {
        if (name.empty() || !handle)
            return false;
        for (auto& entry : m_entries) {
            if (entry.m_name == name) {
                entry.m_handle = std::move(handle);
                return true;
            }
        }
        m_entries.push_back(
            {std::pmr::string(name, m_entries.get_allocator().resource()), std::move(handle)});
        return true;
    }
    [[nodiscard]] CCallableHandle find(std::string_view name) const noexcept {
        for (const auto& entry : m_entries)
            if (entry.m_name == name)
                return entry.m_handle;
        return {};
    }
    bool remove(std::string_view name) {
        for (auto it = m_entries.begin(); it != m_entries.end(); ++it) {
            if (it->m_name == name) {
                auto retained = std::move(it->m_handle);
                m_entries.erase(it);
                return true;
            }
        }
        return false;
    }

private:
    struct CEntry {
        std::pmr::string m_name;
        CCallableHandle m_handle;
    };
    std::pmr::vector<CEntry> m_entries;
};

struct CNativeCallStatus {
    InvocationError m_error = InvocationError::NONE;
    std::optional<std::size_t> m_argumentIndex;
    ConversionError m_conversionError = ConversionError::NONE;
    std::optional<std::pmr::string> m_message;
    [[nodiscard]] explicit operator bool() const noexcept {
        return m_error == InvocationError::NONE;
    }
};
template <class R> struct CNativeCallResult : CNativeCallStatus {
    std::optional<R> m_value;
};
template <> struct CNativeCallResult<void> : CNativeCallStatus {};

namespace callable_detail {
inline CNativeCallStatus status(CInvocationResult&& result) {
    return {result.m_error, result.m_argumentIndex, result.m_conversionError,
            std::move(result.m_message)};
}

template <class R>
CNativeCallResult<R> convert_return(CInvocationResult result, CConversionPolicy policy,
                                    [[maybe_unused]] std::pmr::memory_resource* resource_ptr) {
    CNativeCallResult<R> native;
    static_cast<CNativeCallStatus&>(native) = status(std::move(result));
    if (!native)
        return native;
    if constexpr (std::is_void_v<R>) {
        if (result.m_value)
            native.m_error = InvocationError::UNEXPECTED_RESULT;
    } else {
        if (!result.m_value) {
            native.m_error = InvocationError::MISSING_RESULT;
            return native;
        }
        if constexpr (std::is_same_v<R, std::pmr::string>) {
            const auto converted = convert<std::string_view>(*result.m_value, policy);
            if (converted)
                native.m_value.emplace(*converted.m_value, resource_ptr);
            else {
                native.m_error = InvocationError::RETURN_CONVERSION;
                native.m_conversionError = converted.m_error;
            }
        } else {
            auto converted = convert<R>(*result.m_value, policy);
            if (converted)
                native.m_value = std::move(converted.m_value);
            else {
                native.m_error = InvocationError::RETURN_CONVERSION;
                native.m_conversionError = converted.m_error;
            }
        }
    }
    return native;
}
} // namespace callable_detail

/// A typed reverse call always returns an explicit status; it never invents a
/// fallback native value. Native virtual adapters with fixed return signatures
/// will require an explicitly chosen failure policy.
template <class Signature> class CScriptFunction;
template <class R, class... Args> class CScriptFunction<R(Args...)> {
    static_assert((function_detail::DIRECT_TYPE<Args> && ...));
    static_assert(std::is_void_v<R> || std::is_same_v<R, std::pmr::string> ||
                      (function_detail::DIRECT_TYPE<R> && !std::is_same_v<R, std::string_view>),
                  "reverse string results must own their storage");

public:
    static CScriptFunction
    bind(CTypeCatalog& types, CCallableHandle callable, CConversionPolicy policy = {},
         std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) {
        registerTypes(types);
        return CScriptFunction(std::move(callable), nullptr, {}, policy, resource_ptr);
    }
    /// The directory must outlive this wrapper. Names are resolved on every call.
    static CScriptFunction
    bindNamed(CTypeCatalog& types, const CCallableDirectory& directory, std::string_view name,
              CConversionPolicy policy = {},
              std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) {
        registerTypes(types);
        return CScriptFunction({}, &directory, name, policy, resource_ptr);
    }
    [[nodiscard]] const CFunctionSignature& signature() const noexcept {
        return SIGNATURE;
    }
    [[nodiscard]] CNativeCallResult<R> invoke(Args... arguments) const {
        return ::ilcpl::detail::invoke_guarded(
            [&]() {
                const auto callable = m_pDirectory ? m_pDirectory->find(m_name) : m_callable;
                const std::array<BoundaryValue, sizeof...(Args)> values{
                    function_detail::to_boundary<Args>(arguments, m_pResource)...};
                for (std::size_t i = 0; i < values.size(); ++i)
                    if (!function_detail::valid_boundary_enum(values[i]))
                        return callable_detail::convert_return<R>({{},
                                                                   InvocationError::ARGUMENT_CONVERSION,
                                                                   i,
                                                                   ConversionError::INVALID_ENUM},
                                                                  m_policy, m_pResource);
                return callable_detail::convert_return<R>(
                    invoke_callable(callable, values, m_pResource), m_policy, m_pResource);
            },
            [&]() { return callable_detail::convert_return<R>( callable_detail::failure(InvocationError::NATIVE_EXCEPTION), m_policy, m_pResource); });
    }

private:
    static void registerTypes(CTypeCatalog& types) {
        types.registerType<R(Args...)>();
        types.registerType<R>();
        (types.registerType<Args>(), ...);
    }
    CScriptFunction(CCallableHandle callable, const CCallableDirectory* directory_ptr,
                    std::string_view name, CConversionPolicy policy,
                    std::pmr::memory_resource* resource_ptr)
        : m_callable(std::move(callable)), m_pDirectory(directory_ptr), m_name(name, resource_ptr),
          m_policy(policy), m_pResource(resource_ptr) {}
    static inline constexpr std::array<CParameter, sizeof...(Args)> PARAMETERS{
        {{&native_type<Args>()}...}};
    static inline constexpr CFunctionSignature SIGNATURE{&native_type<R>(), PARAMETERS, false};
    CCallableHandle m_callable;
    const CCallableDirectory* m_pDirectory;
    std::pmr::string m_name;
    CConversionPolicy m_policy;
    std::pmr::memory_resource* m_pResource;
};
} // namespace ilcpl
