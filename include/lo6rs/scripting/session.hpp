/** @file
 * @brief Engine-independent reflected property, method and callable access.
 */
#pragma once
#include <lo6rs/property_view.hpp>
#include <lo6rs/scripting/detail/method_resolution.hpp>
#include <ilcpl/callables.hpp>

namespace lo6rs::scripting {
/// Session-scoped bindings, conversions and opaque-field context; no engine ownership.
class CSession {
    detail::CObjectBindings m_bindings;
    detail::CValueConversions m_conversions;
    ilcpl::CConversionPolicy m_callConversionPolicy;
    const serialization::CFormat* m_pGenericDefault{};
    memory::any m_formatState;
    serialization::CContext formatContext() const {
        serialization::CContext c;
        c.formatState() = m_formatState;
        return c;
    }
    memory::any native(const CType& type, const CValue& value) const {
        return m_conversions.native(type, value, m_bindings);
    }
    CValue script(const CType& type, const memory::any& value) const {
        return m_conversions.script(type, value, m_bindings);
    }

    const CMethod& selectMethod(const CObjectView& receiver, std::string_view name,
                                const Array& arguments) const {
        const auto group = receiver.read().GetClassInfo().methodOverloads(name);
        if (group.empty())
            throw std::out_of_range("unknown method");
        if (group.size() == 1)
            return *group.front();
        std::pmr::vector<ilcpl::CAssessedCandidate> candidates(memory::resource());
        for (std::size_t i = 0; i < group.size(); ++i) {
            const auto& method = *group[i];
            if ((receiver.readOnly() && !method.isConst()) ||
                arguments.size() < method.requiredParameters() ||
                arguments.size() > method.parameters().size())
                continue;
            ilcpl::CAssessedCandidate candidate{
                i, std::pmr::vector<ilcpl::CArgumentScore>(memory::resource())};
            candidate.m_scores.push_back({method.isConst() && !receiver.readOnly()
                                              ? ilcpl::ConversionRank::PROMOTION
                                              : ilcpl::ConversionRank::PREFERRED});
            for (std::size_t j = 0; j < arguments.size(); ++j) {
                const auto& parameter = method.parameters()[j];
                candidate.m_scores.push_back(
                    parameter.m_pType
                        ? detail::assess_call(m_conversions, *parameter.m_pType, arguments[j],
                                              m_bindings, parameter.m_passing,
                                              m_callConversionPolicy)
                        : detail::assess_native_call(m_conversions, *parameter.m_pNativeValue,
                                                     arguments[j], m_bindings, parameter.m_passing,
                                                     m_callConversionPolicy));
            }
            candidates.push_back(std::move(candidate));
        }
        const auto resolution = ilcpl::rank_assessed_overloads(candidates, memory::resource());
        if (!resolution)
            throw std::invalid_argument(resolution.m_error ==
                                                ilcpl::InvocationError::AMBIGUOUS_OVERLOAD
                                            ? "ambiguous native overload"
                                            : "no viable native overload");
        return *group[*resolution.selected()];
    }

public:
    explicit CSession(const serialization::CFormat* generic_default_ptr = nullptr) {
        for (auto f_ptr : serialization::formats())
            if (f_ptr->m_bHumanReadable && f_ptr->m_pReadGeneric && f_ptr->m_pWriteGeneric) {
                if (generic_default_ptr == f_ptr) {
                    m_pGenericDefault = f_ptr;
                    return;
                }
                if (!m_pGenericDefault || f_ptr == &serialization::format<serialization::CText>())
                    m_pGenericDefault = f_ptr;
            }
        if (generic_default_ptr)
            throw std::invalid_argument(
                "generic format must be configured, readable and support opaque fields");
    }
    memory::any& formatState() noexcept {
        return m_formatState;
    }
    const memory::any& formatState() const noexcept {
        return m_formatState;
    }
    /// Numeric coercion applies only to callable arguments and script results,
    /// not property assignment or explicit semantic decodeValue().
    const ilcpl::CConversionPolicy& callConversionPolicy() const noexcept {
        return m_callConversionPolicy;
    }
    void setCallConversionPolicy(ilcpl::CConversionPolicy policy) {
        if (!(policy.m_integerTolerance >= 0 && policy.m_integerTolerance < 0.5L))
            throw std::invalid_argument("invalid call integer tolerance");
        m_callConversionPolicy = policy;
    }
    // A synchronous, borrowed callable boundary. The engine adapter and its
    // session must remain alive for the call; no engine handle is retained here.
    using Callable = std::function<CValue(const Array&)>;
    using RetainedCallable = ilcpl::CAdaptedCallable<CValue(const Array&)>;
    /// Preserve the existing callable facade while sharing an ILCPL-owned
    /// target identity and engine lease across all copies of the facade.
    static Callable retainCallable(Callable callable) {
        if (!callable)
            throw std::invalid_argument("empty script callable");
        auto retained = RetainedCallable::bind(std::move(callable), memory::resource());
        if (!retained)
            throw std::overflow_error("callable identity exhausted");
        return [retained = std::move(*retained)](const Array& args) { return retained(args); };
    }
    memory::any invokeCallable(const Callable& callable, const CType& result,
                               const std::vector<CParameter>& parameters,
                               const std::vector<memory::any>& arguments) const {
        if (!callable || arguments.size() > parameters.size())
            throw std::invalid_argument("invalid script callable or argument count");
        bool optional_bool = false;
        Array converted;
        converted.reserve(parameters.size());
        for (std::size_t i = 0; i < parameters.size(); ++i) {
            auto& p = parameters[i];
            if (!p.m_pType || p.m_internalName.empty() || p.m_passing != Passing::VALUE ||
                p.m_pType->kind() == TypeKind::VOID_TYPE)
                throw std::invalid_argument("script callable requires named value parameters");
            for (std::size_t j = 0; j < i; ++j)
                if (parameters[j].m_internalName == p.m_internalName)
                    throw std::invalid_argument("duplicate callable parameter name");
            if (p.m_defaultValue) {
                optional_bool = true;
                p.m_pType->validateBoxed(*p.m_defaultValue);
            } else if (optional_bool)
                throw std::invalid_argument("required parameter follows optional parameter");
            if (i >= arguments.size() && !p.m_defaultValue)
                throw std::invalid_argument("missing script callable argument");
            auto& value = i < arguments.size() ? arguments[i] : *p.m_defaultValue;
            p.m_pType->validateBoxed(value);
            converted.push_back(script(*p.m_pType, value));
        }
        auto value = callable(converted);
        if (result.kind() == TypeKind::VOID_TYPE) {
            if (!std::holds_alternative<std::monostate>(value))
                throw std::invalid_argument("void callable returned a value");
            return {};
        }
        auto boxed = m_conversions.nativeCall(result, value, m_bindings, m_callConversionPolicy);
        result.validateBoxed(boxed);
        return boxed;
    }
    /// Invoke a script implementation of a reflected method. Semantic signatures
    /// keep the established validation rules; native-only signatures use exact
    /// native boxes and the same ILCPL callable conversion policy.
    memory::any invokeCallable(const Callable& callable, const CMethod& signature,
                               const std::vector<memory::any>& arguments) const {
        if (signature.semanticReturnType())
            return invokeCallable(callable, signature.returnType(), signature.parameters(),
                                  arguments);
        if (!callable || arguments.size() < signature.requiredParameters() ||
            arguments.size() > signature.parameters().size() ||
            signature.returnPassing() != Passing::VALUE)
            throw std::invalid_argument(
                "invalid native script callable signature or argument count");
        const auto& result = signature.nativeResult();
        // A borrowed view into the returned script string would dangle when
        // this function returns. Require an owning string for reverse calls.
        if (result.m_pStorage->id() == ilcpl::type_id<std::string_view>())
            throw std::invalid_argument("script result requires an owning string type");
        Array converted;
        for (std::size_t i = 0; i < signature.parameters().size(); ++i) {
            const auto& parameter = signature.parameters()[i];
            if (parameter.m_passing != Passing::VALUE || !parameter.m_pNativeValue->m_pCopyBoxed)
                throw std::invalid_argument("script callable requires copyable value parameters");
            const auto& boxed = i < arguments.size() ? arguments[i] : *parameter.m_defaultValue;
            converted.push_back(m_conversions.scriptNativeOnly(
                *parameter.m_pNativeValue, Passing::VALUE,
                parameter.m_pNativeValue->m_pCopyBoxed(boxed), m_bindings));
        }
        auto value = callable(converted);
        if (result.m_pStorage->id() == ilcpl::type_id<void>()) {
            if (!std::holds_alternative<std::monostate>(value))
                throw std::invalid_argument("void callable returned a value");
            return {};
        }
        auto boxed = m_conversions.nativeOnly(result, Passing::VALUE, value, m_bindings,
                                              m_callConversionPolicy);
        if (result.m_pBoxObject)
            boxed = result.m_pBoxObject(memory::any_cast<CObjectRef>(boxed));
        if (!result.m_pCopyBoxed)
            throw std::invalid_argument("script result requires a copyable native value");
        return result.m_pCopyBoxed(boxed);
    }
    // Convert using the same semantic checks as reflected property access.
    memory::any decodeValue(const CType& type, const CValue& value) const {
        auto result = native(type, value);
        type.validateBoxed(result);
        return result;
    }
    CObjectToken bindReceiver(CObjectView receiver) {
        return m_bindings.bind(
            std::move(receiver), [](ilcpl::CObjectRegistry& registry, CObjectView view) {
                return view.read().GetClassInfo().borrowNativeObject(registry, view);
            });
    }
    CObjectToken bind(CObject& o) {
        return bindReceiver(CObjectView(o));
    }
    CObjectToken bind(const CObject& o) {
        return bindReceiver(CObjectView(o));
    }
    /// Retain an ILCPL view of a script identity without retaining the object.
    /// Its native type is the actual registered C++ class (or the nearest
    /// native ancestor of a runtime definition). Base views share the identity.
    /// The registry is borrowed from this session; the application must keep
    /// the session alive while using it and must obey ILCPL's lifetime contract.
    ilcpl::CObjectRegistry& nativeObjectRegistry() noexcept {
        return m_bindings.registry();
    }
    /// Share the registry with a cooperating native binding. Retaining it
    /// does not extend the lifetime of borrowed LO6RS objects or this session.
    std::shared_ptr<ilcpl::CObjectRegistry> nativeObjectRegistryOwner() const noexcept {
        return m_bindings.registryOwner();
    }
    /// Recover a local script token from an already exposed native identity.
    /// A const alias may be created; foreign, expired and unexposed handles
    /// are rejected. No new ownership or mutable privilege is granted.
    CResult<CObjectToken> tryNativeToken(const ilcpl::CObjectHandle& handle) const {
        return m_bindings.tryNativeToken(handle);
    }
    CResult<ilcpl::CObjectHandle> tryNativeHandle(CObjectToken token) const {
        return m_bindings.tryNativeHandle(token);
    }
    CObjectToken nativeToken(const ilcpl::CObjectHandle& handle) const {
        return m_bindings.nativeToken(handle);
    }
    ilcpl::CObjectHandle nativeHandle(CObjectToken token) const {
        return m_bindings.nativeHandle(token);
    }
    /// Register paired converters for otherwise unsupported native value types.
    template <class T>
        requires std::copy_constructible<T>
    void registerValueConversion(std::function<CValue(const T&)> to_script,
                                 std::function<T(const CValue&)> from_script) {
        m_conversions.registerValueConversion<T>(std::move(to_script), std::move(from_script));
    }
    std::vector<std::string> genericKeys(CObjectToken t) const {
        std::vector<std::string> keys;
        for (auto& p : m_bindings.object(t).genericProperties())
            keys.emplace_back(p.m_key);
        return keys;
    }
    std::string genericGet(CObjectToken t, std::string_view key) const {
        for (auto& p : m_bindings.object(t).genericProperties())
            if (p.m_key == key)
                return p.m_value.render();
        throw std::out_of_range("unknown generic property");
    }
    void genericSet(CObjectToken t, std::string_view key, std::string_view value) const {
        auto& o = m_bindings.view(t).get();
        if (!o.genericData())
            throw std::out_of_range("unknown generic property");
        auto& format = serialization::generic_format(o.genericData()->m_format);
        auto c = formatContext();
        serialization::require_opaque_context(*o.genericData(), format, c);
        auto next = serialization::parse_generic_value(value, format, c);
        ::lo6rs::detail::legacy_edit_generic_property(o, key, std::move(next));
    }
    void genericAdd(CObjectToken t, std::string_view key, std::string_view value) const {
        auto& o = m_bindings.view(t).get();
        serialization::replace_generic_snapshot(
            o,
            serialization::with_generic_added(o, key, value, m_pGenericDefault, formatContext()));
    }
    void genericErase(CObjectToken t, std::string_view key) const {
        auto& o = m_bindings.view(t).get();
        serialization::replace_generic_snapshot(o, serialization::with_generic_erased(o, key));
    }
    CDescription describe(CObjectToken t) const {
        CDescription d;
        auto& cls = m_bindings.object(t).GetClassInfo();
        for (auto& p : reflected_properties(m_bindings.view(t)))
            d.m_properties.push_back(p.name());
        for (auto m_ptr : cls.methods())
            if (std::none_of(d.m_methods.begin(), d.m_methods.end(), [&](const CName& name) {
                    return name.m_programmatic == m_ptr->name().m_programmatic;
                }))
                d.m_methods.push_back(m_ptr->name());
        return d;
    }
    CValue get(CObjectToken t, std::string_view n) const {
        auto p = reflected_property(m_bindings.view(t), n);
        return script(p.interactionType(), p.boxed());
    }
    void set(CObjectToken t, std::string_view n, const CValue& v) const {
        (void)m_bindings.view(t).get();
        auto p = reflected_property(m_bindings.view(t), n);
        if (p.interactionType().kind() == TypeKind::LIST_ITEM) {
            const auto current = p.boxed();
            std::int32_t id = -1;
            if (!std::holds_alternative<std::monostate>(v)) {
                const auto* token_ptr = std::get_if<CListToken>(&v);
                if (!token_ptr || token_ptr->m_pList != p.interactionType().targetListFor(current))
                    throw std::invalid_argument("incompatible list reference");
                id = token_ptr->m_index;
            }
            p.assignInteraction(p.interactionType().listValueLike(id, current), formatContext());
        } else
            p.assignInteraction(native(p.interactionType(), v), formatContext());
    }
    CValue getBitfield(CObjectToken token, std::string_view property,
                       std::string_view member) const {
        auto p = reflected_property(m_bindings.view(token), property);
        auto& field = p.interactionType().bitfieldMember(member);
        return script(*field.m_pType, p.interactionType().bitfieldGet(p.boxed(), member));
    }
    void setBitfield(CObjectToken token, std::string_view property, std::string_view member,
                     const CValue& next) const {
        (void)m_bindings.view(token).get();
        auto p = reflected_property(m_bindings.view(token), property);
        auto& field = p.interactionType().bitfieldMember(member);
        p.assignInteraction(
            p.interactionType().bitfieldSet(p.boxed(), member, native(*field.m_pType, next)),
            formatContext());
    }
    CValue invoke(CObjectToken t, std::string_view n, const std::vector<CValue>& args) const {
        auto& o = m_bindings.object(t);
        auto& m = selectMethod(m_bindings.view(t), n, args);
        if (args.size() < m.requiredParameters() || args.size() > m.parameters().size())
            throw std::invalid_argument("wrong script argument count");
        std::vector<memory::any> a;
        for (std::size_t i = 0; i < args.size(); ++i) {
            auto& p = m.parameters()[i];
            if (!p.m_pType) {
                a.push_back(m_conversions.nativeOnly(*p.m_pNativeValue, p.m_passing, args[i],
                                                     m_bindings, m_callConversionPolicy));
            } else if (p.m_passing != Passing::VALUE && p.m_pType->kind() == TypeKind::OBJECT) {
                auto token_ptr = std::get_if<CObjectToken>(&args[i]);
                if (!token_ptr)
                    throw std::invalid_argument("expected object reference");
                a.emplace_back(CObjectRef{&m_bindings.object(*token_ptr),
                                          m_bindings.view(*token_ptr).readOnly()});
            } else {
                if (p.m_passing == Passing::MUTABLE_REFERENCE)
                    throw std::invalid_argument(
                        "mutable native value references cannot be passed by JavaScript");
                a.push_back(m_conversions.nativeCall(*p.m_pType, args[i], m_bindings,
                                                     m_callConversionPolicy));
            }
        }
        auto result =
            m_bindings.view(t).readOnly() ? m.invoke(o, a) : m.invoke(m_bindings.view(t).get(), a);
        if (!m.semanticReturnType())
            return m_conversions.scriptNativeOnly(m.nativeResult(), m.returnPassing(), result,
                                                  m_bindings);
        if (m.returnPassing() != Passing::VALUE) {
            bool constant_bool = m.returnPassing() == Passing::CONST_REFERENCE;
            if (m.returnType().kind() == TypeKind::OBJECT)
                return m_bindings.find(m.returnReferenceObject(result), constant_bool);
            result = m.copyReturnReference(result);
        }
        return script(m.returnType(), result);
    }
};
} // namespace lo6rs::scripting
