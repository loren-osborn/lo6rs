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
class CBinding {
    struct CProxyCache {
        ObjectId m_id;
        bool m_bReadonly;
        napi_ref m_pWeak;
    };
    struct CEnvironment {
        napi_env m_pEnv;
        std::shared_ptr<CObjectRegistry> m_pObjects;
        std::vector<CClass> m_classes;
        std::vector<CProxyCache> m_proxies;
    };
    struct CRoot {
        std::shared_ptr<CEnvironment> m_pEnvironment;
        napi_ref m_pReference{};
        ~CRoot() {
            if (m_pReference && m_pEnvironment->m_pEnv)
                napi_delete_reference(m_pEnvironment->m_pEnv, m_pReference);
        }
    };
    struct CCallback;
    struct CProxy;
    struct CCellAccess {
        CTypeId m_type;
        CInvocationResult (*m_pRead)(const CObjectHandle&);
        CInvocationResult (*m_pWrite)(const CObjectHandle&, const BoundaryValue&);
    };

    template <class T> static constexpr CCellAccess cellAccess() {
        return {type_id<T>(),
                [](const CObjectHandle& handle) -> CInvocationResult {
                    const auto* value_ptr = handle.template get<const T>();
                    if (!value_ptr)
                        return failure(InvocationError::INVALID_RECEIVER);
                    return function_detail::return_value(*value_ptr,
                                                         std::pmr::get_default_resource());
                },
                [](const CObjectHandle& handle, const BoundaryValue& input) -> CInvocationResult {
                    auto* value_ptr = handle.template get<T>();
                    if (!value_ptr)
                        return failure(InvocationError::READ_ONLY_MEMBER);
                    const auto converted = convert<T>(input);
                    if (!converted)
                        return failure(InvocationError::ARGUMENT_CONVERSION, converted.m_error);
                    *value_ptr = *converted.m_value;
                    return {};
                }};
    }
    template <class... T> static const CCellAccess* findCell(std::optional<CTypeId> type) {
        static constexpr std::array CELLS{cellAccess<T>()...};
        for (const auto& cell : CELLS)
            if (cell.m_type == type)
                return &cell;
        return nullptr;
    }
    static inline constexpr napi_type_tag OBJECT_TAG{0x1c1c9af90d23bc46ULL, 0xb851a96f645120d2ULL};
    static inline constexpr napi_type_tag TYPED_NUMBER_TAG{0x6f131ca1d827468fULL,
                                                           0xb4d86a2510db33e9ULL};
    static inline constexpr napi_type_tag CALLABLE_TAG{0x3949d8c26558d861ULL,
                                                       0x9ad373a2ee251b42ULL};
    struct CScope {
        napi_env m_pEnv;
        napi_handle_scope m_pScope{};
        explicit CScope(napi_env e_ptr) : m_pEnv(e_ptr) {
            if (napi_open_handle_scope(m_pEnv, &m_pScope) != napi_ok)
                m_pScope = nullptr;
        }
        ~CScope() {
            if (m_pScope)
                napi_close_handle_scope(m_pEnv, m_pScope);
        }
    };

public:
    [[nodiscard]] static std::optional<CBinding>
    create(napi_env env_ptr, std::shared_ptr<CObjectRegistry> objects_ptr = {}) {
        if (!env_ptr)
            return {};
        if (!objects_ptr)
            objects_ptr = std::make_shared<CObjectRegistry>();
        auto environment_ptr =
            std::make_shared<CEnvironment>(CEnvironment{env_ptr, std::move(objects_ptr), {}, {}});
        auto cleanup_ptr = std::make_unique<std::shared_ptr<CEnvironment>>(environment_ptr);
        if (napi_add_env_cleanup_hook(
                env_ptr,
                [](void* data_ptr) {
                    std::unique_ptr<std::shared_ptr<CEnvironment>> owned_ptr(
                        static_cast<std::shared_ptr<CEnvironment>*>(data_ptr));
                    (*owned_ptr)->m_pEnv = nullptr;
                },
                cleanup_ptr.get()) != napi_ok)
            return {};
        (void)cleanup_ptr.release();
        return CBinding(std::move(environment_ptr));
    }

    [[nodiscard]] CObjectRegistry& objects() const noexcept {
        return *m_pEnvironment->m_pObjects;
    }

    /// Publish a JavaScript function accepting (native type name, value).
    /// Its opaque result preserves explicit numeric type intent on input.
    bool exposeNumericCast(napi_value& function) const;

    /// Publish a factory for an owned arithmetic reference cell. Its value
    /// property uses checked conversions; native calls receive the actual T&.
    template <class T>
        requires(std::is_arithmetic_v<T> && std::is_same_v<T, std::remove_cv_t<T>>)
    bool exposeReferenceCell(napi_value& function) const {
        auto factory = make_callable([binding =
                                          *this](std::span<const BoundaryValue> args,
                                                 std::pmr::memory_resource*) -> CInvocationResult {
            if (args.size() != 1)
                return failure(InvocationError::WRONG_ARITY);
            const auto initial = convert<T>(args[0]);
            if (!initial)
                return {{}, InvocationError::ARGUMENT_CONVERSION, 0, initial.m_error};
            return object_call_detail::handle_result(binding.objects().make<T>(*initial.m_value));
        });
        return write(BoundaryValue{std::move(factory)}, function);
    }

