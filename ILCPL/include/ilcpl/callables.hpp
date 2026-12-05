#pragma once

#include <ilcpl/native_function.hpp>

#include <functional>

namespace ilcpl {

/// Binding-neutral categories. A real engine binding translates these to its
/// native error mechanism, regardless of native C++ exception configuration.
enum class ScriptErrorCategory { none, type_error, reference_error, runtime_error };
[[nodiscard]] constexpr ScriptErrorCategory script_error_category(InvocationError error) noexcept {
    switch (error) {
    case InvocationError::none:
        return ScriptErrorCategory::none;
    case InvocationError::wrong_arity:
    case InvocationError::argument_conversion:
    case InvocationError::no_viable_overload:
    case InvocationError::ambiguous_overload:
    case InvocationError::read_only_member:
    case InvocationError::return_conversion:
    case InvocationError::missing_result:
    case InvocationError::unexpected_result:
        return ScriptErrorCategory::type_error;
    case InvocationError::invalid_receiver:
    case InvocationError::unknown_member:
    case InvocationError::invalid_callable:
    case InvocationError::invalid_return_lifetime:
        return ScriptErrorCategory::reference_error;
    case InvocationError::native_exception:
    case InvocationError::script_exception:
    case InvocationError::handle_exhausted:
    case InvocationError::missing_object_registry:
        return ScriptErrorCategory::runtime_error;
    }
    return ScriptErrorCategory::runtime_error;
}

/// Stable, engine-independent descriptions for bindings that do not have a
/// richer diagnostic message from the invocation itself.
[[nodiscard]] constexpr const char* invocation_error_message(InvocationError error) noexcept {
    switch (error) {
    case InvocationError::none:
        return "No invocation error";
    case InvocationError::wrong_arity:
        return "Incorrect number of arguments";
    case InvocationError::argument_conversion:
        return "Argument cannot be converted to the native parameter type";
    case InvocationError::native_exception:
        return "Native invocation failed";
    case InvocationError::no_viable_overload:
        return "No viable native overload";
    case InvocationError::ambiguous_overload:
        return "Ambiguous native overload";
    case InvocationError::invalid_receiver:
        return "Invalid or incompatible native receiver";
    case InvocationError::handle_exhausted:
        return "Native handle identities exhausted";
    case InvocationError::missing_object_registry:
        return "Native signature requires an object registry";
    case InvocationError::unknown_member:
        return "Unknown native member";
    case InvocationError::read_only_member:
        return "Native member is read-only";
    case InvocationError::invalid_callable:
        return "Invalid or expired callable";
    case InvocationError::invalid_return_lifetime:
        return "Native return does not satisfy its registered lifetime contract";
    case InvocationError::script_exception:
        return "Scripting invocation failed";
    case InvocationError::return_conversion:
        return "Result cannot be converted to the destination type";
    case InvocationError::missing_result:
        return "Expected a result but the callable returned none";
    case InvocationError::unexpected_result:
        return "Unexpected result from a void callable";
    }
    return "ILCPL invocation failed";
}

namespace callable_detail {
class Target {
public:
    virtual ~Target() = default;
    virtual InvocationResult invoke(std::span<const BoundaryValue>, std::pmr::memory_resource*) = 0;
};
template <class F> class TargetModel final : public Target {
public:
    template <class U> explicit TargetModel(U&& callable) : callable_(std::forward<U>(callable)) {}
    InvocationResult invoke(std::span<const BoundaryValue> arguments,
                            std::pmr::memory_resource* resource) override {
        return std::invoke(callable_, arguments, resource);
    }

private:
    F callable_;
};
inline CallableId last_id = 0;
struct Access {
    static CallableHandle create(std::shared_ptr<Target> target) noexcept {
        if (last_id == std::numeric_limits<CallableId>::max())
            return {};
        return CallableHandle(std::move(target), ++last_id);
    }
    static std::shared_ptr<Target> target(const CallableHandle& handle) noexcept {
        return handle.target_;
    }
};
inline InvocationResult failure(InvocationError error) {
    return {{}, error, {}, ConversionError::none};
}
} // namespace callable_detail

/// Retain a callable (including a move-only engine lease). The closure must
/// accept neutral arguments and a result memory resource. A language exception
/// must be returned as script_exception by the binding, not escape as a C++ exception.
template <class F>
[[nodiscard]] CallableHandle
make_callable(F&& callable,
              std::pmr::memory_resource* resource = std::pmr::get_default_resource()) {
    using Model = callable_detail::TargetModel<std::decay_t<F>>;
    return callable_detail::Access::create(std::allocate_shared<Model>(
        std::pmr::polymorphic_allocator<Model>(resource), std::forward<F>(callable)));
}

[[nodiscard]] inline InvocationResult
invoke_callable(const CallableHandle& callable, std::span<const BoundaryValue> arguments,
                std::pmr::memory_resource* resource = std::pmr::get_default_resource()) {
    // A named call may rebind itself while running. Retain the selected target.
    auto target = callable_detail::Access::target(callable);
    if (!target)
        return callable_detail::failure(InvocationError::invalid_callable);
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    try {
        return target->invoke(arguments, resource);
    } catch (...) {
        return callable_detail::failure(InvocationError::native_exception);
    }
#else
    return target->invoke(arguments, resource);
#endif
}

/// Binding-owned name table. Lookup is late-bound and collision-safe; retained
/// references continue to invoke the original closure after replacement.
class CallableDirectory {
public:
    explicit CallableDirectory(
        std::pmr::memory_resource* resource = std::pmr::get_default_resource())
        : entries_(resource) {}
    bool set(std::string_view name, CallableHandle handle) {
        if (name.empty() || !handle)
            return false;
        for (auto& entry : entries_) {
            if (entry.name == name) {
                entry.handle = std::move(handle);
                return true;
            }
        }
        entries_.push_back(
            {std::pmr::string(name, entries_.get_allocator().resource()), std::move(handle)});
        return true;
    }
    [[nodiscard]] CallableHandle find(std::string_view name) const noexcept {
        for (const auto& entry : entries_)
            if (entry.name == name)
                return entry.handle;
        return {};
    }
    bool remove(std::string_view name) {
        for (auto it = entries_.begin(); it != entries_.end(); ++it) {
            if (it->name == name) {
                auto retained = std::move(it->handle);
                entries_.erase(it);
                return true;
            }
        }
        return false;
    }

private:
    struct Entry {
        std::pmr::string name;
        CallableHandle handle;
    };
    std::pmr::vector<Entry> entries_;
};

struct NativeCallStatus {
    InvocationError error = InvocationError::none;
    std::optional<std::size_t> argument_index;
    ConversionError conversion_error = ConversionError::none;
    std::optional<std::pmr::string> message;
    [[nodiscard]] explicit operator bool() const noexcept {
        return error == InvocationError::none;
    }
};
template <class R> struct NativeCallResult : NativeCallStatus {
    std::optional<R> value;
};
template <> struct NativeCallResult<void> : NativeCallStatus {};

namespace callable_detail {
inline NativeCallStatus status(InvocationResult&& result) {
    return {result.error, result.argument_index, result.conversion_error,
            std::move(result.message)};
}

template <class R>
NativeCallResult<R> convert_return(InvocationResult result, ConversionPolicy policy,
                                   [[maybe_unused]] std::pmr::memory_resource* resource) {
    NativeCallResult<R> native;
    static_cast<NativeCallStatus&>(native) = status(std::move(result));
    if (!native)
        return native;
    if constexpr (std::is_void_v<R>) {
        if (result.value)
            native.error = InvocationError::unexpected_result;
    } else {
        if (!result.value) {
            native.error = InvocationError::missing_result;
            return native;
        }
        if constexpr (std::is_same_v<R, std::pmr::string>) {
            const auto converted = convert<std::string_view>(*result.value, policy);
            if (converted)
                native.value.emplace(*converted.value, resource);
            else {
                native.error = InvocationError::return_conversion;
                native.conversion_error = converted.error;
            }
        } else {
            auto converted = convert<R>(*result.value, policy);
            if (converted)
                native.value = std::move(converted.value);
            else {
                native.error = InvocationError::return_conversion;
                native.conversion_error = converted.error;
            }
        }
    }
    return native;
}
} // namespace callable_detail

/// A typed reverse call always returns an explicit status; it never invents a
/// fallback native value. Native virtual adapters with fixed return signatures
/// will require an explicitly chosen failure policy.
template <class Signature> class ScriptFunction;
template <class R, class... Args> class ScriptFunction<R(Args...)> {
    static_assert((function_detail::direct_type<Args> && ...));
    static_assert(std::is_void_v<R> || std::is_same_v<R, std::pmr::string> ||
                      (function_detail::direct_type<R> && !std::is_same_v<R, std::string_view>),
                  "reverse string results must own their storage");

public:
    static ScriptFunction
    bind(CTypeCatalog& types, CallableHandle callable, ConversionPolicy policy = {},
         std::pmr::memory_resource* resource = std::pmr::get_default_resource()) {
        register_types(types);
        return ScriptFunction(std::move(callable), nullptr, {}, policy, resource);
    }
    /// The directory must outlive this wrapper. Names are resolved on every call.
    static ScriptFunction
    bind_named(CTypeCatalog& types, const CallableDirectory& directory, std::string_view name,
               ConversionPolicy policy = {},
               std::pmr::memory_resource* resource = std::pmr::get_default_resource()) {
        register_types(types);
        return ScriptFunction({}, &directory, name, policy, resource);
    }
    [[nodiscard]] const CFunctionSignature& signature() const noexcept {
        return signature_;
    }
    [[nodiscard]] NativeCallResult<R> invoke(Args... arguments) const {
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
        try {
#endif
            const auto callable = directory_ ? directory_->find(name_) : callable_;
            const std::array<BoundaryValue, sizeof...(Args)> values{
                function_detail::to_boundary<Args>(arguments, resource_)...};
            for (std::size_t i = 0; i < values.size(); ++i)
                if (!function_detail::valid_boundary_enum(values[i]))
                    return callable_detail::convert_return<R>({{},
                                                               InvocationError::argument_conversion,
                                                               i,
                                                               ConversionError::invalid_enum},
                                                              policy_, resource_);
            return callable_detail::convert_return<R>(invoke_callable(callable, values, resource_),
                                                      policy_, resource_);
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
        } catch (...) {
            return callable_detail::convert_return<R>(
                callable_detail::failure(InvocationError::native_exception), policy_, resource_);
        }
#endif
    }

private:
    static void register_types(CTypeCatalog& types) {
        types.registerType<R(Args...)>();
        types.registerType<R>();
        (types.registerType<Args>(), ...);
    }
    ScriptFunction(CallableHandle callable, const CallableDirectory* directory,
                   std::string_view name, ConversionPolicy policy,
                   std::pmr::memory_resource* resource)
        : callable_(std::move(callable)), directory_(directory), name_(name, resource),
          policy_(policy), resource_(resource) {}
    static inline constexpr std::array<CParameter, sizeof...(Args)> parameters_{
        {{&native_type<Args>()}...}};
    static inline constexpr CFunctionSignature signature_{&native_type<R>(), parameters_, false};
    CallableHandle callable_;
    const CallableDirectory* directory_;
    std::pmr::string name_;
    ConversionPolicy policy_;
    std::pmr::memory_resource* resource_;
};
} // namespace ilcpl
