/** @file
 * @brief Reflected native method signatures and validated invocation.
 */
#pragma once
#include <lo6rs/reflection/method_parameters.hpp>

namespace lo6rs {
/// Native method signature plus checked argument conversion and invocation.
class CMethod {
    friend class CClassInfo;
    bool m_bRuntimeExtensible = false;
    bool m_bRuntimeImplementationRequired = false;
    CName m_name;
    TypePtr m_pResult;
    Passing m_resultPassing;
    std::vector<CParameter> m_params;
    bool m_bIsConst;
    std::function<memory::any(const CObject&, std::span<const memory::any>,
                              const std::vector<CParameter>&)>
        m_invoke;
    template <class C, class R, bool Const, class... A, class Fn, std::size_t... I>
    static memory::any call(Fn fn, const CObject& obj, std::span<const memory::any> args,
                            const TypePtr& result, const std::vector<CParameter>& params,
                            std::index_sequence<I...>) {
        using Receiver = std::conditional_t<Const, const C, C>;
        auto& receiver = dynamic_cast<const C&>(obj);
        (void)args;
        (void)params;
        auto holders = std::tuple<detail::CArgumentHolder<A>...>{detail::CArgumentHolder<A>(
            I < args.size() ? args[I] : *params[I].m_defaultValue, *params[I].m_pType)...};
        auto run = [&](auto&... h) -> decltype(auto) {
            if constexpr (Const)
                return std::invoke(fn, static_cast<Receiver&>(receiver), h.get()...);
            else
                return std::invoke(fn, const_cast<Receiver&>(receiver), h.get()...);
        };
        if constexpr (std::is_void_v<R>) {
            std::apply(run, holders);
            return {};
        } else if constexpr (std::is_lvalue_reference_v<R>) {
            auto& r = std::apply(run, holders);
            if constexpr (!std::derived_from<detail::StorageType<R>, CObject>)
                result->validate(&r);
            return std::ref(r);
        } else {
            static_assert(!std::is_rvalue_reference_v<R>);
            auto r = std::apply(run, holders);
            result->validate(&r);
            return memory::any(std::move(r));
        }
    }
    template <class C, class R, bool Const, class... A, class Fn>
    static CMethod build_parameters(CName n, Fn fn, TypedType<detail::StorageType<R>> r,
                                    std::vector<CParameter> params) {
        static_assert(std::derived_from<C, CObject>);
        if (!r)
            throw std::invalid_argument("null method return type descriptor");
        bool optional_bool = false;
        for (std::size_t i = 0; i < params.size(); ++i) {
            auto& p = params[i];
            if (!p.m_pType || p.m_internalName.empty())
                throw std::invalid_argument("invalid method parameter");
            for (std::size_t j = 0; j < i; ++j)
                if (params[j].m_internalName == p.m_internalName)
                    throw std::invalid_argument("duplicate parameter name");
            if (p.m_defaultValue) {
                if (p.m_passing == Passing::MUTABLE_REFERENCE)
                    throw std::invalid_argument("default cannot supply a mutable reference");
                p.m_pType->validateBoxed(*p.m_defaultValue);
                // Keep allocator-aware defaults in descriptor-controlled storage.
                p.m_defaultValue = p.m_pType->copyBoxed(*p.m_defaultValue);
                optional_bool = true;
            } else if (optional_bool)
                throw std::invalid_argument("required parameter after optional parameter");
        }
        auto invoke = [fn, r](const CObject& obj, std::span<const memory::any> args,
                              const std::vector<CParameter>& params) {
            return call<C, R, Const, A...>(fn, obj, args, r, params,
                                           std::index_sequence_for<A...>{});
        };
        return {std::move(n),      std::move(r), detail::passing<R>,
                std::move(params), Const,        std::move(invoke)};
    }
    template <class C, class R, bool Const, class... A, class Fn>
    static CMethod build(CName n, Fn fn, TypedType<detail::StorageType<R>> r,
                         TypedType<detail::StorageType<A>>... a) {
        std::size_t i = 0;
        std::vector<CParameter> params{
            {a, detail::passing<A>, memory::String("arg" + std::to_string(i++)), std::nullopt}...};
        (void)i;
        return build_parameters<C, R, Const, A...>(std::move(n), fn, std::move(r),
                                                   std::move(params));
    }
    template <class C, class R, bool Const, class... A, class Fn>
    static CMethod build_named(CName n, Fn fn, TypedType<detail::StorageType<R>> r,
                               CNamedParameter<detail::StorageType<A>>... a) {
        std::vector<CParameter> params{{std::move(a.m_pType), detail::passing<A>,
                                       std::move(a.m_internalName), std::move(a.m_defaultValue)}...};
        return build_parameters<C, R, Const, A...>(std::move(n), fn, std::move(r),
                                                   std::move(params));
    }
    memory::any invokeDefaults(const CObject& obj, const std::vector<memory::any>& args) const {
        if (args.size() < requiredParameters() || args.size() > m_params.size())
            throw std::invalid_argument("wrong method argument count");
        return m_invoke(obj, args, m_params);
    }
    CMethod(CName n, TypePtr r_ptr, Passing rp, std::vector<CParameter> p, bool c_bool, decltype(m_invoke) fn)
        : m_name(std::move(n)), m_pResult(std::move(r_ptr)), m_resultPassing(rp), m_params(std::move(p)),
          m_bIsConst(c_bool), m_invoke(std::move(fn)) {
        m_name.validate();
    }

public:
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
        return build_named<C, R, false, A...>(std::move(n), fn_ptr, std::move(r), std::move(a)...);
    }
    template <class C, class R, class... A>
        requires(sizeof...(A) > 0)
    static CMethod create(CName n, R (C::*fn_ptr)(A...) const,
                          std::type_identity_t<TypedType<detail::StorageType<R>>> r,
                          std::type_identity_t<CNamedParameter<detail::StorageType<A>>>... a) {
        return build_named<C, R, true, A...>(std::move(n), fn_ptr, std::move(r), std::move(a)...);
    }
    const CName& name() const noexcept {
        return m_name;
    }
    const CType& returnType() const noexcept {
        return *m_pResult;
    }
    Passing returnPassing() const noexcept {
        return m_resultPassing;
    }
    const auto& parameters() const noexcept {
        return m_params;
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