    /// Expose explicitly shared variables through get/set/erase/take methods.
    /// Cooperating bindings should use the same object registry.
    bool exposeSharedState(std::shared_ptr<CSharedState> state_ptr, napi_value& output) const;

    /// Metadata arrays and names in the descriptor must outlive the environment.
    bool exposeClass(CClass descriptor, napi_value& constructor) const {
        if (!m_pEnvironment->m_pEnv)
            return false;
        for (const auto& existing : m_pEnvironment->m_classes)
            if (existing.type().id() == descriptor.type().id() ||
                existing.name() == descriptor.name())
                return false;
        m_pEnvironment->m_classes.push_back(descriptor);
        auto callable =
            make_callable([binding = *this, descriptor](std::span<const BoundaryValue> args,
                                                        std::pmr::memory_resource* resource_ptr) {
                return descriptor.construct(binding.objects(), args, {}, resource_ptr);
            });
        if (write(BoundaryValue{std::move(callable)}, constructor))
            return true;
        m_pEnvironment->m_classes.pop_back();
        return false;
    }

    [[nodiscard]] CInvocationResult
    read(napi_value input_ptr,
         std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) const {
        const auto env_ptr = m_pEnvironment->m_pEnv;
        if (!env_ptr || !input_ptr)
            return failure(InvocationError::INVALID_CALLABLE);
        napi_valuetype type{};
        if (napi_typeof(env_ptr, input_ptr, &type) != napi_ok)
            return apiFailure(resource_ptr);
        switch (type) {
        case napi_undefined:
            return {}; // void result, not an explicit supplied argument
        case napi_null:
            return success(CNull{});
        case napi_boolean: {
            bool value_bool{};
            if (napi_get_value_bool(env_ptr, input_ptr, &value_bool) != napi_ok)
                return apiFailure(resource_ptr);
            return success(value_bool);
        }
        case napi_number: {
            double value{};
            if (napi_get_value_double(env_ptr, input_ptr, &value) != napi_ok)
                return apiFailure(resource_ptr);
            return success(CNumber{static_cast<long double>(value), {}});
        }
        case napi_bigint: {
            std::int64_t signed_value{};
            bool exact_bool{};
            if (napi_get_value_bigint_int64(env_ptr, input_ptr, &signed_value, &exact_bool) !=
                napi_ok)
                return apiFailure(resource_ptr);
            const CNumericPreference preference{NumericCategory::INTEGER, {}, {}};
            if (exact_bool)
                return success(CNumber{signed_value, preference});
            std::uint64_t unsigned_value{};
            if (napi_get_value_bigint_uint64(env_ptr, input_ptr, &unsigned_value, &exact_bool) !=
                napi_ok)
                return apiFailure(resource_ptr);
            if (exact_bool)
                return success(CNumber{unsigned_value, preference});
            return failure(InvocationError::ARGUMENT_CONVERSION, ConversionError::OUT_OF_RANGE);
        }
        case napi_string: {
            auto text = readString(input_ptr, resource_ptr);
            if (!text)
                return apiFailure(resource_ptr);
            return success(std::move(*text));
        }
        case napi_object:
            return readObject(input_ptr);
        case napi_function: {
            if (auto wrapped = readWrappedCallable(input_ptr))
                return success(std::move(wrapped));
            auto callable = capture(input_ptr, resource_ptr);
            if (!callable)
                return apiFailure(resource_ptr);
            return success(std::move(callable));
        }
        default:
            return failure(InvocationError::ARGUMENT_CONVERSION, ConversionError::INCOMPATIBLE);
        }
    }

    /// Convert direct values without coercing arbitrary JavaScript objects or
    /// losing integer precision. Registered classes expose their metadata;
    /// unregistered object handles remain opaque. Enum conversion is deferred.
    [[nodiscard]] bool write(const BoundaryValue& input, napi_value& output) const;

    [[nodiscard]] CCallableHandle
    capture(napi_value function_ptr,
            std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) const {
        const auto env_ptr = m_pEnvironment->m_pEnv;
        napi_valuetype type{};
        if (!env_ptr || !function_ptr || napi_typeof(env_ptr, function_ptr, &type) != napi_ok ||
            type != napi_function)
            return {};
        auto root_ptr =
            std::allocate_shared<CRoot>(std::pmr::polymorphic_allocator<CRoot>(resource_ptr));
        root_ptr->m_pEnvironment = m_pEnvironment;
        if (napi_create_reference(env_ptr, function_ptr, 1, &root_ptr->m_pReference) != napi_ok)
            return {};
        return make_callable(
            [binding = *this, root_ptr](std::span<const BoundaryValue> args,
                                        std::pmr::memory_resource* result_resource_ptr) {
                return binding.call(*root_ptr, args, result_resource_ptr);
            },
            resource_ptr);
    }

