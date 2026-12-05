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
        bool m_readonly;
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
                    const auto* pValue = handle.template get<const T>();
                    if (!pValue)
                        return failure(InvocationError::INVALID_RECEIVER);
                    return function_detail::return_value(*pValue, std::pmr::get_default_resource());
                },
                [](const CObjectHandle& handle, const BoundaryValue& input) -> CInvocationResult {
                    auto* pValue = handle.template get<T>();
                    if (!pValue)
                        return failure(InvocationError::READ_ONLY_MEMBER);
                    const auto converted = convert<T>(input);
                    if (!converted)
                        return failure(InvocationError::ARGUMENT_CONVERSION, converted.m_error);
                    *pValue = *converted.m_value;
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
        explicit CScope(napi_env pE) : m_pEnv(pE) {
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
    create(napi_env pEnv, std::shared_ptr<CObjectRegistry> pObjects = {}) {
        if (!pEnv)
            return {};
        if (!pObjects)
            pObjects = std::make_shared<CObjectRegistry>();
        auto pEnvironment =
            std::make_shared<CEnvironment>(CEnvironment{pEnv, std::move(pObjects), {}, {}});
        auto pCleanup = std::make_unique<std::shared_ptr<CEnvironment>>(pEnvironment);
        if (napi_add_env_cleanup_hook(
                pEnv,
                [](void* pData) {
                    std::unique_ptr<std::shared_ptr<CEnvironment>> pOwned(
                        static_cast<std::shared_ptr<CEnvironment>*>(pData));
                    (*pOwned)->m_pEnv = nullptr;
                },
                pCleanup.get()) != napi_ok)
            return {};
        (void)pCleanup.release();
        return CBinding(std::move(pEnvironment));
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
        auto factory = make_callable([binding = *this](std::span<const BoundaryValue> args,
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
    bool exposeSharedState(std::shared_ptr<CSharedState> pState, napi_value& output) const;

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
                                                        std::pmr::memory_resource* pResource) {
                return descriptor.construct(binding.objects(), args, {}, pResource);
            });
        if (write(BoundaryValue{std::move(callable)}, constructor))
            return true;
        m_pEnvironment->m_classes.pop_back();
        return false;
    }

    [[nodiscard]] CInvocationResult
    read(napi_value pInput,
         std::pmr::memory_resource* pResource = std::pmr::get_default_resource()) const {
        const auto pEnv = m_pEnvironment->m_pEnv;
        if (!pEnv || !pInput)
            return failure(InvocationError::INVALID_CALLABLE);
        napi_valuetype type{};
        if (napi_typeof(pEnv, pInput, &type) != napi_ok)
            return apiFailure(pResource);
        switch (type) {
        case napi_undefined:
            return {}; // void result, not an explicit supplied argument
        case napi_null:
            return success(CNull{});
        case napi_boolean: {
            bool value{};
            if (napi_get_value_bool(pEnv, pInput, &value) != napi_ok)
                return apiFailure(pResource);
            return success(value);
        }
        case napi_number: {
            double value{};
            if (napi_get_value_double(pEnv, pInput, &value) != napi_ok)
                return apiFailure(pResource);
            return success(CNumber{static_cast<long double>(value), {}});
        }
        case napi_bigint: {
            std::int64_t signed_value{};
            bool exact{};
            if (napi_get_value_bigint_int64(pEnv, pInput, &signed_value, &exact) != napi_ok)
                return apiFailure(pResource);
            const CNumericPreference preference{NumericCategory::INTEGER, {}, {}};
            if (exact)
                return success(CNumber{signed_value, preference});
            std::uint64_t unsigned_value{};
            if (napi_get_value_bigint_uint64(pEnv, pInput, &unsigned_value, &exact) != napi_ok)
                return apiFailure(pResource);
            if (exact)
                return success(CNumber{unsigned_value, preference});
            return failure(InvocationError::ARGUMENT_CONVERSION, ConversionError::OUT_OF_RANGE);
        }
        case napi_string: {
            auto text = readString(pInput, pResource);
            if (!text)
                return apiFailure(pResource);
            return success(std::move(*text));
        }
        case napi_object:
            return readObject(pInput);
        case napi_function: {
            if (auto wrapped = readWrappedCallable(pInput))
                return success(std::move(wrapped));
            auto callable = capture(pInput, pResource);
            if (!callable)
                return apiFailure(pResource);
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
    capture(napi_value pFunction,
            std::pmr::memory_resource* pResource = std::pmr::get_default_resource()) const {
        const auto pEnv = m_pEnvironment->m_pEnv;
        napi_valuetype type{};
        if (!pEnv || !pFunction || napi_typeof(pEnv, pFunction, &type) != napi_ok ||
            type != napi_function)
            return {};
        auto pRoot = std::allocate_shared<CRoot>(std::pmr::polymorphic_allocator<CRoot>(pResource));
        pRoot->m_pEnvironment = m_pEnvironment;
        if (napi_create_reference(pEnv, pFunction, 1, &pRoot->m_pReference) != napi_ok)
            return {};
        return make_callable(
            [binding = *this, pRoot](std::span<const BoundaryValue> args,
                                    std::pmr::memory_resource* pResultResource) {
                return binding.call(*pRoot, args, pResultResource);
            },
            pResource);
    }

    /// Retain a receiver, not its current function. Resolve its named property
    /// on every call and invoke it with that receiver as JavaScript `this`.
    /// Missing or non-callable properties fail at invocation time.
    [[nodiscard]] CCallableHandle
    captureNamed(napi_value pReceiver, std::string_view name,
                  std::pmr::memory_resource* pResource = std::pmr::get_default_resource()) const {
        const auto pEnv = m_pEnvironment->m_pEnv;
        napi_valuetype type{};
        if (!pEnv || !pReceiver || name.empty() || napi_typeof(pEnv, pReceiver, &type) != napi_ok ||
            (type != napi_object && type != napi_function))
            return {};
        auto pRoot = std::allocate_shared<CRoot>(std::pmr::polymorphic_allocator<CRoot>(pResource));
        pRoot->m_pEnvironment = m_pEnvironment;
        if (napi_create_reference(pEnv, pReceiver, 1, &pRoot->m_pReference) != napi_ok)
            return {};
        return make_callable(
            [binding = *this, pRoot, name = std::pmr::string(name, pResource)](
                std::span<const BoundaryValue> args, std::pmr::memory_resource* pResultResource) {
                return binding.call(*pRoot, args, pResultResource, std::string_view(name));
            },
            pResource);
    }

private:
    explicit CBinding(std::shared_ptr<CEnvironment> pEnvironment)
        : m_pEnvironment(std::move(pEnvironment)) {}
    static CInvocationResult success(BoundaryValue value) {
        return {std::move(value), InvocationError::NONE, {}, ConversionError::NONE};
    }
    static CInvocationResult failure(InvocationError error,
                                    ConversionError conversion = ConversionError::NONE) {
        return {{}, error, {}, conversion};
    }
    [[nodiscard]] std::optional<std::pmr::string>
    readString(napi_value pInput, std::pmr::memory_resource* pResource) const {
        const auto pEnv = m_pEnvironment->m_pEnv;
        std::size_t length{};
        if (napi_get_value_string_utf8(pEnv, pInput, nullptr, 0, &length) != napi_ok ||
            length == std::numeric_limits<std::size_t>::max())
            return {};
        std::pmr::string text(length + 1, '\0', pResource);
        std::size_t written{};
        if (napi_get_value_string_utf8(pEnv, pInput, text.data(), text.size(), &written) != napi_ok)
            return {};
        text.resize(written);
        return text;
    }
    /// Consume a pending engine exception rather than letting it leak into a
    /// subsequent native invocation. Secondary stringify errors are cleared.
    [[nodiscard]] CInvocationResult apiFailure(std::pmr::memory_resource* pResource) const {
        const auto pEnv = m_pEnvironment->m_pEnv;
        if (!pEnv)
            return failure(InvocationError::INVALID_CALLABLE);
        bool pending{};
        if (napi_is_exception_pending(pEnv, &pending) != napi_ok || !pending)
            return failure(InvocationError::NATIVE_EXCEPTION);
        auto result = failure(InvocationError::SCRIPT_EXCEPTION);
        napi_value pError{}, pText{};
        if (napi_get_and_clear_last_exception(pEnv, &pError) == napi_ok &&
            napi_coerce_to_string(pEnv, pError, &pText) == napi_ok)
            result.m_message = readString(pText, pResource);
        if (napi_is_exception_pending(pEnv, &pending) == napi_ok && pending)
            napi_get_and_clear_last_exception(pEnv, &pError);
        return result;
    }
    [[nodiscard]] CInvocationResult call(const CRoot& root, std::span<const BoundaryValue> args,
                                        std::pmr::memory_resource* pResource,
                                        std::optional<std::string_view> name = {}) const {
        const auto pEnv = m_pEnvironment->m_pEnv;
        if (!pEnv)
            return failure(InvocationError::INVALID_CALLABLE);
        auto execution = objects().execution();
        CScope scope(pEnv);
        if (!scope.m_pScope)
            return apiFailure(pResource);
        napi_value pFunction{}, pReceiver{}, pResult{};
        napi_value pRetained{};
        if (napi_get_reference_value(pEnv, root.m_pReference, &pRetained) != napi_ok || !pRetained)
            return apiFailure(pResource);
        if (name) {
            pReceiver = pRetained;
            napi_value pKey{};
            if (napi_create_string_utf8(pEnv, name->data(), name->size(), &pKey) != napi_ok ||
                napi_get_property(pEnv, pReceiver, pKey, &pFunction) != napi_ok)
                return apiFailure(pResource);
            napi_valuetype type{};
            if (napi_typeof(pEnv, pFunction, &type) != napi_ok)
                return apiFailure(pResource);
            if (type != napi_function)
                return failure(InvocationError::INVALID_CALLABLE);
        } else {
            pFunction = pRetained;
            if (napi_get_undefined(pEnv, &pReceiver) != napi_ok)
                return apiFailure(pResource);
        }
        std::pmr::vector<napi_value> values(args.size(), nullptr, pResource);
        for (std::size_t i = 0; i < args.size(); ++i) {
            if (!write(args[i], values[i])) {
                auto error = apiFailure(pResource);
                if (error.m_error == InvocationError::NATIVE_EXCEPTION)
                    error = failure(InvocationError::ARGUMENT_CONVERSION,
                                    ConversionError::INCOMPATIBLE);
                error.m_argumentIndex = i;
                return error;
            }
        }
        if (napi_call_function(pEnv, pReceiver, pFunction, values.size(), values.data(), &pResult) !=
            napi_ok)
            return apiFailure(pResource);
        return read(pResult, pResource);
    }
    static napi_value raise(napi_env pEnv, const CInvocationResult& error) noexcept {
        bool pending{};
        if (napi_is_exception_pending(pEnv, &pending) == napi_ok && pending)
            return nullptr;
        const char* pMessage =
            error.m_message ? error.m_message->c_str() : invocation_error_message(error.m_error);
        if (script_error_category(error.m_error) == ScriptErrorCategory::TYPE_ERROR)
            napi_throw_type_error(pEnv, "ILCPL_TYPE_ERROR", pMessage);
        else
            napi_throw_error(pEnv, "ILCPL_INVOCATION_ERROR", pMessage);
        return nullptr;
    }
    [[nodiscard]] CInvocationResult readObject(napi_value pInput) const;
    [[nodiscard]] CCallableHandle readWrappedCallable(napi_value pInput) const;
    [[nodiscard]] bool writeObject(const CObjectHandle& handle, napi_value& output) const;
    static CProxy* unwrapProxy(napi_env pEnv, napi_value pInput) noexcept;
    static napi_value propertyCallback(napi_env pEnv, napi_callback_info pInfo,
                                        bool writing) noexcept;
    static napi_value getProperty(napi_env pEnv, napi_callback_info pInfo) noexcept {
        return propertyCallback(pEnv, pInfo, false);
    }
    static napi_value setProperty(napi_env pEnv, napi_callback_info pInfo) noexcept {
        return propertyCallback(pEnv, pInfo, true);
    }
    static napi_value cellCallback(napi_env pEnv, napi_callback_info pInfo, bool writing) noexcept;
    static napi_value getCell(napi_env pEnv, napi_callback_info pInfo) noexcept {
        return cellCallback(pEnv, pInfo, false);
    }
    static napi_value setCell(napi_env pEnv, napi_callback_info pInfo) noexcept {
        return cellCallback(pEnv, pInfo, true);
    }
    static napi_value callback(napi_env pEnv, napi_callback_info pInfo) noexcept;
    static napi_value numericCastCallback(napi_env pEnv, napi_callback_info pInfo) noexcept;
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

inline CBinding::CProxy* CBinding::unwrapProxy(napi_env pEnv, napi_value pInput) noexcept {
    bool tagged{};
    void* pPointer{};
    if (napi_check_object_type_tag(pEnv, pInput, &OBJECT_TAG, &tagged) != napi_ok || !tagged ||
        napi_unwrap(pEnv, pInput, &pPointer) != napi_ok)
        return nullptr;
    return static_cast<CProxy*>(pPointer);
}

inline CInvocationResult CBinding::readObject(napi_value pInput) const {
    bool tagged{};
    void* pData{};
    const auto pEnv = m_pEnvironment->m_pEnv;
    if (napi_check_object_type_tag(pEnv, pInput, &TYPED_NUMBER_TAG, &tagged) == napi_ok && tagged &&
        napi_unwrap(pEnv, pInput, &pData) == napi_ok && pData)
        return success(*static_cast<const CNumber*>(pData));
    if (const auto* pProxy = unwrapProxy(m_pEnvironment->m_pEnv, pInput); pProxy && pProxy->m_handle)
        return success(pProxy->m_handle);
    return failure(InvocationError::ARGUMENT_CONVERSION, ConversionError::INCOMPATIBLE);
}

inline CCallableHandle CBinding::readWrappedCallable(napi_value pInput) const {
    bool tagged{};
    void* pPointer{};
    if (napi_check_object_type_tag(m_pEnvironment->m_pEnv, pInput, &CALLABLE_TAG, &tagged) != napi_ok ||
        !tagged || napi_unwrap(m_pEnvironment->m_pEnv, pInput, &pPointer) != napi_ok || !pPointer)
        return {};
    return static_cast<CCallback*>(pPointer)->m_callable;
}

inline bool CBinding::writeObject(const CObjectHandle& handle, napi_value& output) const {
    const auto pEnv = m_pEnvironment->m_pEnv;
    if (!pEnv || !handle)
        return false;
    // Weak references preserve JavaScript identity while a proxy is reachable
    // without extending its lifetime. Mutable and read-only views are distinct.
    auto& cache = m_pEnvironment->m_proxies;
    for (auto it = cache.begin(); it != cache.end();) {
        napi_value pExisting{};
        if (napi_get_reference_value(pEnv, it->m_pWeak, &pExisting) != napi_ok)
            return false;
        if (!pExisting) {
            if (napi_delete_reference(pEnv, it->m_pWeak) != napi_ok)
                return false;
            it = cache.erase(it);
            continue;
        }
        if (it->m_id == handle.id() && it->m_readonly == handle.isConst()) {
            output = pExisting;
            return true;
        }
        ++it;
    }
    napi_value pProxy{};
    if (napi_create_object(pEnv, &pProxy) != napi_ok ||
        napi_type_tag_object(pEnv, pProxy, &OBJECT_TAG) != napi_ok)
        return false;
    auto pData = std::make_unique<CProxy>(CProxy{*this, handle});
    if (napi_wrap(
            pEnv, pProxy, pData.get(),
            [](napi_env, void* pPointer, void*) { delete static_cast<CProxy*>(pPointer); }, nullptr,
            nullptr) != napi_ok)
        return false;
    (void)pData.release();
    std::optional<CClass> descriptor;
    for (const auto& candidate : m_pEnvironment->m_classes)
        if (handle.type() == candidate.type().id()) {
            descriptor = candidate;
            break;
        }
    if (descriptor) {
        const auto define_value = [&](std::string_view name, napi_value pValue) {
            napi_property_descriptor property{};
            property.value = pValue;
            property.attributes = napi_enumerable;
            return napi_create_string_utf8(pEnv, name.data(), name.size(), &property.name) ==
                       napi_ok &&
                   napi_define_properties(pEnv, pProxy, 1, &property) == napi_ok;
        };
        napi_value pName{};
        if (napi_create_string_utf8(pEnv, descriptor->name().data(), descriptor->name().size(),
                                    &pName) != napi_ok ||
            !define_value("class", pName))
            return false;
        for (const auto& method : descriptor->methods()) {
            auto callable = make_callable(
                [binding = *this, class_info = *descriptor, handle, member = method.m_name](
                    std::span<const BoundaryValue> args, std::pmr::memory_resource* pResource) {
                    return class_info.invoke(binding.objects(), handle, member, args, {}, pResource);
                });
            napi_value pMember{};
            if (!write(BoundaryValue{std::move(callable)}, pMember) ||
                !define_value(method.m_name, pMember))
                return false;
        }
        for (const auto& member : descriptor->properties()) {
            napi_property_descriptor property{};
            property.getter = &CBinding::getProperty;
            property.setter =
                member.m_setter && !handle.isConst() ? &CBinding::setProperty : nullptr;
            property.data = const_cast<CNamedProperty*>(&member);
            property.attributes = napi_enumerable;
            if (napi_create_string_utf8(pEnv, member.m_name.data(), member.m_name.size(),
                                        &property.name) != napi_ok ||
                napi_define_properties(pEnv, pProxy, 1, &property) != napi_ok)
                return false;
        }
    } else if (const auto* pCell = findCell<bool, char, signed char, unsigned char, wchar_t,
                                           char8_t, char16_t, char32_t, short, unsigned short,
                                           int, unsigned int, long, unsigned long, long long,
                                           unsigned long long, float, double, long double>(
                   handle.type())) {
        napi_property_descriptor property{};
        property.utf8name = "value";
        property.getter = &CBinding::getCell;
        property.setter = handle.isConst() ? nullptr : &CBinding::setCell;
        property.data = const_cast<CCellAccess*>(pCell);
        property.attributes = napi_enumerable;
        if (napi_define_properties(pEnv, pProxy, 1, &property) != napi_ok)
            return false;
    }
    // Reserve before creating the weak reference, so a vector allocation failure
    // cannot lose a successfully created reference.
    cache.reserve(cache.size() + 1);
    napi_ref pWeak{};
    if (napi_create_reference(pEnv, pProxy, 0, &pWeak) != napi_ok)
        return false;
    cache.push_back({handle.id(), handle.isConst(), pWeak});
    output = pProxy;
    return true;
}

inline napi_value CBinding::propertyCallback(napi_env pEnv, napi_callback_info pInfo,
                                             bool writing) noexcept {
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    try {
#endif
        napi_value pReceiver{}, pArgument{};
        void* pOpaque{};
        std::size_t count = writing ? 1 : 0;
        if (napi_get_cb_info(pEnv, pInfo, &count, writing ? &pArgument : nullptr, &pReceiver,
                             &pOpaque) != napi_ok ||
            !pOpaque)
            return raise(pEnv, failure(InvocationError::INVALID_RECEIVER));
        auto* pProxy = unwrapProxy(pEnv, pReceiver);
        if (!pProxy || !pProxy->m_handle)
            return raise(pEnv, failure(InvocationError::INVALID_RECEIVER));
        auto execution = pProxy->m_binding.objects().execution();
        const auto& property = *static_cast<const CNamedProperty*>(pOpaque);
        CInvocationResult result;
        if (writing) {
            if (!property.m_setter || pProxy->m_handle.isConst())
                return raise(pEnv, failure(InvocationError::READ_ONLY_MEMBER));
            if (count != 1)
                return raise(pEnv, failure(InvocationError::WRONG_ARITY));
            auto value = pProxy->m_binding.read(pArgument);
            if (!value)
                return raise(pEnv, value);
            if (!value.m_value)
                return raise(pEnv, failure(InvocationError::ARGUMENT_CONVERSION));
            result = property.m_setter->invoke(pProxy->m_binding.objects(), pProxy->m_handle,
                                             std::span<const BoundaryValue>(&*value.m_value, 1));
        } else {
            result = property.m_getter.invoke(pProxy->m_binding.objects(), pProxy->m_handle, {});
        }
        if (!result)
            return raise(pEnv, result);
        napi_value pOutput{};
        if (result.m_value ? pProxy->m_binding.write(*result.m_value, pOutput)
                         : napi_get_undefined(pEnv, &pOutput) == napi_ok)
            return pOutput;
        return raise(pEnv,
                     failure(InvocationError::RETURN_CONVERSION, ConversionError::INCOMPATIBLE));
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    } catch (...) {
        return raise(pEnv, failure(InvocationError::NATIVE_EXCEPTION));
    }
#endif
}

inline napi_value CBinding::cellCallback(napi_env pEnv, napi_callback_info pInfo,
                                         bool writing) noexcept {
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    try {
#endif
        napi_value pReceiver{}, pArgument{};
        void* pOpaque{};
        std::size_t count = writing ? 1 : 0;
        if (napi_get_cb_info(pEnv, pInfo, &count, writing ? &pArgument : nullptr, &pReceiver,
                             &pOpaque) != napi_ok || !pOpaque)
            return raise(pEnv, failure(InvocationError::INVALID_RECEIVER));
        auto* pProxy = unwrapProxy(pEnv, pReceiver);
        const auto& cell = *static_cast<const CCellAccess*>(pOpaque);
        if (!pProxy || !pProxy->m_handle || pProxy->m_handle.type() != cell.m_type)
            return raise(pEnv, failure(InvocationError::INVALID_RECEIVER));
        auto execution = pProxy->m_binding.objects().execution();
        CInvocationResult result;
        if (writing) {
            if (pProxy->m_handle.isConst())
                return raise(pEnv, failure(InvocationError::READ_ONLY_MEMBER));
            if (count != 1)
                return raise(pEnv, failure(InvocationError::WRONG_ARITY));
            auto input = pProxy->m_binding.read(pArgument);
            if (!input)
                return raise(pEnv, input);
            if (!input.m_value)
                return raise(pEnv, failure(InvocationError::ARGUMENT_CONVERSION));
            result = cell.m_pWrite(pProxy->m_handle, *input.m_value);
        } else {
            result = cell.m_pRead(pProxy->m_handle);
        }
        if (!result)
            return raise(pEnv, result);
        napi_value pOutput{};
        if (result.m_value ? pProxy->m_binding.write(*result.m_value, pOutput)
                         : napi_get_undefined(pEnv, &pOutput) == napi_ok)
            return pOutput;
        return raise(pEnv, failure(InvocationError::RETURN_CONVERSION, ConversionError::INCOMPATIBLE));
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    } catch (...) {
        return raise(pEnv, failure(InvocationError::NATIVE_EXCEPTION));
    }
#endif
}

inline bool CBinding::write(const BoundaryValue& input, napi_value& output) const {
    const auto pEnv = m_pEnvironment->m_pEnv;
    output = nullptr;
    if (!pEnv)
        return false;
    if (std::holds_alternative<CNull>(input))
        return napi_get_null(pEnv, &output) == napi_ok;
    if (const auto* pValue = std::get_if<bool>(&input))
        return napi_get_boolean(pEnv, *pValue, &output) == napi_ok;
    if (const auto* pValue = std::get_if<std::pmr::string>(&input))
        return napi_create_string_utf8(pEnv, pValue->data(), pValue->size(), &output) == napi_ok;
    if (const auto* pMember = std::get_if<CEnumerationValue>(&input))
        return !pMember->m_name.empty() &&
               napi_create_string_utf8(pEnv, pMember->m_name.data(), pMember->m_name.size(), &output) ==
                   napi_ok;
    if (const auto* pValue = std::get_if<CNumber>(&input)) {
        constexpr std::int64_t SAFE = 9007199254740991LL;
        if (const auto* pInteger = std::get_if<std::int64_t>(&pValue->m_storage);
            pInteger && (*pInteger < -SAFE || *pInteger > SAFE))
            return napi_create_bigint_int64(pEnv, *pInteger, &output) == napi_ok;
        if (const auto* pInteger = std::get_if<std::uint64_t>(&pValue->m_storage);
            pInteger && *pInteger > static_cast<std::uint64_t>(SAFE))
            return napi_create_bigint_uint64(pEnv, *pInteger, &output) == napi_ok;
        const auto converted =
            convert<double>(input, {.m_allowLossy = false, .m_allowNonfinite = true});
        return converted && napi_create_double(pEnv, *converted.m_value, &output) == napi_ok;
    }
    if (const auto* pHandle = std::get_if<CObjectHandle>(&input))
        return writeObject(*pHandle, output);
    if (const auto* pValue = std::get_if<CCallableHandle>(&input); pValue && *pValue) {
        auto pData = std::make_unique<CCallback>(CCallback{*this, *pValue});
        if (napi_create_function(pEnv, nullptr, 0, &CBinding::callback, pData.get(), &output) !=
                napi_ok ||
            napi_type_tag_object(pEnv, output, &CALLABLE_TAG) != napi_ok ||
            napi_wrap(
                pEnv, output, pData.get(),
                [](napi_env, void* pPointer, void*) { delete static_cast<CCallback*>(pPointer); },
                nullptr, nullptr) != napi_ok) {
            output = nullptr;
            return false;
        }
        (void)pData.release();
        return true;
    }
    return false;
}

inline bool CBinding::exposeSharedState(std::shared_ptr<CSharedState> pState,
                                         napi_value& output) const {
    output = nullptr;
    const auto pEnv = m_pEnvironment->m_pEnv;
    if (!pEnv || !pState)
        return false;
    napi_value pObject{};
    if (napi_create_object(pEnv, &pObject) != napi_ok)
        return false;
    enum class Operation { GET, SET, ERASE, TAKE };
    constexpr std::pair<const char*, Operation> operations[] = {{"get", Operation::GET},
                                                                {"set", Operation::SET},
                                                                {"erase", Operation::ERASE},
                                                                {"take", Operation::TAKE}};
    for (const auto& [name, operation] : operations) {
        auto callable = make_callable([pState, operation](
                                          std::span<const BoundaryValue> args,
                                          std::pmr::memory_resource* pResource) -> CInvocationResult {
            if (args.size() != (operation == Operation::SET ? 2u : 1u))
                return failure(InvocationError::WRONG_ARITY);
            const auto* pKey = std::get_if<std::pmr::string>(&args[0]);
            if (!pKey || pKey->empty())
                return {{}, InvocationError::ARGUMENT_CONVERSION, 0, ConversionError::INCOMPATIBLE};
            if (operation == Operation::SET) {
                if (!pState->set(*pKey, args[1]))
                    return {
                        {}, InvocationError::ARGUMENT_CONVERSION, 1, ConversionError::INCOMPATIBLE};
                return success(true);
            }
            if (operation == Operation::ERASE)
                return success(pState->erase(*pKey));
            auto value =
                operation == Operation::GET ? pState->get(*pKey, pResource) : pState->take(*pKey);
            return {std::move(value), InvocationError::NONE, {}, ConversionError::NONE};
        });
        napi_value pFunction{};
        napi_property_descriptor property{};
        property.utf8name = name;
        property.attributes = napi_enumerable;
        if (!write(BoundaryValue{std::move(callable)}, pFunction))
            return false;
        property.value = pFunction;
        if (napi_define_properties(pEnv, pObject, 1, &property) != napi_ok)
            return false;
    }
    output = pObject;
    return true;
}

inline bool CBinding::exposeNumericCast(napi_value& function) const {
    function = nullptr;
    const auto pEnv = m_pEnvironment->m_pEnv;
    if (!pEnv)
        return false;
    auto pData = std::make_unique<CBinding>(*this);
    napi_value pCreated{};
    if (napi_create_function(pEnv, nullptr, 0, &CBinding::numericCastCallback, pData.get(),
                             &pCreated) != napi_ok ||
        napi_wrap(
            pEnv, pCreated, pData.get(),
            [](napi_env, void* pPointer, void*) { delete static_cast<CBinding*>(pPointer); }, nullptr,
            nullptr) != napi_ok)
        return false;
    (void)pData.release();
    function = pCreated;
    return true;
}

inline napi_value CBinding::numericCastCallback(napi_env pEnv, napi_callback_info pInfo) noexcept {
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    try {
#endif
        void* pOpaque{};
        std::size_t count{};
        if (napi_get_cb_info(pEnv, pInfo, &count, nullptr, nullptr, &pOpaque) != napi_ok || !pOpaque)
            return raise(pEnv, failure(InvocationError::INVALID_CALLABLE));
        if (count != 2)
            return raise(pEnv, failure(InvocationError::WRONG_ARITY));
        napi_value arguments[2]{};
        if (napi_get_cb_info(pEnv, pInfo, &count, arguments, nullptr, nullptr) != napi_ok)
            return raise(pEnv, failure(InvocationError::NATIVE_EXCEPTION));
        const auto& binding = *static_cast<CBinding*>(pOpaque);
        auto execution = binding.objects().execution();
        const auto name = binding.read(arguments[0]);
        const auto input = binding.read(arguments[1]);
        if (!name)
            return raise(pEnv, name);
        if (!input)
            return raise(pEnv, input);
        const auto* pText = name.m_value ? std::get_if<std::pmr::string>(&*name.m_value) : nullptr;
        if (!pText || !input.m_value)
            return raise(
                pEnv, failure(InvocationError::ARGUMENT_CONVERSION, ConversionError::INCOMPATIBLE));
        const auto normalized =
            ilcpl::detail::normalize_type_name(*pText, std::pmr::get_default_resource());
        for (const auto& entry : ilcpl::detail::FUNDAMENTAL_NAMES) {
            if (entry.m_name != normalized)
                continue;
            const auto converted = cast_native(entry.m_id, *input.m_value);
            if (!converted)
                return raise(pEnv, failure(InvocationError::ARGUMENT_CONVERSION, converted.m_error));
            const auto* pNumber = std::get_if<CNumber>(&*converted.m_value);
            if (!pNumber)
                break;
            auto pRetained = std::make_unique<CNumber>(*pNumber);
            napi_value pResult{};
            if (napi_create_object(pEnv, &pResult) != napi_ok ||
                napi_type_tag_object(pEnv, pResult, &TYPED_NUMBER_TAG) != napi_ok ||
                napi_wrap(
                    pEnv, pResult, pRetained.get(),
                    [](napi_env, void* pPointer, void*) { delete static_cast<CNumber*>(pPointer); },
                    nullptr, nullptr) != napi_ok)
                return raise(pEnv, failure(InvocationError::NATIVE_EXCEPTION));
            (void)pRetained.release();
            return pResult;
        }
        return raise(pEnv,
                     failure(InvocationError::ARGUMENT_CONVERSION, ConversionError::INCOMPATIBLE));
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    } catch (...) {
        return raise(pEnv, failure(InvocationError::NATIVE_EXCEPTION));
    }
#endif
}

inline napi_value CBinding::callback(napi_env pEnv, napi_callback_info pInfo) noexcept {
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    try {
#endif
        void* pOpaque{};
        std::size_t count{};
        if (napi_get_cb_info(pEnv, pInfo, &count, nullptr, nullptr, &pOpaque) != napi_ok || !pOpaque)
            return raise(pEnv, failure(InvocationError::INVALID_CALLABLE));
        auto& data = *static_cast<CCallback*>(pOpaque);
        auto execution = data.m_binding.objects().execution();
        std::vector<napi_value> arguments(count);
        if (count &&
            napi_get_cb_info(pEnv, pInfo, &count, arguments.data(), nullptr, nullptr) != napi_ok)
            return raise(pEnv, failure(InvocationError::NATIVE_EXCEPTION));
        std::pmr::vector<BoundaryValue> values;
        values.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            auto converted = data.m_binding.read(arguments[i]);
            if (!converted)
                return raise(pEnv, converted);
            if (!converted.m_value)
                return raise(pEnv, failure(InvocationError::ARGUMENT_CONVERSION,
                                          ConversionError::INCOMPATIBLE));
            values.push_back(std::move(*converted.m_value));
        }
        const auto result = invoke_callable(data.m_callable, values);
        if (!result)
            return raise(pEnv, result);
        napi_value pOutput{};
        if (result.m_value ? data.m_binding.write(*result.m_value, pOutput)
                         : napi_get_undefined(pEnv, &pOutput) == napi_ok)
            return pOutput;
        return raise(pEnv,
                     failure(InvocationError::RETURN_CONVERSION, ConversionError::INCOMPATIBLE));
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    } catch (...) {
        return raise(pEnv, failure(InvocationError::NATIVE_EXCEPTION));
    }
#endif
}

} // namespace ilcpl::node
