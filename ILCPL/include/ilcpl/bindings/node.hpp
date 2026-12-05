#pragma once

#include <ilcpl/callables.hpp>
#include <ilcpl/native_classes.hpp>
#include <ilcpl/shared_state.hpp>
#include <ilcpl/type_names.hpp>
#include <node_api.h>

#include <vector>

namespace ilcpl::node {

/// Initial Node-API binding for direct values, native proxies and retained functions. The
/// environment owns the cleanup hook; callable handles may survive teardown,
/// but cannot execute once that environment has expired. Single-threaded only.
class Binding {
    struct ProxyCache {
        ObjectId id;
        bool readonly;
        napi_ref weak;
    };
    struct Environment {
        napi_env env;
        std::shared_ptr<ObjectRegistry> objects;
        std::vector<CClass> classes;
        std::vector<ProxyCache> proxies;
    };
    struct Root {
        std::shared_ptr<Environment> environment;
        napi_ref reference{};
        ~Root() {
            if (reference && environment->env)
                napi_delete_reference(environment->env, reference);
        }
    };
    struct Callback;
    struct Proxy;
    struct CellAccess {
        CTypeId type;
        InvocationResult (*read)(const ObjectHandle&);
        InvocationResult (*write)(const ObjectHandle&, const BoundaryValue&);
    };

    template <class T> static constexpr CellAccess cell_access() {
        return {type_id<T>(),
                [](const ObjectHandle& handle) -> InvocationResult {
                    const auto* value = handle.template get<const T>();
                    if (!value)
                        return failure(InvocationError::invalid_receiver);
                    return function_detail::return_value(*value, std::pmr::get_default_resource());
                },
                [](const ObjectHandle& handle, const BoundaryValue& input) -> InvocationResult {
                    auto* value = handle.template get<T>();
                    if (!value)
                        return failure(InvocationError::read_only_member);
                    const auto converted = convert<T>(input);
                    if (!converted)
                        return failure(InvocationError::argument_conversion, converted.error);
                    *value = *converted.value;
                    return {};
                }};
    }
    template <class... T> static const CellAccess* find_cell(std::optional<CTypeId> type) {
        static constexpr std::array cells{cell_access<T>()...};
        for (const auto& cell : cells)
            if (cell.type == type)
                return &cell;
        return nullptr;
    }
    static inline constexpr napi_type_tag object_tag{0x1c1c9af90d23bc46ULL, 0xb851a96f645120d2ULL};
    static inline constexpr napi_type_tag typed_number_tag{0x6f131ca1d827468fULL,
                                                           0xb4d86a2510db33e9ULL};
    static inline constexpr napi_type_tag callable_tag{0x3949d8c26558d861ULL,
                                                       0x9ad373a2ee251b42ULL};
    struct Scope {
        napi_env env;
        napi_handle_scope scope{};
        explicit Scope(napi_env e) : env(e) {
            if (napi_open_handle_scope(env, &scope) != napi_ok)
                scope = nullptr;
        }
        ~Scope() {
            if (scope)
                napi_close_handle_scope(env, scope);
        }
    };

public:
    [[nodiscard]] static std::optional<Binding>
    create(napi_env env, std::shared_ptr<ObjectRegistry> objects = {}) {
        if (!env)
            return {};
        if (!objects)
            objects = std::make_shared<ObjectRegistry>();
        auto environment =
            std::make_shared<Environment>(Environment{env, std::move(objects), {}, {}});
        auto cleanup = std::make_unique<std::shared_ptr<Environment>>(environment);
        if (napi_add_env_cleanup_hook(
                env,
                [](void* data) {
                    std::unique_ptr<std::shared_ptr<Environment>> owned(
                        static_cast<std::shared_ptr<Environment>*>(data));
                    (*owned)->env = nullptr;
                },
                cleanup.get()) != napi_ok)
            return {};
        (void)cleanup.release();
        return Binding(std::move(environment));
    }

    [[nodiscard]] ObjectRegistry& objects() const noexcept {
        return *environment_->objects;
    }

    /// Publish a JavaScript function accepting (native type name, value).
    /// Its opaque result preserves explicit numeric type intent on input.
    bool expose_numeric_cast(napi_value& function) const;