    /// Retain a receiver, not its current function. Resolve its named property
    /// on every call and invoke it with that receiver as JavaScript `this`.
    /// Missing or non-callable properties fail at invocation time.
    [[nodiscard]] CCallableHandle
    captureNamed(napi_value receiver_ptr, std::string_view name,
                 std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) const {
        const auto env_ptr = m_pEnvironment->m_pEnv;
        napi_valuetype type{};
        if (!env_ptr || !receiver_ptr || name.empty() ||
            napi_typeof(env_ptr, receiver_ptr, &type) != napi_ok ||
            (type != napi_object && type != napi_function))
            return {};
        auto root_ptr =
            std::allocate_shared<CRoot>(std::pmr::polymorphic_allocator<CRoot>(resource_ptr));
        root_ptr->m_pEnvironment = m_pEnvironment;
        if (napi_create_reference(env_ptr, receiver_ptr, 1, &root_ptr->m_pReference) != napi_ok)
            return {};
        return make_callable(
            [binding = *this, root_ptr, name = std::pmr::string(name, resource_ptr)](
                std::span<const BoundaryValue> args,
                std::pmr::memory_resource* result_resource_ptr) {
                return binding.call(*root_ptr, args, result_resource_ptr, std::string_view(name));
            },
            resource_ptr);
    }

private:
    explicit CBinding(std::shared_ptr<CEnvironment> environment_ptr)
        : m_pEnvironment(std::move(environment_ptr)) {}
    static CInvocationResult success(BoundaryValue value) {
        return {std::move(value), InvocationError::NONE, {}, ConversionError::NONE};
    }
    static CInvocationResult failure(InvocationError error,
                                     ConversionError conversion = ConversionError::NONE) {
        return {{}, error, {}, conversion};
    }
    [[nodiscard]] std::optional<std::pmr::string>
    readString(napi_value input_ptr, std::pmr::memory_resource* resource_ptr) const {
        const auto env_ptr = m_pEnvironment->m_pEnv;
        std::size_t length{};
        if (napi_get_value_string_utf8(env_ptr, input_ptr, nullptr, 0, &length) != napi_ok ||
            length == std::numeric_limits<std::size_t>::max())
            return {};
        std::pmr::string text(length + 1, '\0', resource_ptr);
        std::size_t written{};
        if (napi_get_value_string_utf8(env_ptr, input_ptr, text.data(), text.size(), &written) !=
            napi_ok)
            return {};
        text.resize(written);
        return text;
    }
    /// Consume a pending engine exception rather than letting it leak into a
    /// subsequent native invocation. Secondary stringify errors are cleared.
    [[nodiscard]] CInvocationResult apiFailure(std::pmr::memory_resource* resource_ptr) const {
        const auto env_ptr = m_pEnvironment->m_pEnv;
        if (!env_ptr)
            return failure(InvocationError::INVALID_CALLABLE);
        bool pending_bool{};
        if (napi_is_exception_pending(env_ptr, &pending_bool) != napi_ok || !pending_bool)
            return failure(InvocationError::NATIVE_EXCEPTION);
        auto result = failure(InvocationError::SCRIPT_EXCEPTION);
        napi_value error_ptr{}, text_ptr{};
        if (napi_get_and_clear_last_exception(env_ptr, &error_ptr) == napi_ok &&
            napi_coerce_to_string(env_ptr, error_ptr, &text_ptr) == napi_ok)
            result.m_message = readString(text_ptr, resource_ptr);
        if (napi_is_exception_pending(env_ptr, &pending_bool) == napi_ok && pending_bool)
            napi_get_and_clear_last_exception(env_ptr, &error_ptr);
        return result;
    }
    [[nodiscard]] CInvocationResult call(const CRoot& root, std::span<const BoundaryValue> args,
                                         std::pmr::memory_resource* resource_ptr,
                                         std::optional<std::string_view> name = {}) const {
        const auto env_ptr = m_pEnvironment->m_pEnv;
        if (!env_ptr)
            return failure(InvocationError::INVALID_CALLABLE);
        auto execution = objects().execution();
        CScope scope(env_ptr);
        if (!scope.m_pScope)
            return apiFailure(resource_ptr);
        napi_value function_ptr{}, receiver_ptr{}, result_ptr{};
        napi_value retained_ptr{};
        if (napi_get_reference_value(env_ptr, root.m_pReference, &retained_ptr) != napi_ok ||
            !retained_ptr)
            return apiFailure(resource_ptr);
        if (name) {
            receiver_ptr = retained_ptr;
            napi_value key_ptr{};
            if (napi_create_string_utf8(env_ptr, name->data(), name->size(), &key_ptr) != napi_ok ||
                napi_get_property(env_ptr, receiver_ptr, key_ptr, &function_ptr) != napi_ok)
                return apiFailure(resource_ptr);
            napi_valuetype type{};
            if (napi_typeof(env_ptr, function_ptr, &type) != napi_ok)
                return apiFailure(resource_ptr);
            if (type != napi_function)
                return failure(InvocationError::INVALID_CALLABLE);
        } else {
            function_ptr = retained_ptr;
            if (napi_get_undefined(env_ptr, &receiver_ptr) != napi_ok)
                return apiFailure(resource_ptr);
        }
        std::pmr::vector<napi_value> values(args.size(), nullptr, resource_ptr);
        for (std::size_t i = 0; i < args.size(); ++i) {
            if (!write(args[i], values[i])) {
                auto error = apiFailure(resource_ptr);
                if (error.m_error == InvocationError::NATIVE_EXCEPTION)
                    error = failure(InvocationError::ARGUMENT_CONVERSION,
                                    ConversionError::INCOMPATIBLE);
                error.m_argumentIndex = i;
                return error;
            }
        }
        if (napi_call_function(env_ptr, receiver_ptr, function_ptr, values.size(), values.data(),
                               &result_ptr) != napi_ok)
            return apiFailure(resource_ptr);
        return read(result_ptr, resource_ptr);
    }
    static napi_value raise(napi_env env_ptr, const CInvocationResult& error) noexcept {
        bool pending_bool{};
        if (napi_is_exception_pending(env_ptr, &pending_bool) == napi_ok && pending_bool)
            return nullptr;
        const char* message_ptr =
            error.m_message ? error.m_message->c_str() : invocation_error_message(error.m_error);
        if (script_error_category(error.m_error) == ScriptErrorCategory::TYPE_ERROR)
            napi_throw_type_error(env_ptr, "ILCPL_TYPE_ERROR", message_ptr);
        else
            napi_throw_error(env_ptr, "ILCPL_INVOCATION_ERROR", message_ptr);
        return nullptr;
    }
    [[nodiscard]] CInvocationResult readObject(napi_value input_ptr) const;
    [[nodiscard]] CCallableHandle readWrappedCallable(napi_value input_ptr) const;
    [[nodiscard]] bool writeObject(const CObjectHandle& handle, napi_value& output) const;
    static CProxy* unwrapProxy(napi_env env_ptr, napi_value input_ptr) noexcept;
    static napi_value propertyCallback(napi_env env_ptr, napi_callback_info info_ptr,
                                       bool writing_bool) noexcept;
    static napi_value getProperty(napi_env env_ptr, napi_callback_info info_ptr) noexcept {
        return propertyCallback(env_ptr, info_ptr, false);
    }
    static napi_value setProperty(napi_env env_ptr, napi_callback_info info_ptr) noexcept {
        return propertyCallback(env_ptr, info_ptr, true);
    }
    static napi_value cellCallback(napi_env env_ptr, napi_callback_info info_ptr,
                                   bool writing_bool) noexcept;
    static napi_value getCell(napi_env env_ptr, napi_callback_info info_ptr) noexcept {
        return cellCallback(env_ptr, info_ptr, false);
    }
    static napi_value setCell(napi_env env_ptr, napi_callback_info info_ptr) noexcept {
        return cellCallback(env_ptr, info_ptr, true);
    }
    static napi_value callback(napi_env env_ptr, napi_callback_info info_ptr) noexcept;
    static napi_value numericCastCallback(napi_env env_ptr, napi_callback_info info_ptr) noexcept;
    std::shared_ptr<CEnvironment> m_pEnvironment;
};

