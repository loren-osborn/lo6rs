/** @file
 * @brief Reflected native method signatures and validated invocation.
 */
#pragma once
#include <lo6rs/reflection/method_parameters.hpp>

namespace lo6rs {
/// Native method signature plus checked argument conversion and invocation.
class CMethod {
    friend class CClassInfo;
    bool runtime_extensible_ = false;
    bool runtime_implementation_required_ = false;
    Name name_;
    TypePtr result_;
    Passing result_passing_;
    std::vector<Parameter> params_;
    bool const_;
    std::function<memory::any(const CObject&, std::span<const memory::any>,
                              const std::vector<Parameter>&)>
        invoke_;
    template <class C, class R, bool Const, class... A, class Fn, std::size_t... I>
    static memory::any call(Fn fn, const CObject& obj, std::span<const memory::any> args,
                            const TypePtr& result, const std::vector<Parameter>& params,
                            std::index_sequence<I...>) {
        using Receiver = std::conditional_t<Const, const C, C>;
        auto& receiver = dynamic_cast<const C&>(obj);
        (void)args;
        (void)params;
        auto holders = std::tuple<detail::CArgumentHolder<A>...>{detail::CArgumentHolder<A>(
            I < args.size() ? args[I] : *params[I].default_value, *params[I].type)...};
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
            if constexpr (!std::derived_from<detail::storage_t<R>, CObject>)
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
    static CMethod build_parameters(Name n, Fn fn, TypedType<detail::storage_t<R>> r,
                                    std::vector<Parameter> params) {
        static_assert(std::derived_from<C, CObject>);
        if (!r)
            throw std::invalid_argument("null method return type descriptor");
        bool optional = false;
        for (std::size_t i = 0; i < params.size(); ++i) {
            auto& p = params[i];
            if (!p.type || p.internal_name.empty())
                throw std::invalid_argument("invalid method parameter");
            for (std::size_t j = 0; j < i; ++j)
                if (params[j].internal_name == p.internal_name)
                    throw std::invalid_argument("duplicate parameter name");
            if (p.default_value) {
                if (p.passing == Passing::mutable_reference)
                    throw std::invalid_argument("default cannot supply a mutable reference");
                p.type->validate_boxed(*p.default_value);
                // Keep allocator-aware defaults in descriptor-controlled storage.
                p.default_value = p.type->copy_boxed(*p.default_value);
                optional = true;
            } else if (optional)
                throw std::invalid_argument("required parameter after optional parameter");
        }
        auto invoke = [fn, r](const CObject& obj, std::span<const memory::any> args,
                              const std::vector<Parameter>& params) {
            return call<C, R, Const, A...>(fn, obj, args, r, params,
                                           std::index_sequence_for<A...>{});
        };
        return {std::move(n),      std::move(r), detail::passing<R>,
                std::move(params), Const,        std::move(invoke)};
    }
    template <class C, class R, bool Const, class... A, class Fn>
    static CMethod build(Name n, Fn fn, TypedType<detail::storage_t<R>> r,
                         TypedType<detail::storage_t<A>>... a) {
        std::size_t i = 0;
        std::vector<Parameter> params{
            {a, detail::passing<A>, memory::String("arg" + std::to_string(i++)), std::nullopt}...};
        (void)i;
        return build_parameters<C, R, Const, A...>(std::move(n), fn, std::move(r),
                                                   std::move(params));
    }
    template <class C, class R, bool Const, class... A, class Fn>
    static CMethod build_named(Name n, Fn fn, TypedType<detail::storage_t<R>> r,
                               CNamedParameter<detail::storage_t<A>>... a) {
        std::vector<Parameter> params{{std::move(a.type), detail::passing<A>,
                                       std::move(a.internal_name), std::move(a.default_value)}...};
        return build_parameters<C, R, Const, A...>(std::move(n), fn, std::move(r),
                                                   std::move(params));
    }
    memory::any invoke_defaults(const CObject& obj, const std::vector<memory::any>& args) const {
        if (args.size() < required_parameters() || args.size() > params_.size())
            throw std::invalid_argument("wrong method argument count");
        return invoke_(obj, args, params_);
    }
    CMethod(Name n, TypePtr r, Passing rp, std::vector<Parameter> p, bool c, decltype(invoke_) fn)
        : name_(std::move(n)), result_(std::move(r)), result_passing_(rp), params_(std::move(p)),
          const_(c), invoke_(std::move(fn)) {
        name_.validate();
    }

public:
    template <class C, class R, class... A>
    static CMethod create(Name n, R (C::*fn)(A...),
                          std::type_identity_t<TypedType<detail::storage_t<R>>> r,
                          std::type_identity_t<TypedType<detail::storage_t<A>>>... a) {
        return build<C, R, false, A...>(std::move(n), fn, std::move(r), std::move(a)...);
    }
    template <class C, class R, class... A>
    static CMethod create(Name n, R (C::*fn)(A...) const,
                          std::type_identity_t<TypedType<detail::storage_t<R>>> r,
                          std::type_identity_t<TypedType<detail::storage_t<A>>>... a) {
        return build<C, R, true, A...>(std::move(n), fn, std::move(r), std::move(a)...);
    }
    template <class C, class R, class... A>
        requires(sizeof...(A) > 0)
    static CMethod create(Name n, R (C::*fn)(A...),
                          std::type_identity_t<TypedType<detail::storage_t<R>>> r,
                          std::type_identity_t<CNamedParameter<detail::storage_t<A>>>... a) {
        return build_named<C, R, false, A...>(std::move(n), fn, std::move(r), std::move(a)...);
    }
    template <class C, class R, class... A>
        requires(sizeof...(A) > 0)
    static CMethod create(Name n, R (C::*fn)(A...) const,
                          std::type_identity_t<TypedType<detail::storage_t<R>>> r,
                          std::type_identity_t<CNamedParameter<detail::storage_t<A>>>... a) {
        return build_named<C, R, true, A...>(std::move(n), fn, std::move(r), std::move(a)...);
    }
    const Name& name() const noexcept {
        return name_;
    }
    const CType& return_type() const noexcept {
        return *result_;
    }
    Passing return_passing() const noexcept {
        return result_passing_;
    }
    const auto& parameters() const noexcept {
        return params_;
    }
    bool is_const() const noexcept {
        return const_;
    }
    bool is_runtime_extensible() const noexcept {
        return runtime_extensible_;
    }
    bool requires_runtime_implementation() const noexcept {
        return runtime_implementation_required_;
    }
    std::size_t required_parameters() const noexcept {
        std::size_t n = 0;
        for (auto& p : params_)
            if (!p.default_value)
                ++n;
        return n;
    }
    memory::any invoke(CObject& obj, const std::vector<memory::any>& args) const {
        return invoke_defaults(obj, args);
    }
    memory::any invoke(const CObject& obj, const std::vector<memory::any>& args) const {
        if (!const_)
            throw std::invalid_argument("nonconst method on const receiver");
        return invoke_defaults(obj, args);
    }
};
} // namespace lo6rs