    /// Publish a factory for an owned arithmetic reference cell. Its value
    /// property uses checked conversions; native calls receive the actual T&.
    template <class T>
        requires(std::is_arithmetic_v<T> && std::is_same_v<T, std::remove_cv_t<T>>)
    bool expose_reference_cell(napi_value& function) const {
        auto factory = make_callable([binding = *this](std::span<const BoundaryValue> args,
                                                        std::pmr::memory_resource*) -> InvocationResult {
            if (args.size() != 1)
                return failure(InvocationError::wrong_arity);
            const auto initial = convert<T>(args[0]);
            if (!initial)
                return {{}, InvocationError::argument_conversion, 0, initial.error};
            return object_call_detail::handle_result(binding.objects().make<T>(*initial.value));
        });
        return write(BoundaryValue{std::move(factory)}, function);
    }

    /// Expose explicitly shared variables through get/set/erase/take methods.
    /// Cooperating bindings should use the same object registry.
    bool expose_shared_state(std::shared_ptr<SharedState> state, napi_value& output) const;

    /// Metadata arrays and names in the descriptor must outlive the environment.
    bool expose_class(CClass descriptor, napi_value& constructor) const {
        if (!environment_->env)
            return false;
        for (const auto& existing : environment_->classes)
            if (existing.type().id() == descriptor.type().id() ||
                existing.name() == descriptor.name())
                return false;
        environment_->classes.push_back(descriptor);
        auto callable =
            make_callable([binding = *this, descriptor](std::span<const BoundaryValue> args,
                                                        std::pmr::memory_resource* resource) {
                return descriptor.construct(binding.objects(), args, {}, resource);
            });
        if (write(BoundaryValue{std::move(callable)}, constructor))
            return true;
        environment_->classes.pop_back();
        return false;
    }

    [[nodiscard]] InvocationResult
    read(napi_value input,
         std::pmr::memory_resource* resource = std::pmr::get_default_resource()) const {
        const auto env = environment_->env;
        if (!env || !input)
            return failure(InvocationError::invalid_callable);
        napi_valuetype type{};
        if (napi_typeof(env, input, &type) != napi_ok)
            return api_failure(resource);
        switch (type) {
        case napi_undefined:
            return {}; // void result, not an explicit supplied argument
        case napi_null:
            return success(Null{});
        case napi_boolean: {
            bool value{};
            if (napi_get_value_bool(env, input, &value) != napi_ok)
                return api_failure(resource);
            return success(value);
        }
        case napi_number: {
            double value{};
            if (napi_get_value_double(env, input, &value) != napi_ok)
                return api_failure(resource);
            return success(Number{static_cast<long double>(value), {}});
        }
        case napi_bigint: {
            std::int64_t signed_value{};
            bool exact{};
            if (napi_get_value_bigint_int64(env, input, &signed_value, &exact) != napi_ok)
                return api_failure(resource);
            const NumericPreference preference{NumericCategory::integer, {}, {}};
            if (exact)
                return success(Number{signed_value, preference});
            std::uint64_t unsigned_value{};
            if (napi_get_value_bigint_uint64(env, input, &unsigned_value, &exact) != napi_ok)
                return api_failure(resource);
            if (exact)
                return success(Number{unsigned_value, preference});
            return failure(InvocationError::argument_conversion, ConversionError::out_of_range);
        }
        case napi_string: {
            auto text = read_string(input, resource);
            if (!text)
                return api_failure(resource);
            return success(std::move(*text));
        }
        case napi_object:
            return read_object(input);
        case napi_function: {
            if (auto wrapped = read_wrapped_callable(input))
                return success(std::move(wrapped));
            auto callable = capture(input, resource);
            if (!callable)
                return api_failure(resource);
            return success(std::move(callable));
        }
        default:
            return failure(InvocationError::argument_conversion, ConversionError::incompatible);
        }
    }

    /// Convert direct values without coercing arbitrary JavaScript objects or
    /// losing integer precision. Registered classes expose their metadata;
    /// unregistered object handles remain opaque. Enum conversion is deferred.
    [[nodiscard]] bool write(const BoundaryValue& input, napi_value& output) const;