struct CBinding::CCallback {
    CBinding m_binding;
    CCallableHandle m_callable;
};
struct CBinding::CProxy {
    CBinding m_binding;
    CObjectHandle m_handle;
};

inline CBinding::CProxy* CBinding::unwrapProxy(napi_env env_ptr, napi_value input_ptr) noexcept {
    bool tagged_bool{};
    void* pointer_ptr{};
    if (napi_check_object_type_tag(env_ptr, input_ptr, &OBJECT_TAG, &tagged_bool) != napi_ok ||
        !tagged_bool || napi_unwrap(env_ptr, input_ptr, &pointer_ptr) != napi_ok)
        return nullptr;
    return static_cast<CProxy*>(pointer_ptr);
}

inline CInvocationResult CBinding::readObject(napi_value input_ptr) const {
    bool tagged_bool{};
    void* data_ptr{};
    const auto env_ptr = m_pEnvironment->m_pEnv;
    if (napi_check_object_type_tag(env_ptr, input_ptr, &TYPED_NUMBER_TAG, &tagged_bool) ==
            napi_ok &&
        tagged_bool && napi_unwrap(env_ptr, input_ptr, &data_ptr) == napi_ok && data_ptr)
        return success(*static_cast<const CNumber*>(data_ptr));
    if (const auto* proxy_ptr = unwrapProxy(m_pEnvironment->m_pEnv, input_ptr);
        proxy_ptr && proxy_ptr->m_handle)
        return success(proxy_ptr->m_handle);
    return failure(InvocationError::ARGUMENT_CONVERSION, ConversionError::INCOMPATIBLE);
}

inline CCallableHandle CBinding::readWrappedCallable(napi_value input_ptr) const {
    bool tagged_bool{};
    void* pointer_ptr{};
    if (napi_check_object_type_tag(m_pEnvironment->m_pEnv, input_ptr, &CALLABLE_TAG,
                                   &tagged_bool) != napi_ok ||
        !tagged_bool || napi_unwrap(m_pEnvironment->m_pEnv, input_ptr, &pointer_ptr) != napi_ok ||
        !pointer_ptr)
        return {};
    return static_cast<CCallback*>(pointer_ptr)->m_callable;
}

