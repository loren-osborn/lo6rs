/** @file
 * @brief Reflected native method signatures and validated invocation.
 */
#pragma once
#include <lo6rs/reflection/method_parameters.hpp>
#include <ilcpl/callables.hpp>

namespace lo6rs {
/// Native method signature plus checked argument conversion and invocation.
class CMethod : public CObject {
    friend class CClassInfo;
    friend struct detail::CSelfReflectionBuilder;
    bool m_bRuntimeExtensible = false;
    bool m_bRuntimeImplementationRequired = false;
    CName m_name;
    TypePtr m_pResult;
    Passing m_resultPassing;
    const CNativeCallValue* m_pNativeResult;
    using ReferenceSnapshot = memory::any (*)(const CType&, const memory::any&);
    ReferenceSnapshot m_pReferenceSnapshot;
    using ReferenceObject = const CObject* (*)(const memory::any&);
    ReferenceObject m_pReferenceObject;
    std::vector<CParameter> m_params;
    bool m_bIsConst;
    const ilcpl::CNativeType* m_pNativeReceiver;
    const ilcpl::CNativeType* m_pNativeMemberPointer;
    const ilcpl::CFunctionSignature* m_pNativeSignature;
    using NativeInvoker = ilcpl::CAdaptedCallable<memory::any(
        const CObject&, std::span<const memory::any>, const std::vector<CParameter>&)>;
    NativeInvoker m_invoke;
    template <class C, class R, bool Const, class... A, class Fn, std::size_t... I>
    static memory::any call(Fn fn, const CObject& obj, std::span<const memory::any> args,
                            const TypePtr& result, const std::vector<CParameter>& params,
                            std::index_sequence<I...>) {
        using Receiver = std::conditional_t<Const, const C, C>;
        auto& receiver = lo6rs::detail::require_object_cast<const C>(obj);
        (void)args;
        (void)params;
        auto holders = std::tuple<detail::CArgumentHolder<A>...>{detail::CArgumentHolder<A>(
            I < args.size() ? args[I] : *params[I].m_defaultValue, params[I].m_pType.get())...};
        // Preserve the semantic holders and native result category while
        // delegating the actual member invocation to ILCPL.
        auto& target = const_cast<Receiver&>(receiver);
        if constexpr (std::is_void_v<R>) {
            ilcpl::invoke_prepared_member(fn, target, holders);
            return {};
        } else if constexpr (std::is_lvalue_reference_v<R>) {
            auto& r = ilcpl::invoke_prepared_member(fn, target, holders);
            if constexpr (!std::derived_from<detail::StorageType<R>, CObject>)
                if (result)
                    result->validate(&r);
            return std::ref(r);
        } else {
            static_assert(!std::is_rvalue_reference_v<R>);
            auto r = ilcpl::invoke_prepared_member(fn, target, holders);
            if (result)
                result->validate(&r);
            return memory::any(std::move(r));
        }
    }
    template <class C, class R, bool Const, class... A, class Fn>
    static CMethod buildParameters(CName n, Fn fn, TypedType<detail::StorageType<R>> r,
                                   std::vector<CParameter> params,
                                   const CNativeCallValue* native_result_ptr = nullptr) {
        static_assert(std::derived_from<C, CObject>);
        if (!fn)
            throw std::invalid_argument("null native method pointer");
        if (!r && !native_result_ptr)
            throw std::invalid_argument("null method return type descriptor");
        bool optional_bool = false;
        for (std::size_t i = 0; i < params.size(); ++i) {
            auto& p = params[i];
            if ((!p.m_pType && !p.m_pNativeValue) || p.m_internalName.empty())
                throw std::invalid_argument("invalid method parameter");
            for (std::size_t j = 0; j < i; ++j)
                if (params[j].m_internalName == p.m_internalName)
                    throw std::invalid_argument("duplicate parameter name");
            if (p.m_defaultValue) {
                if (p.m_passing == Passing::MUTABLE_REFERENCE)
                    throw std::invalid_argument("default cannot supply a mutable reference");
                if (p.m_pType) {
                    p.m_pType->validateBoxed(*p.m_defaultValue);
                    p.m_defaultValue = p.m_pType->copyBoxed(*p.m_defaultValue);
                } else {
                    if (!p.m_pNativeValue->m_pCopyBoxed)
                        throw std::invalid_argument("native default must be copyable");
                    p.m_defaultValue = p.m_pNativeValue->m_pCopyBoxed(*p.m_defaultValue);
                }
                optional_bool = true;
            } else if (optional_bool)
                throw std::invalid_argument("required parameter after optional parameter");
        }
        auto invoke = [fn, r](const CObject& obj, std::span<const memory::any> args,
                              const std::vector<CParameter>& params) {
            return call<C, R, Const, A...>(fn, obj, args, r, params,
                                           std::index_sequence_for<A...>{});
        };
        // Reference transport belongs to the callable, not its semantic type.
        ReferenceSnapshot snapshot_ptr = nullptr;
        ReferenceObject reference_object_ptr = nullptr;
        if constexpr (std::is_lvalue_reference_v<R>) {
            snapshot_ptr = [](const CType& type, const memory::any& result) {
                const auto& reference =
                    memory::any_cast<std::reference_wrapper<std::remove_reference_t<R>>>(result);
                return type.copyValue(std::addressof(reference.get()));
            };
            if constexpr (std::derived_from<detail::StorageType<R>, CObject>)
                reference_object_ptr = detail::native_call_value<R>().m_pObjectResult;
        }
        using Receiver = std::conditional_t<Const, const C, C>;
        constexpr bool NOEXCEPT = std::is_same_v<
            Fn, std::conditional_t<Const, R (C::*)(A...) const noexcept, R (C::*)(A...) noexcept>>;
        auto retained = NativeInvoker::bind(std::move(invoke), memory::resource());
        if (!retained)
            throw std::overflow_error("native callable identity exhausted");
        return {std::move(n),
                std::move(r),
                detail::passing<R>,
                native_result_ptr,
                snapshot_ptr,
                reference_object_ptr,
                std::move(params),
                Const,
                &ilcpl::native_type<Receiver>(),
                &ilcpl::native_type<Fn>(),
                &ilcpl::function_signature<R, NOEXCEPT, A...>(),
                std::move(*retained)};
    }
    template <class C, class R, bool Const, class... A, class Fn>
    static CMethod build(CName n, Fn fn, TypedType<detail::StorageType<R>> r,
                         TypedType<detail::StorageType<A>>... a) {
        std::size_t i = 0;
        std::vector<CParameter> params{
            {a, detail::passing<A>, memory::String("arg" + std::to_string(i++)), std::nullopt}...};
        (void)i;
        return buildParameters<C, R, Const, A...>(std::move(n), fn, std::move(r),
                                                  std::move(params));
    }
    template <class C, class R, bool Const, class... A, class Fn>
    static CMethod buildNamed(CName n, Fn fn, TypedType<detail::StorageType<R>> r,
                              CNamedParameter<detail::StorageType<A>>... a) {
        std::vector<CParameter> params{{std::move(a.m_pType), detail::passing<A>,
                                        std::move(a.m_internalName),
                                        std::move(a.m_defaultValue)}...};
        return buildParameters<C, R, Const, A...>(std::move(n), fn, std::move(r),
                                                  std::move(params));
    }
    template <class C, class R, bool Const, class... A, class Fn, class... D>
    static CMethod buildNative(CName n, Fn fn, D... descriptors) {
        std::vector<CParameter> params;
        if constexpr (sizeof...(D) == 0) {
            std::size_t i = 0;
            params = {{nullptr,
                       detail::passing<A>,
                       memory::String("arg" + std::to_string(i++)),
                       {},
                       &detail::native_call_value<A>()}...};
            (void)i;
        } else {
            static_assert(
                std::is_same_v<std::tuple<D...>,
                               std::tuple<CNativeNamedParameter<detail::StorageType<A>>...>>,
                "native parameter descriptors must match the exact storage types");
            params = {{nullptr, detail::passing<A>, std::move(descriptors.m_internalName),
                       std::move(descriptors.m_defaultValue), &detail::native_call_value<A>()}...};
        }
        return buildParameters<C, R, Const, A...>(std::move(n), fn, {}, std::move(params),
                                                  &detail::native_call_value<R>());
    }
    memory::any invokeDefaults(const CObject& obj, const std::vector<memory::any>& args) const {
        if (args.size() < requiredParameters() || args.size() > m_params.size())
            throw std::invalid_argument("wrong method argument count");
        return m_invoke(obj, args, m_params);
    }
    CMethod(CName n, TypePtr r_ptr, Passing rp, const CNativeCallValue* native_result_ptr,
            ReferenceSnapshot snapshot_ptr, ReferenceObject reference_object_ptr,
            std::vector<CParameter> p, bool c_bool, const ilcpl::CNativeType* receiver_ptr,
            const ilcpl::CNativeType* member_pointer_ptr,
            const ilcpl::CFunctionSignature* signature_ptr, decltype(m_invoke) fn)
        : CObject(ReflectionAccess::DEFINITION), m_name(std::move(n)), m_pResult(std::move(r_ptr)),
          m_resultPassing(rp), m_pNativeResult(native_result_ptr),
          m_pReferenceSnapshot(snapshot_ptr), m_pReferenceObject(reference_object_ptr),
          m_params(std::move(p)), m_bIsConst(c_bool), m_pNativeReceiver(receiver_ptr),
          m_pNativeMemberPointer(member_pointer_ptr), m_pNativeSignature(signature_ptr),
          m_invoke(std::move(fn)) {
        m_name.validate();
    }

public:
    static const CClassInfo& GetStaticClassInfo() {
        return detail::descriptor_class<CMethod>();
    }
    LO6RS_DECLARE_NATIVE_CAST(CMethod, CObject);
    const CClassInfo& GetClassInfo() const override {
        return GetStaticClassInfo();
    }
    template <class C, class R, class... A>
    static CMethod create(CName n, R (C::*fn_ptr)(A...),
                          std::type_identity_t<TypedType<detail::StorageType<R>>> r,
                          std::type_identity_t<TypedType<detail::StorageType<A>>>... a) {
        return build<C, R, false, A...>(std::move(n), fn_ptr, std::move(r), std::move(a)...);
    }
    template <class C, class R, class... A>
    static CMethod create(CName n, R (C::*fn_ptr)(A...) const,
                          std::type_identity_t<TypedType<detail::StorageType<R>>> r,
                          std::type_identity_t<TypedType<detail::StorageType<A>>>... a) {
        return build<C, R, true, A...>(std::move(n), fn_ptr, std::move(r), std::move(a)...);
    }
    template <class C, class R, class... A>
        requires(sizeof...(A) > 0)
    static CMethod create(CName n, R (C::*fn_ptr)(A...),
                          std::type_identity_t<TypedType<detail::StorageType<R>>> r,
                          std::type_identity_t<CNamedParameter<detail::StorageType<A>>>... a) {
        return buildNamed<C, R, false, A...>(std::move(n), fn_ptr, std::move(r), std::move(a)...);
    }
    template <class C, class R, class... A>
        requires(sizeof...(A) > 0)
    static CMethod create(CName n, R (C::*fn_ptr)(A...) const,
                          std::type_identity_t<TypedType<detail::StorageType<R>>> r,
                          std::type_identity_t<CNamedParameter<detail::StorageType<A>>>... a) {
        return buildNamed<C, R, true, A...>(std::move(n), fn_ptr, std::move(r), std::move(a)...);
    }
    template <class C, class R, class... A>
    static CMethod create(CName n, R (C::*fn_ptr)(A...) noexcept,
                          std::type_identity_t<TypedType<detail::StorageType<R>>> r,
                          std::type_identity_t<TypedType<detail::StorageType<A>>>... a) {
        return build<C, R, false, A...>(std::move(n), fn_ptr, std::move(r), std::move(a)...);
    }
    template <class C, class R, class... A>
    static CMethod create(CName n, R (C::*fn_ptr)(A...) const noexcept,
                          std::type_identity_t<TypedType<detail::StorageType<R>>> r,
                          std::type_identity_t<TypedType<detail::StorageType<A>>>... a) {
        return build<C, R, true, A...>(std::move(n), fn_ptr, std::move(r), std::move(a)...);
    }
    template <class C, class R, class... A>
        requires(sizeof...(A) > 0)
    static CMethod create(CName n, R (C::*fn_ptr)(A...) noexcept,
                          std::type_identity_t<TypedType<detail::StorageType<R>>> r,
                          std::type_identity_t<CNamedParameter<detail::StorageType<A>>>... a) {
        return buildNamed<C, R, false, A...>(std::move(n), fn_ptr, std::move(r), std::move(a)...);
    }
    template <class C, class R, class... A>
        requires(sizeof...(A) > 0)
    static CMethod create(CName n, R (C::*fn_ptr)(A...) const noexcept,
                          std::type_identity_t<TypedType<detail::StorageType<R>>> r,
                          std::type_identity_t<CNamedParameter<detail::StorageType<A>>>... a) {
        return buildNamed<C, R, true, A...>(std::move(n), fn_ptr, std::move(r), std::move(a)...);
    }
    template <class C, class R, class... A, class... D>
    static CMethod createNative(CName n, R (C::*fn_ptr)(A...), D... descriptors) {
        return buildNative<C, R, false, A...>(std::move(n), fn_ptr, std::move(descriptors)...);
    }
    template <class C, class R, class... A, class... D>
    static CMethod createNative(CName n, R (C::*fn_ptr)(A...) const, D... descriptors) {
        return buildNative<C, R, true, A...>(std::move(n), fn_ptr, std::move(descriptors)...);
    }
    template <class C, class R, class... A, class... D>
    static CMethod createNative(CName n, R (C::*fn_ptr)(A...) noexcept, D... descriptors) {
        return buildNative<C, R, false, A...>(std::move(n), fn_ptr, std::move(descriptors)...);
    }
    template <class C, class R, class... A, class... D>
    static CMethod createNative(CName n, R (C::*fn_ptr)(A...) const noexcept, D... descriptors) {
        return buildNative<C, R, true, A...>(std::move(n), fn_ptr, std::move(descriptors)...);
    }
    /// Exact native signature, independent of the semantic CType descriptors.
    const ilcpl::CFunctionSignature& nativeSignature() const noexcept {
        return *m_pNativeSignature;
    }
    const ilcpl::CNativeType& nativeReceiverType() const noexcept {
        return *m_pNativeReceiver;
    }
    const ilcpl::CNativeType& nativeMemberPointerType() const noexcept {
        return *m_pNativeMemberPointer;
    }
    void registerNativeTypes(ilcpl::CTypeCatalog& catalog) const {
        catalog.registerDescriptor(nativeReceiverType());
        catalog.registerDescriptor(nativeMemberPointerType());
        ilcpl::register_signature(catalog, nativeSignature());
    }
    const CName& name() const noexcept {
        return m_name;
    }
    const CType* semanticReturnType() const noexcept {
        return m_pResult.get();
    }
    /// Transport operations for a descriptor-free result.
    const CNativeCallValue& nativeResult() const {
        if (!m_pNativeResult)
            throw std::logic_error("semantic method has no native-only result transport");
        return *m_pNativeResult;
    }
    const CType& returnType() const {
        if (!m_pResult)
            throw std::logic_error("native-only method has no semantic return descriptor");
        return *m_pResult;
    }
    /// Take an owned semantic snapshot of this method's actual reference result.
    /// The generated thunk checks the exact wrapper (including constness).
    memory::any copyReturnReference(const memory::any& result) const {
        if (!m_pResult || !m_pReferenceSnapshot)
            throw std::logic_error("method has no semantic reference result");
        return m_pReferenceSnapshot(*m_pResult, result);
    }
    /// Resolve a reflected object's identity from an actual reference result.
    const CObject* returnReferenceObject(const memory::any& result) const {
        if (!m_pReferenceObject)
            throw std::logic_error("method has no object reference result");
        return m_pReferenceObject(result);
    }
    Passing returnPassing() const noexcept {
        return m_resultPassing;
    }
    const auto& parameters() const noexcept {
        return m_params;
    }
    /// Borrow the actual parameter objects; published method layouts are stable.
    std::vector<const CParameter*> parameterDefinitions() const {
        std::vector<const CParameter*> result;
        result.reserve(m_params.size());
        for (const auto& parameter : m_params)
            result.push_back(&parameter);
        return result;
    }
    bool isConst() const noexcept {
        return m_bIsConst;
    }
    bool isRuntimeExtensible() const noexcept {
        return m_bRuntimeExtensible;
    }
    bool requiresRuntimeImplementation() const noexcept {
        return m_bRuntimeImplementationRequired;
    }
    std::size_t requiredParameters() const noexcept {
        std::size_t n = 0;
        for (auto& p : m_params)
            if (!p.m_defaultValue)
                ++n;
        return n;
    }
    memory::any invoke(CObject& obj, const std::vector<memory::any>& args) const {
        return invokeDefaults(obj, args);
    }
    memory::any invoke(const CObject& obj, const std::vector<memory::any>& args) const {
        if (!m_bIsConst)
            throw std::invalid_argument("nonconst method on const receiver");
        return invokeDefaults(obj, args);
    }
};
} // namespace lo6rs
