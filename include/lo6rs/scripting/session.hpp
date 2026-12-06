/** @file
 * @brief Engine-independent reflected property, method and callable access.
 */
#pragma once
#include <lo6rs/property_view.hpp>
#include <lo6rs/scripting/detail/value_conversion.hpp>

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
        c.m_formatState = m_formatState;
        return c;
    }
    memory::any native(const CType& type, const CValue& value) const {
        return m_conversions.native(type, value, m_bindings);
    }
    CValue script(const CType& type, const memory::any& value) const {
        return m_conversions.script(type, value, m_bindings);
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
    // Convert using the same semantic checks as reflected property access.
    memory::any decodeValue(const CType& type, const CValue& value) const {
        auto result = native(type, value);
        type.validateBoxed(result);
        return result;
    }
    CObjectToken bindReceiver(CObjectView receiver) {
        return m_bindings.bind(std::move(receiver));
    }
    CObjectToken bind(CObject& o) {
        return m_bindings.bind(CObjectView(o));
    }
    CObjectToken bind(const CObject& o) {
        return m_bindings.bind(CObjectView(o));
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
        o.editGenericProperty(key, std::move(next));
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
        auto& cls = m_bindings.object(t).classInfo();
        for (auto& p : reflected_properties(m_bindings.view(t)))
            d.m_properties.push_back(p.name());
        for (auto m_ptr : cls.methods())
            d.m_methods.push_back(m_ptr->name());
        return d;
    }
    CValue get(CObjectToken t, std::string_view n) const {
        auto p = reflected_property(m_bindings.view(t), n);
        return script(p.type(), p.boxed());
    }
    void set(CObjectToken t, std::string_view n, const CValue& v) const {
        (void)m_bindings.view(t).get();
        auto p = reflected_property(m_bindings.view(t), n);
        p.assign(native(p.type(), v), formatContext());
    }
    CValue getBitfield(CObjectToken token, std::string_view property,
                       std::string_view member) const {
        auto p = reflected_property(m_bindings.view(token), property);
        auto& field = p.type().bitfieldMember(member);
        return script(*field.m_pType, p.type().bitfieldGet(p.boxed(), member));
    }
    void setBitfield(CObjectToken token, std::string_view property, std::string_view member,
                      const CValue& next) const {
        (void)m_bindings.view(token).get();
        auto p = reflected_property(m_bindings.view(token), property);
        auto& field = p.type().bitfieldMember(member);
        p.assign(p.type().bitfieldSet(p.boxed(), member, native(*field.m_pType, next)),
                 formatContext());
    }
    CValue invoke(CObjectToken t, std::string_view n, const std::vector<CValue>& args) const {
        auto& o = m_bindings.object(t);
        auto& m = o.classInfo().method(n);
        if (args.size() < m.requiredParameters() || args.size() > m.parameters().size())
            throw std::invalid_argument("wrong script argument count");
        std::vector<memory::any> a;
        for (std::size_t i = 0; i < args.size(); ++i) {
            auto& p = m.parameters()[i];
            if (p.m_passing != Passing::VALUE && p.m_pType->kind() == TypeKind::OBJECT) {
                auto token_ptr = std::get_if<CObjectToken>(&args[i]);
                if (!token_ptr)
                    throw std::invalid_argument("expected object reference");
                a.emplace_back(
                    CObjectRef{&m_bindings.object(*token_ptr), m_bindings.view(*token_ptr).readOnly()});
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
        if (m.returnPassing() != Passing::VALUE) {
            bool constant_bool = m.returnPassing() == Passing::CONST_REFERENCE;
            if (m.returnType().kind() == TypeKind::OBJECT)
                return m_bindings.find(m.returnType().objectReferenceFromValue(result, constant_bool),
                                      constant_bool);
            result = m.returnType().copyReference(result, constant_bool);
        }
        return script(m.returnType(), result);
    }
};
} // namespace lo6rs::scripting