inline bool CBinding::writeObject(const CObjectHandle& handle, napi_value& output) const {
    const auto env_ptr = m_pEnvironment->m_pEnv;
    if (!env_ptr || !handle)
        return false;
    // Weak references preserve JavaScript identity while a proxy is reachable
    // without extending its lifetime. Mutable and read-only views are distinct.
    auto& cache = m_pEnvironment->m_proxies;
    for (auto it = cache.begin(); it != cache.end();) {
        napi_value existing_ptr{};
        if (napi_get_reference_value(env_ptr, it->m_pWeak, &existing_ptr) != napi_ok)
            return false;
        if (!existing_ptr) {
            if (napi_delete_reference(env_ptr, it->m_pWeak) != napi_ok)
                return false;
            it = cache.erase(it);
            continue;
        }
        if (it->m_id == handle.id() && it->m_bReadonly == handle.isConst()) {
            output = existing_ptr;
            return true;
        }
        ++it;
    }
    napi_value proxy_ptr{};
    if (napi_create_object(env_ptr, &proxy_ptr) != napi_ok ||
        napi_type_tag_object(env_ptr, proxy_ptr, &OBJECT_TAG) != napi_ok)
        return false;
    auto data_ptr = std::make_unique<CProxy>(CProxy{*this, handle});
    if (napi_wrap(
            env_ptr, proxy_ptr, data_ptr.get(),
            [](napi_env, void* pointer_ptr, void*) { delete static_cast<CProxy*>(pointer_ptr); },
            nullptr, nullptr) != napi_ok)
        return false;
    (void)data_ptr.release();
    std::optional<CClass> descriptor;
    for (const auto& candidate : m_pEnvironment->m_classes)
        if (handle.type() == candidate.type().id()) {
            descriptor = candidate;
            break;
        }
    if (descriptor) {
        const auto define_value = [&](std::string_view name, napi_value value_ptr) {
            napi_property_descriptor property{};
            property.value = value_ptr;
            property.attributes = napi_enumerable;
            return napi_create_string_utf8(env_ptr, name.data(), name.size(), &property.name) ==
                       napi_ok &&
                   napi_define_properties(env_ptr, proxy_ptr, 1, &property) == napi_ok;
        };
        napi_value name_ptr{};
        if (napi_create_string_utf8(env_ptr, descriptor->name().data(), descriptor->name().size(),
                                    &name_ptr) != napi_ok ||
            !define_value("class", name_ptr))
            return false;
        for (const auto& method : descriptor->methods()) {
            auto callable = make_callable(
                [binding = *this, class_info = *descriptor, handle, member = method.m_name](
                    std::span<const BoundaryValue> args, std::pmr::memory_resource* resource_ptr) {
                    return class_info.invoke(binding.objects(), handle, member, args, {},
                                             resource_ptr);
                });
            napi_value member_ptr{};
            if (!write(BoundaryValue{std::move(callable)}, member_ptr) ||
                !define_value(method.m_name, member_ptr))
                return false;
        }
        for (const auto& member : descriptor->properties()) {
            napi_property_descriptor property{};
            property.getter = &CBinding::getProperty;
            property.setter =
                member.m_setter && !handle.isConst() ? &CBinding::setProperty : nullptr;
            property.data = const_cast<CNamedProperty*>(&member);
            property.attributes = napi_enumerable;
            if (napi_create_string_utf8(env_ptr, member.m_name.data(), member.m_name.size(),
                                        &property.name) != napi_ok ||
                napi_define_properties(env_ptr, proxy_ptr, 1, &property) != napi_ok)
                return false;
        }
    } else if (const auto* cell_ptr =
                   findCell<bool, char, signed char, unsigned char, wchar_t, char8_t, char16_t,
                            char32_t, short, unsigned short, int, unsigned int, long, unsigned long,
                            long long, unsigned long long, float, double, long double>(
                       handle.type())) {
        napi_property_descriptor property{};
        property.utf8name = "value";
        property.getter = &CBinding::getCell;
        property.setter = handle.isConst() ? nullptr : &CBinding::setCell;
        property.data = const_cast<CCellAccess*>(cell_ptr);
        property.attributes = napi_enumerable;
        if (napi_define_properties(env_ptr, proxy_ptr, 1, &property) != napi_ok)
            return false;
    }
    // Reserve before creating the weak reference, so a vector allocation failure
    // cannot lose a successfully created reference.
    cache.reserve(cache.size() + 1);
    napi_ref weak_ptr{};
    if (napi_create_reference(env_ptr, proxy_ptr, 0, &weak_ptr) != napi_ok)
        return false;
    cache.push_back({handle.id(), handle.isConst(), weak_ptr});
    output = proxy_ptr;
    return true;
}