    [[nodiscard]] CallableHandle
    capture(napi_value function,
            std::pmr::memory_resource* resource = std::pmr::get_default_resource()) const {
        const auto env = environment_->env;
        napi_valuetype type{};
        if (!env || !function || napi_typeof(env, function, &type) != napi_ok ||
            type != napi_function)
            return {};
        auto root = std::allocate_shared<Root>(std::pmr::polymorphic_allocator<Root>(resource));
        root->environment = environment_;
        if (napi_create_reference(env, function, 1, &root->reference) != napi_ok)
            return {};
        return make_callable(
            [binding = *this, root](std::span<const BoundaryValue> args,
                                    std::pmr::memory_resource* result_resource) {
                return binding.call(*root, args, result_resource);
            },
            resource);
    }

    /// Retain a receiver, not its current function. Resolve its named property
    /// on every call and invoke it with that receiver as JavaScript `this`.
    /// Missing or non-callable properties fail at invocation time.
    [[nodiscard]] CallableHandle
    capture_named(napi_value receiver, std::string_view name,
                  std::pmr::memory_resource* resource = std::pmr::get_default_resource()) const {
        const auto env = environment_->env;
        napi_valuetype type{};
        if (!env || !receiver || name.empty() || napi_typeof(env, receiver, &type) != napi_ok ||
            (type != napi_object && type != napi_function))
            return {};
        auto root = std::allocate_shared<Root>(std::pmr::polymorphic_allocator<Root>(resource));
        root->environment = environment_;
        if (napi_create_reference(env, receiver, 1, &root->reference) != napi_ok)
            return {};
        return make_callable(
            [binding = *this, root, name = std::pmr::string(name, resource)](
                std::span<const BoundaryValue> args, std::pmr::memory_resource* result_resource) {
                return binding.call(*root, args, result_resource, std::string_view(name));
            },
            resource);
    }

private:
    explicit Binding(std::shared_ptr<Environment> environment)
        : environment_(std::move(environment)) {}
    static InvocationResult success(BoundaryValue value) {
        return {std::move(value), InvocationError::none, {}, ConversionError::none};
    }
    static InvocationResult failure(InvocationError error,
                                    ConversionError conversion = ConversionError::none) {
        return {{}, error, {}, conversion};
    }
    [[nodiscard]] std::optional<std::pmr::string>
    read_string(napi_value input, std::pmr::memory_resource* resource) const {
        const auto env = environment_->env;
        std::size_t length{};
        if (napi_get_value_string_utf8(env, input, nullptr, 0, &length) != napi_ok ||
            length == std::numeric_limits<std::size_t>::max())
            return {};
        std::pmr::string text(length + 1, '\0', resource);
        std::size_t written{};
        if (napi_get_value_string_utf8(env, input, text.data(), text.size(), &written) != napi_ok)
            return {};
        text.resize(written);
        return text;
    }
    /// Consume a pending engine exception rather than letting it leak into a
    /// subsequent native invocation. Secondary stringify errors are cleared.
    [[nodiscard]] InvocationResult api_failure(std::pmr::memory_resource* resource) const {
        const auto env = environment_->env;
        if (!env)
            return failure(InvocationError::invalid_callable);
        bool pending{};
        if (napi_is_exception_pending(env, &pending) != napi_ok || !pending)
            return failure(InvocationError::native_exception);
        auto result = failure(InvocationError::script_exception);
        napi_value error{}, text{};
        if (napi_get_and_clear_last_exception(env, &error) == napi_ok &&
            napi_coerce_to_string(env, error, &text) == napi_ok)
            result.message = read_string(text, resource);
        if (napi_is_exception_pending(env, &pending) == napi_ok && pending)
            napi_get_and_clear_last_exception(env, &error);
        return result;
    }
    [[nodiscard]] InvocationResult call(const Root& root, std::span<const BoundaryValue> args,
                                        std::pmr::memory_resource* resource,
                                        std::optional<std::string_view> name = {}) const {
        const auto env = environment_->env;
        if (!env)
            return failure(InvocationError::invalid_callable);
        auto execution = objects().execution();
        Scope scope(env);
        if (!scope.scope)
            return api_failure(resource);
        napi_value function{}, receiver{}, result{};
        napi_value retained{};
        if (napi_get_reference_value(env, root.reference, &retained) != napi_ok || !retained)
            return api_failure(resource);
        if (name) {
            receiver = retained;
            napi_value key{};
            if (napi_create_string_utf8(env, name->data(), name->size(), &key) != napi_ok ||
                napi_get_property(env, receiver, key, &function) != napi_ok)
                return api_failure(resource);
            napi_valuetype type{};
            if (napi_typeof(env, function, &type) != napi_ok)
                return api_failure(resource);
            if (type != napi_function)
                return failure(InvocationError::invalid_callable);
        } else {
            function = retained;
            if (napi_get_undefined(env, &receiver) != napi_ok)
                return api_failure(resource);
        }
        std::pmr::vector<napi_value> values(args.size(), nullptr, resource);
        for (std::size_t i = 0; i < args.size(); ++i) {
            if (!write(args[i], values[i])) {
                auto error = api_failure(resource);
                if (error.error == InvocationError::native_exception)
                    error = failure(InvocationError::argument_conversion,
                                    ConversionError::incompatible);
                error.argument_index = i;
                return error;
            }
        }
        if (napi_call_function(env, receiver, function, values.size(), values.data(), &result) !=
            napi_ok)
            return api_failure(resource);
        return read(result, resource);
    }
    static napi_value raise(napi_env env, const InvocationResult& error) noexcept {
        bool pending{};
        if (napi_is_exception_pending(env, &pending) == napi_ok && pending)
            return nullptr;
        const char* message =
            error.message ? error.message->c_str() : invocation_error_message(error.error);
        if (script_error_category(error.error) == ScriptErrorCategory::type_error)
            napi_throw_type_error(env, "ILCPL_TYPE_ERROR", message);
        else
            napi_throw_error(env, "ILCPL_INVOCATION_ERROR", message);
        return nullptr;
    }
    [[nodiscard]] InvocationResult read_object(napi_value input) const;
    [[nodiscard]] CallableHandle read_wrapped_callable(napi_value input) const;
    [[nodiscard]] bool write_object(const ObjectHandle& handle, napi_value& output) const;
    static Proxy* unwrap_proxy(napi_env env, napi_value input) noexcept;
    static napi_value property_callback(napi_env env, napi_callback_info info,
                                        bool writing) noexcept;
    static napi_value get_property(napi_env env, napi_callback_info info) noexcept {
        return property_callback(env, info, false);
    }
    static napi_value set_property(napi_env env, napi_callback_info info) noexcept {
        return property_callback(env, info, true);
    }
    static napi_value cell_callback(napi_env env, napi_callback_info info, bool writing) noexcept;
    static napi_value get_cell(napi_env env, napi_callback_info info) noexcept {
        return cell_callback(env, info, false);
    }
    static napi_value set_cell(napi_env env, napi_callback_info info) noexcept {
        return cell_callback(env, info, true);
    }
    static napi_value callback(napi_env env, napi_callback_info info) noexcept;
    static napi_value numeric_cast_callback(napi_env env, napi_callback_info info) noexcept;
    std::shared_ptr<Environment> environment_;
};

struct Binding::Callback {
    Binding binding;
    CallableHandle callable;
};
struct Binding::Proxy {
    Binding binding;
    ObjectHandle handle;
};

inline Binding::Proxy* Binding::unwrap_proxy(napi_env env, napi_value input) noexcept {
    bool tagged{};
    void* pointer{};
    if (napi_check_object_type_tag(env, input, &object_tag, &tagged) != napi_ok || !tagged ||
        napi_unwrap(env, input, &pointer) != napi_ok)
        return nullptr;
    return static_cast<Proxy*>(pointer);
}

inline InvocationResult Binding::read_object(napi_value input) const {
    bool tagged{};
    void* data{};
    const auto env = environment_->env;
    if (napi_check_object_type_tag(env, input, &typed_number_tag, &tagged) == napi_ok && tagged &&
        napi_unwrap(env, input, &data) == napi_ok && data)
        return success(*static_cast<const Number*>(data));
    if (const auto* proxy = unwrap_proxy(environment_->env, input); proxy && proxy->handle)
        return success(proxy->handle);
    return failure(InvocationError::argument_conversion, ConversionError::incompatible);
}

inline CallableHandle Binding::read_wrapped_callable(napi_value input) const {
    bool tagged{};
    void* pointer{};
    if (napi_check_object_type_tag(environment_->env, input, &callable_tag, &tagged) != napi_ok ||
        !tagged || napi_unwrap(environment_->env, input, &pointer) != napi_ok || !pointer)
        return {};
    return static_cast<Callback*>(pointer)->callable;
}

inline bool Binding::write_object(const ObjectHandle& handle, napi_value& output) const {
    const auto env = environment_->env;
    if (!env || !handle)
        return false;
    // Weak references preserve JavaScript identity while a proxy is reachable
    // without extending its lifetime. Mutable and read-only views are distinct.
    auto& cache = environment_->proxies;
    for (auto it = cache.begin(); it != cache.end();) {
        napi_value existing{};
        if (napi_get_reference_value(env, it->weak, &existing) != napi_ok)
            return false;
        if (!existing) {
            if (napi_delete_reference(env, it->weak) != napi_ok)
                return false;
            it = cache.erase(it);
            continue;
        }
        if (it->id == handle.id() && it->readonly == handle.is_const()) {
            output = existing;
            return true;
        }
        ++it;
    }
    napi_value proxy{};
    if (napi_create_object(env, &proxy) != napi_ok ||
        napi_type_tag_object(env, proxy, &object_tag) != napi_ok)
        return false;
    auto data = std::make_unique<Proxy>(Proxy{*this, handle});
    if (napi_wrap(
            env, proxy, data.get(),
            [](napi_env, void* pointer, void*) { delete static_cast<Proxy*>(pointer); }, nullptr,
            nullptr) != napi_ok)
        return false;
    (void)data.release();
    std::optional<CClass> descriptor;
    for (const auto& candidate : environment_->classes)
        if (handle.type() == candidate.type().id()) {
            descriptor = candidate;
            break;
        }
    if (descriptor) {
        const auto define_value = [&](std::string_view name, napi_value value) {
            napi_property_descriptor property{};
            property.value = value;
            property.attributes = napi_enumerable;
            return napi_create_string_utf8(env, name.data(), name.size(), &property.name) ==
                       napi_ok &&
                   napi_define_properties(env, proxy, 1, &property) == napi_ok;
        };
        napi_value name{};
        if (napi_create_string_utf8(env, descriptor->name().data(), descriptor->name().size(),
                                    &name) != napi_ok ||
            !define_value("class", name))
            return false;
        for (const auto& method : descriptor->methods()) {
            auto callable = make_callable(
                [binding = *this, class_info = *descriptor, handle, member = method.name](
                    std::span<const BoundaryValue> args, std::pmr::memory_resource* resource) {
                    return class_info.invoke(binding.objects(), handle, member, args, {}, resource);
                });
            napi_value member{};
            if (!write(BoundaryValue{std::move(callable)}, member) ||
                !define_value(method.name, member))
                return false;
        }
        for (const auto& member : descriptor->properties()) {
            napi_property_descriptor property{};
            property.getter = &Binding::get_property;
            property.setter =
                member.setter && !handle.is_const() ? &Binding::set_property : nullptr;
            property.data = const_cast<NamedProperty*>(&member);
            property.attributes = napi_enumerable;
            if (napi_create_string_utf8(env, member.name.data(), member.name.size(),
                                        &property.name) != napi_ok ||
                napi_define_properties(env, proxy, 1, &property) != napi_ok)
                return false;
        }
    } else if (const auto* cell = find_cell<bool, char, signed char, unsigned char, wchar_t,
                                           char8_t, char16_t, char32_t, short, unsigned short,
                                           int, unsigned int, long, unsigned long, long long,
                                           unsigned long long, float, double, long double>(
                   handle.type())) {
        napi_property_descriptor property{};
        property.utf8name = "value";
        property.getter = &Binding::get_cell;
        property.setter = handle.is_const() ? nullptr : &Binding::set_cell;
        property.data = const_cast<CellAccess*>(cell);
        property.attributes = napi_enumerable;
        if (napi_define_properties(env, proxy, 1, &property) != napi_ok)
            return false;
    }
    // Reserve before creating the weak reference, so a vector allocation failure
    // cannot lose a successfully created reference.
    cache.reserve(cache.size() + 1);
    napi_ref weak{};
    if (napi_create_reference(env, proxy, 0, &weak) != napi_ok)
        return false;
    cache.push_back({handle.id(), handle.is_const(), weak});
    output = proxy;
    return true;
}

inline napi_value Binding::property_callback(napi_env env, napi_callback_info info,
                                             bool writing) noexcept {
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    try {
#endif
        napi_value receiver{}, argument{};
        void* opaque{};
        std::size_t count = writing ? 1 : 0;
        if (napi_get_cb_info(env, info, &count, writing ? &argument : nullptr, &receiver,
                             &opaque) != napi_ok ||
            !opaque)
            return raise(env, failure(InvocationError::invalid_receiver));
        auto* proxy = unwrap_proxy(env, receiver);
        if (!proxy || !proxy->handle)
            return raise(env, failure(InvocationError::invalid_receiver));
        auto execution = proxy->binding.objects().execution();
        const auto& property = *static_cast<const NamedProperty*>(opaque);
        InvocationResult result;
        if (writing) {
            if (!property.setter || proxy->handle.is_const())
                return raise(env, failure(InvocationError::read_only_member));
            if (count != 1)
                return raise(env, failure(InvocationError::wrong_arity));
            auto value = proxy->binding.read(argument);
            if (!value)
                return raise(env, value);
            if (!value.value)
                return raise(env, failure(InvocationError::argument_conversion));
            result = property.setter->invoke(proxy->binding.objects(), proxy->handle,
                                             std::span<const BoundaryValue>(&*value.value, 1));
        } else {
            result = property.getter.invoke(proxy->binding.objects(), proxy->handle, {});
        }
        if (!result)
            return raise(env, result);
        napi_value output{};
        if (result.value ? proxy->binding.write(*result.value, output)
                         : napi_get_undefined(env, &output) == napi_ok)
            return output;
        return raise(env,
                     failure(InvocationError::return_conversion, ConversionError::incompatible));
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    } catch (...) {
        return raise(env, failure(InvocationError::native_exception));
    }
#endif
}

inline napi_value Binding::cell_callback(napi_env env, napi_callback_info info,
                                         bool writing) noexcept {
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    try {
#endif
        napi_value receiver{}, argument{};
        void* opaque{};
        std::size_t count = writing ? 1 : 0;
        if (napi_get_cb_info(env, info, &count, writing ? &argument : nullptr, &receiver,
                             &opaque) != napi_ok || !opaque)
            return raise(env, failure(InvocationError::invalid_receiver));
        auto* proxy = unwrap_proxy(env, receiver);
        const auto& cell = *static_cast<const CellAccess*>(opaque);
        if (!proxy || !proxy->handle || proxy->handle.type() != cell.type)
            return raise(env, failure(InvocationError::invalid_receiver));
        auto execution = proxy->binding.objects().execution();
        InvocationResult result;
        if (writing) {
            if (proxy->handle.is_const())
                return raise(env, failure(InvocationError::read_only_member));
            if (count != 1)
                return raise(env, failure(InvocationError::wrong_arity));
            auto input = proxy->binding.read(argument);
            if (!input)
                return raise(env, input);
            if (!input.value)
                return raise(env, failure(InvocationError::argument_conversion));
            result = cell.write(proxy->handle, *input.value);
        } else {
            result = cell.read(proxy->handle);
        }
        if (!result)
            return raise(env, result);
        napi_value output{};
        if (result.value ? proxy->binding.write(*result.value, output)
                         : napi_get_undefined(env, &output) == napi_ok)
            return output;
        return raise(env, failure(InvocationError::return_conversion, ConversionError::incompatible));
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    } catch (...) {
        return raise(env, failure(InvocationError::native_exception));
    }
#endif
}

inline bool Binding::write(const BoundaryValue& input, napi_value& output) const {
    const auto env = environment_->env;
    output = nullptr;
    if (!env)
        return false;
    if (std::holds_alternative<Null>(input))
        return napi_get_null(env, &output) == napi_ok;
    if (const auto* value = std::get_if<bool>(&input))
        return napi_get_boolean(env, *value, &output) == napi_ok;
    if (const auto* value = std::get_if<std::pmr::string>(&input))
        return napi_create_string_utf8(env, value->data(), value->size(), &output) == napi_ok;
    if (const auto* member = std::get_if<EnumerationValue>(&input))
        return !member->name.empty() &&
               napi_create_string_utf8(env, member->name.data(), member->name.size(), &output) ==
                   napi_ok;
    if (const auto* value = std::get_if<Number>(&input)) {
        constexpr std::int64_t safe = 9007199254740991LL;
        if (const auto* integer = std::get_if<std::int64_t>(&value->storage);
            integer && (*integer < -safe || *integer > safe))
            return napi_create_bigint_int64(env, *integer, &output) == napi_ok;
        if (const auto* integer = std::get_if<std::uint64_t>(&value->storage);
            integer && *integer > static_cast<std::uint64_t>(safe))
            return napi_create_bigint_uint64(env, *integer, &output) == napi_ok;
        const auto converted =
            convert<double>(input, {.allow_lossy = false, .allow_nonfinite = true});
        return converted && napi_create_double(env, *converted.value, &output) == napi_ok;
    }
    if (const auto* handle = std::get_if<ObjectHandle>(&input))
        return write_object(*handle, output);
    if (const auto* value = std::get_if<CallableHandle>(&input); value && *value) {
        auto data = std::make_unique<Callback>(Callback{*this, *value});
        if (napi_create_function(env, nullptr, 0, &Binding::callback, data.get(), &output) !=
                napi_ok ||
            napi_type_tag_object(env, output, &callable_tag) != napi_ok ||
            napi_wrap(
                env, output, data.get(),
                [](napi_env, void* pointer, void*) { delete static_cast<Callback*>(pointer); },
                nullptr, nullptr) != napi_ok) {
            output = nullptr;
            return false;
        }
        (void)data.release();
        return true;
    }
    return false;
}

inline bool Binding::expose_shared_state(std::shared_ptr<SharedState> state,
                                         napi_value& output) const {
    output = nullptr;
    const auto env = environment_->env;
    if (!env || !state)
        return false;
    napi_value object{};
    if (napi_create_object(env, &object) != napi_ok)
        return false;
    enum class Operation { get, set, erase, take };
    constexpr std::pair<const char*, Operation> operations[] = {{"get", Operation::get},
                                                                {"set", Operation::set},
                                                                {"erase", Operation::erase},
                                                                {"take", Operation::take}};
    for (const auto& [name, operation] : operations) {
        auto callable = make_callable([state, operation](
                                          std::span<const BoundaryValue> args,
                                          std::pmr::memory_resource* resource) -> InvocationResult {
            if (args.size() != (operation == Operation::set ? 2u : 1u))
                return failure(InvocationError::wrong_arity);
            const auto* key = std::get_if<std::pmr::string>(&args[0]);
            if (!key || key->empty())
                return {{}, InvocationError::argument_conversion, 0, ConversionError::incompatible};
            if (operation == Operation::set) {
                if (!state->set(*key, args[1]))
                    return {
                        {}, InvocationError::argument_conversion, 1, ConversionError::incompatible};
                return success(true);
            }
            if (operation == Operation::erase)
                return success(state->erase(*key));
            auto value =
                operation == Operation::get ? state->get(*key, resource) : state->take(*key);
            return {std::move(value), InvocationError::none, {}, ConversionError::none};
        });
        napi_value function{};
        napi_property_descriptor property{};
        property.utf8name = name;
        property.attributes = napi_enumerable;
        if (!write(BoundaryValue{std::move(callable)}, function))
            return false;
        property.value = function;
        if (napi_define_properties(env, object, 1, &property) != napi_ok)
            return false;
    }
    output = object;
    return true;
}

inline bool Binding::expose_numeric_cast(napi_value& function) const {
    function = nullptr;
    const auto env = environment_->env;
    if (!env)
        return false;
    auto data = std::make_unique<Binding>(*this);
    napi_value created{};
    if (napi_create_function(env, nullptr, 0, &Binding::numeric_cast_callback, data.get(),
                             &created) != napi_ok ||
        napi_wrap(
            env, created, data.get(),
            [](napi_env, void* pointer, void*) { delete static_cast<Binding*>(pointer); }, nullptr,
            nullptr) != napi_ok)
        return false;
    (void)data.release();
    function = created;
    return true;
}

inline napi_value Binding::numeric_cast_callback(napi_env env, napi_callback_info info) noexcept {
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    try {
#endif
        void* opaque{};
        std::size_t count{};
        if (napi_get_cb_info(env, info, &count, nullptr, nullptr, &opaque) != napi_ok || !opaque)
            return raise(env, failure(InvocationError::invalid_callable));
        if (count != 2)
            return raise(env, failure(InvocationError::wrong_arity));
        napi_value arguments[2]{};
        if (napi_get_cb_info(env, info, &count, arguments, nullptr, nullptr) != napi_ok)
            return raise(env, failure(InvocationError::native_exception));
        const auto& binding = *static_cast<Binding*>(opaque);
        auto execution = binding.objects().execution();
        const auto name = binding.read(arguments[0]);
        const auto input = binding.read(arguments[1]);
        if (!name)
            return raise(env, name);
        if (!input)
            return raise(env, input);
        const auto* text = name.value ? std::get_if<std::pmr::string>(&*name.value) : nullptr;
        if (!text || !input.value)
            return raise(
                env, failure(InvocationError::argument_conversion, ConversionError::incompatible));
        const auto normalized =
            ilcpl::detail::normalize_type_name(*text, std::pmr::get_default_resource());
        for (const auto& entry : ilcpl::detail::fundamental_names) {
            if (entry.name != normalized)
                continue;
            const auto converted = cast_native(entry.id, *input.value);
            if (!converted)
                return raise(env, failure(InvocationError::argument_conversion, converted.error));
            const auto* number = std::get_if<Number>(&*converted.value);
            if (!number)
                break;
            auto retained = std::make_unique<Number>(*number);
            napi_value result{};
            if (napi_create_object(env, &result) != napi_ok ||
                napi_type_tag_object(env, result, &typed_number_tag) != napi_ok ||
                napi_wrap(
                    env, result, retained.get(),
                    [](napi_env, void* pointer, void*) { delete static_cast<Number*>(pointer); },
                    nullptr, nullptr) != napi_ok)
                return raise(env, failure(InvocationError::native_exception));
            (void)retained.release();
            return result;
        }
        return raise(env,
                     failure(InvocationError::argument_conversion, ConversionError::incompatible));
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    } catch (...) {
        return raise(env, failure(InvocationError::native_exception));
    }
#endif
}

inline napi_value Binding::callback(napi_env env, napi_callback_info info) noexcept {
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    try {
#endif
        void* opaque{};
        std::size_t count{};
        if (napi_get_cb_info(env, info, &count, nullptr, nullptr, &opaque) != napi_ok || !opaque)
            return raise(env, failure(InvocationError::invalid_callable));
        auto& data = *static_cast<Callback*>(opaque);
        auto execution = data.binding.objects().execution();
        std::vector<napi_value> arguments(count);
        if (count &&
            napi_get_cb_info(env, info, &count, arguments.data(), nullptr, nullptr) != napi_ok)
            return raise(env, failure(InvocationError::native_exception));
        std::pmr::vector<BoundaryValue> values;
        values.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            auto converted = data.binding.read(arguments[i]);
            if (!converted)
                return raise(env, converted);
            if (!converted.value)
                return raise(env, failure(InvocationError::argument_conversion,
                                          ConversionError::incompatible));
            values.push_back(std::move(*converted.value));
        }
        const auto result = invoke_callable(data.callable, values);
        if (!result)
            return raise(env, result);
        napi_value output{};
        if (result.value ? data.binding.write(*result.value, output)
                         : napi_get_undefined(env, &output) == napi_ok)
            return output;
        return raise(env,
                     failure(InvocationError::return_conversion, ConversionError::incompatible));
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    } catch (...) {
        return raise(env, failure(InvocationError::native_exception));
    }
#endif
}

} // namespace ilcpl::node