inline napi_value CBinding::propertyCallback(napi_env env_ptr, napi_callback_info info_ptr,
                                             bool writing_bool) noexcept {
    return ::ilcpl::detail::invoke_guarded(
        [&]() -> napi_value {
            napi_value receiver_ptr{}, argument_ptr{};
            void* opaque_ptr{};
            std::size_t count = writing_bool ? 1 : 0;
            if (napi_get_cb_info(env_ptr, info_ptr, &count, writing_bool ? &argument_ptr : nullptr,
                                 &receiver_ptr, &opaque_ptr) != napi_ok ||
                !opaque_ptr)
                return raise(env_ptr, failure(InvocationError::INVALID_RECEIVER));
            auto* proxy_ptr = unwrapProxy(env_ptr, receiver_ptr);
            if (!proxy_ptr || !proxy_ptr->m_handle)
                return raise(env_ptr, failure(InvocationError::INVALID_RECEIVER));
            auto execution = proxy_ptr->m_binding.objects().execution();
            const auto& property = *static_cast<const CNamedProperty*>(opaque_ptr);
            CInvocationResult result;
            if (writing_bool) {
                if (!property.m_setter || proxy_ptr->m_handle.isConst())
                    return raise(env_ptr, failure(InvocationError::READ_ONLY_MEMBER));
                if (count != 1)
                    return raise(env_ptr, failure(InvocationError::WRONG_ARITY));
                auto value = proxy_ptr->m_binding.read(argument_ptr);
                if (!value)
                    return raise(env_ptr, value);
                if (!value.m_value)
                    return raise(env_ptr, failure(InvocationError::ARGUMENT_CONVERSION));
                result =
                    property.m_setter->invoke(proxy_ptr->m_binding.objects(), proxy_ptr->m_handle,
                                              std::span<const BoundaryValue>(&*value.m_value, 1));
            } else {
                result = property.m_getter.invoke(proxy_ptr->m_binding.objects(),
                                                  proxy_ptr->m_handle, {});
            }
            if (!result)
                return raise(env_ptr, result);
            napi_value output_ptr{};
            if (result.m_value ? proxy_ptr->m_binding.write(*result.m_value, output_ptr)
                               : napi_get_undefined(env_ptr, &output_ptr) == napi_ok)
                return output_ptr;
            return raise(env_ptr, failure(InvocationError::RETURN_CONVERSION,
                                          ConversionError::INCOMPATIBLE));
        },
        [&]() { return raise(env_ptr, failure(InvocationError::NATIVE_EXCEPTION)); });
}

inline napi_value CBinding::cellCallback(napi_env env_ptr, napi_callback_info info_ptr,
                                         bool writing_bool) noexcept {
    return ::ilcpl::detail::invoke_guarded(
        [&]() -> napi_value {
            napi_value receiver_ptr{}, argument_ptr{};
            void* opaque_ptr{};
            std::size_t count = writing_bool ? 1 : 0;
            if (napi_get_cb_info(env_ptr, info_ptr, &count, writing_bool ? &argument_ptr : nullptr,
                                 &receiver_ptr, &opaque_ptr) != napi_ok ||
                !opaque_ptr)
                return raise(env_ptr, failure(InvocationError::INVALID_RECEIVER));
            auto* proxy_ptr = unwrapProxy(env_ptr, receiver_ptr);
            const auto& cell = *static_cast<const CCellAccess*>(opaque_ptr);
            if (!proxy_ptr || !proxy_ptr->m_handle || proxy_ptr->m_handle.type() != cell.m_type)
                return raise(env_ptr, failure(InvocationError::INVALID_RECEIVER));
            auto execution = proxy_ptr->m_binding.objects().execution();
            CInvocationResult result;
            if (writing_bool) {
                if (proxy_ptr->m_handle.isConst())
                    return raise(env_ptr, failure(InvocationError::READ_ONLY_MEMBER));
                if (count != 1)
                    return raise(env_ptr, failure(InvocationError::WRONG_ARITY));
                auto input = proxy_ptr->m_binding.read(argument_ptr);
                if (!input)
                    return raise(env_ptr, input);
                if (!input.m_value)
                    return raise(env_ptr, failure(InvocationError::ARGUMENT_CONVERSION));
                result = cell.m_pWrite(proxy_ptr->m_handle, *input.m_value);
            } else {
                result = cell.m_pRead(proxy_ptr->m_handle);
            }
            if (!result)
                return raise(env_ptr, result);
            napi_value output_ptr{};
            if (result.m_value ? proxy_ptr->m_binding.write(*result.m_value, output_ptr)
                               : napi_get_undefined(env_ptr, &output_ptr) == napi_ok)
                return output_ptr;
            return raise(env_ptr, failure(InvocationError::RETURN_CONVERSION,
                                          ConversionError::INCOMPATIBLE));
        },
        [&]() { return raise(env_ptr, failure(InvocationError::NATIVE_EXCEPTION)); });
}

inline bool CBinding::write(const BoundaryValue& input, napi_value& output) const {
    const auto env_ptr = m_pEnvironment->m_pEnv;
    output = nullptr;
    if (!env_ptr)
        return false;
    if (std::holds_alternative<CNull>(input))
        return napi_get_null(env_ptr, &output) == napi_ok;
    if (const auto* value_ptr = std::get_if<bool>(&input))
        return napi_get_boolean(env_ptr, *value_ptr, &output) == napi_ok;
    if (const auto* value_ptr = std::get_if<std::pmr::string>(&input))
        return napi_create_string_utf8(env_ptr, value_ptr->data(), value_ptr->size(), &output) ==
               napi_ok;
    if (const auto* member_ptr = std::get_if<CEnumerationValue>(&input))
        return !member_ptr->m_name.empty() &&
               napi_create_string_utf8(env_ptr, member_ptr->m_name.data(),
                                       member_ptr->m_name.size(), &output) == napi_ok;
    if (const auto* value_ptr = std::get_if<CNumber>(&input)) {
        constexpr std::int64_t SAFE = 9007199254740991LL;
        if (const auto* integer_ptr = std::get_if<std::int64_t>(&value_ptr->m_storage);
            integer_ptr && (*integer_ptr < -SAFE || *integer_ptr > SAFE))
            return napi_create_bigint_int64(env_ptr, *integer_ptr, &output) == napi_ok;
        if (const auto* integer_ptr = std::get_if<std::uint64_t>(&value_ptr->m_storage);
            integer_ptr && *integer_ptr > static_cast<std::uint64_t>(SAFE))
            return napi_create_bigint_uint64(env_ptr, *integer_ptr, &output) == napi_ok;
        const auto converted =
            convert<double>(input, {.m_bAllowLossy = false, .m_bAllowNonfinite = true});
        return converted && napi_create_double(env_ptr, *converted.m_value, &output) == napi_ok;
    }
    if (const auto* handle_ptr = std::get_if<CObjectHandle>(&input))
        return writeObject(*handle_ptr, output);
    if (const auto* value_ptr = std::get_if<CCallableHandle>(&input); value_ptr && *value_ptr) {
        auto data_ptr = std::make_unique<CCallback>(CCallback{*this, *value_ptr});
        if (napi_create_function(env_ptr, nullptr, 0, &CBinding::callback, data_ptr.get(),
                                 &output) != napi_ok ||
            napi_type_tag_object(env_ptr, output, &CALLABLE_TAG) != napi_ok ||
            napi_wrap(
                env_ptr, output, data_ptr.get(),
                [](napi_env, void* pointer_ptr, void*) {
                    delete static_cast<CCallback*>(pointer_ptr);
                },
                nullptr, nullptr) != napi_ok) {
            output = nullptr;
            return false;
        }
        (void)data_ptr.release();
        return true;
    }
    return false;
}

inline bool CBinding::exposeSharedState(std::shared_ptr<CSharedState> state_ptr,
                                        napi_value& output) const {
    output = nullptr;
    const auto env_ptr = m_pEnvironment->m_pEnv;
    if (!env_ptr || !state_ptr)
        return false;
    napi_value object_ptr{};
    if (napi_create_object(env_ptr, &object_ptr) != napi_ok)
        return false;
    enum class Operation { GET, SET, ERASE, TAKE };
    constexpr std::pair<const char*, Operation> OPERATIONS[] = {{"get", Operation::GET},
                                                                {"set", Operation::SET},
                                                                {"erase", Operation::ERASE},
                                                                {"take", Operation::TAKE}};
    for (const auto& [name, operation] : OPERATIONS) {
        auto callable = make_callable(
            [state_ptr, operation](std::span<const BoundaryValue> args,
                                   std::pmr::memory_resource* resource_ptr) -> CInvocationResult {
                if (args.size() != (operation == Operation::SET ? 2u : 1u))
                    return failure(InvocationError::WRONG_ARITY);
                const auto* key_ptr = std::get_if<std::pmr::string>(&args[0]);
                if (!key_ptr || key_ptr->empty())
                    return {
                        {}, InvocationError::ARGUMENT_CONVERSION, 0, ConversionError::INCOMPATIBLE};
                if (operation == Operation::SET) {
                    if (!state_ptr->set(*key_ptr, args[1]))
                        return {{},
                                InvocationError::ARGUMENT_CONVERSION,
                                1,
                                ConversionError::INCOMPATIBLE};
                    return success(true);
                }
                if (operation == Operation::ERASE)
                    return success(state_ptr->erase(*key_ptr));
                auto value = operation == Operation::GET ? state_ptr->get(*key_ptr, resource_ptr)
                                                         : state_ptr->take(*key_ptr);
                return {std::move(value), InvocationError::NONE, {}, ConversionError::NONE};
            });
        napi_value function_ptr{};
        napi_property_descriptor property{};
        property.utf8name = name;
        property.attributes = napi_enumerable;
        if (!write(BoundaryValue{std::move(callable)}, function_ptr))
            return false;
        property.value = function_ptr;
        if (napi_define_properties(env_ptr, object_ptr, 1, &property) != napi_ok)
            return false;
    }
    output = object_ptr;
    return true;
}

inline bool CBinding::exposeNumericCast(napi_value& function) const {
    function = nullptr;
    const auto env_ptr = m_pEnvironment->m_pEnv;
    if (!env_ptr)
        return false;
    auto data_ptr = std::make_unique<CBinding>(*this);
    napi_value created_ptr{};
    if (napi_create_function(env_ptr, nullptr, 0, &CBinding::numericCastCallback, data_ptr.get(),
                             &created_ptr) != napi_ok ||
        napi_wrap(
            env_ptr, created_ptr, data_ptr.get(),
            [](napi_env, void* pointer_ptr, void*) { delete static_cast<CBinding*>(pointer_ptr); },
            nullptr, nullptr) != napi_ok)
        return false;
    (void)data_ptr.release();
    function = created_ptr;
    return true;
}

inline napi_value CBinding::numericCastCallback(napi_env env_ptr,
                                                napi_callback_info info_ptr) noexcept {
    return ::ilcpl::detail::invoke_guarded(
        [&]() -> napi_value {
            void* opaque_ptr{};
            std::size_t count{};
            if (napi_get_cb_info(env_ptr, info_ptr, &count, nullptr, nullptr, &opaque_ptr) !=
                    napi_ok ||
                !opaque_ptr)
                return raise(env_ptr, failure(InvocationError::INVALID_CALLABLE));
            if (count != 2)
                return raise(env_ptr, failure(InvocationError::WRONG_ARITY));
            napi_value arguments[2]{};
            if (napi_get_cb_info(env_ptr, info_ptr, &count, arguments, nullptr, nullptr) != napi_ok)
                return raise(env_ptr, failure(InvocationError::NATIVE_EXCEPTION));
            const auto& binding = *static_cast<CBinding*>(opaque_ptr);
            auto execution = binding.objects().execution();
            const auto name = binding.read(arguments[0]);
            const auto input = binding.read(arguments[1]);
            if (!name)
                return raise(env_ptr, name);
            if (!input)
                return raise(env_ptr, input);
            const auto* text_ptr =
                name.m_value ? std::get_if<std::pmr::string>(&*name.m_value) : nullptr;
            if (!text_ptr || !input.m_value)
                return raise(env_ptr, failure(InvocationError::ARGUMENT_CONVERSION,
                                              ConversionError::INCOMPATIBLE));
            const auto normalized =
                ilcpl::detail::normalize_type_name(*text_ptr, std::pmr::get_default_resource());
            for (const auto& entry : ilcpl::detail::FUNDAMENTAL_NAMES) {
                if (entry.m_name != normalized)
                    continue;
                const auto converted = cast_native(entry.m_id, *input.m_value);
                if (!converted)
                    return raise(env_ptr,
                                 failure(InvocationError::ARGUMENT_CONVERSION, converted.m_error));
                const auto* number_ptr = std::get_if<CNumber>(&*converted.m_value);
                if (!number_ptr)
                    break;
                auto retained_ptr = std::make_unique<CNumber>(*number_ptr);
                napi_value result_ptr{};
                if (napi_create_object(env_ptr, &result_ptr) != napi_ok ||
                    napi_type_tag_object(env_ptr, result_ptr, &TYPED_NUMBER_TAG) != napi_ok ||
                    napi_wrap(
                        env_ptr, result_ptr, retained_ptr.get(),
                        [](napi_env, void* pointer_ptr, void*) {
                            delete static_cast<CNumber*>(pointer_ptr);
                        },
                        nullptr, nullptr) != napi_ok)
                    return raise(env_ptr, failure(InvocationError::NATIVE_EXCEPTION));
                (void)retained_ptr.release();
                return result_ptr;
            }
            return raise(env_ptr, failure(InvocationError::ARGUMENT_CONVERSION,
                                          ConversionError::INCOMPATIBLE));
        },
        [&]() { return raise(env_ptr, failure(InvocationError::NATIVE_EXCEPTION)); });
}

inline napi_value CBinding::callback(napi_env env_ptr, napi_callback_info info_ptr) noexcept {
    return ::ilcpl::detail::invoke_guarded(
        [&]() -> napi_value {
            void* opaque_ptr{};
            std::size_t count{};
            if (napi_get_cb_info(env_ptr, info_ptr, &count, nullptr, nullptr, &opaque_ptr) !=
                    napi_ok ||
                !opaque_ptr)
                return raise(env_ptr, failure(InvocationError::INVALID_CALLABLE));
            auto& data = *static_cast<CCallback*>(opaque_ptr);
            auto execution = data.m_binding.objects().execution();
            std::vector<napi_value> arguments(count);
            if (count && napi_get_cb_info(env_ptr, info_ptr, &count, arguments.data(), nullptr,
                                          nullptr) != napi_ok)
                return raise(env_ptr, failure(InvocationError::NATIVE_EXCEPTION));
            std::pmr::vector<BoundaryValue> values;
            values.reserve(count);
            for (std::size_t i = 0; i < count; ++i) {
                auto converted = data.m_binding.read(arguments[i]);
                if (!converted)
                    return raise(env_ptr, converted);
                if (!converted.m_value)
                    return raise(env_ptr, failure(InvocationError::ARGUMENT_CONVERSION,
                                                  ConversionError::INCOMPATIBLE));
                values.push_back(std::move(*converted.m_value));
            }
            const auto result = invoke_callable(data.m_callable, values);
            if (!result)
                return raise(env_ptr, result);
            napi_value output_ptr{};
            if (result.m_value ? data.m_binding.write(*result.m_value, output_ptr)
                               : napi_get_undefined(env_ptr, &output_ptr) == napi_ok)
                return output_ptr;
            return raise(env_ptr, failure(InvocationError::RETURN_CONVERSION,
                                          ConversionError::INCOMPATIBLE));
        },
        [&]() { return raise(env_ptr, failure(InvocationError::NATIVE_EXCEPTION)); });
}

} // namespace ilcpl::node
