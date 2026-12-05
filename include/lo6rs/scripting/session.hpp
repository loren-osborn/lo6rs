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
    const serialization::CFormat* m_pGenericDefault{};
    memory::any m_formatState;
    serialization::CContext format_context() const {
        serialization::CContext c;
        c.format_state = m_formatState;
        return c;
    }
    memory::any native(const CType& type, const CValue& value) const {
        return m_conversions.native(type, value, m_bindings);
    }
    CValue script(const CType& type, const memory::any& value) const {
        return m_conversions.script(type, value, m_bindings);
    }

public:
    explicit CSession(const serialization::CFormat* pGenericDefault = nullptr) {
        for (auto pF : serialization::formats())
            if (pF->human_readable && pF->read_generic && pF->write_generic) {
                if (pGenericDefault == pF) {
                    m_pGenericDefault = pF;
                    return;
                }
                if (!m_pGenericDefault || pF == &serialization::format<serialization::CText>())
                    m_pGenericDefault = pF;
            }
        if (pGenericDefault)
            throw std::invalid_argument(
                "generic format must be configured, readable and support opaque fields");
    }
    memory::any& format_state() noexcept {
        return m_formatState;
    }
    const memory::any& format_state() const noexcept {
        return m_formatState;
    }
    // A synchronous, borrowed callable boundary. The engine adapter and its
    // session must remain alive for the call; no engine handle is retained here.
    using Callable = std::function<CValue(const Array&)>;
    memory::any invoke_callable(const Callable& callable, const CType& result,
                                const std::vector<CParameter>& parameters,
                                const std::vector<memory::any>& arguments) const {
        if (!callable || arguments.size() > parameters.size())
            throw std::invalid_argument("invalid script callable or argument count");
        bool optional = false;
        Array converted;
        converted.reserve(parameters.size());
        for (std::size_t i = 0; i < parameters.size(); ++i) {
            auto& p = parameters[i];
            if (!p.type || p.internal_name.empty() || p.passing != Passing::VALUE ||
                p.type->kind() == TypeKind::VOID_TYPE)
                throw std::invalid_argument("script callable requires named value parameters");
            for (std::size_t j = 0; j < i; ++j)
                if (parameters[j].internal_name == p.internal_name)
                    throw std::invalid_argument("duplicate callable parameter name");
            if (p.defaultValue) {
                optional = true;
                p.type->validateBoxed(*p.defaultValue);
            } else if (optional)
                throw std::invalid_argument("required parameter follows optional parameter");
            if (i >= arguments.size() && !p.defaultValue)
                throw std::invalid_argument("missing script callable argument");
            auto& value = i < arguments.size() ? arguments[i] : *p.defaultValue;
            p.type->validateBoxed(value);
            converted.push_back(script(*p.type, value));
        }
        auto value = callable(converted);
        if (result.kind() == TypeKind::VOID_TYPE) {
            if (!std::holds_alternative<std::monostate>(value))
                throw std::invalid_argument("void callable returned a value");
            return {};
        }
        auto boxed = native(result, value);
        result.validateBoxed(boxed);
        return boxed;
    }
    // Convert using the same semantic checks as reflected property access.
    memory::any decode_value(const CType& type, const CValue& value) const {
        auto result = native(type, value);
        type.validateBoxed(result);
        return result;
    }
    CObjectToken bind_receiver(CObjectView receiver) {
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
    void register_value_conversion(std::function<CValue(const T&)> to_script,
                                   std::function<T(const CValue&)> from_script) {
        m_conversions.register_value_conversion<T>(std::move(to_script), std::move(from_script));
    }
    std::vector<std::string> generic_keys(CObjectToken t) const {
        std::vector<std::string> keys;
        for (auto& p : m_bindings.object(t).genericProperties())
            keys.emplace_back(p.key);
        return keys;
    }
    std::string generic_get(CObjectToken t, std::string_view key) const {
        for (auto& p : m_bindings.object(t).genericProperties())
            if (p.key == key)
                return p.value.render();
        throw std::out_of_range("unknown generic property");
    }
    void generic_set(CObjectToken t, std::string_view key, std::string_view value) const {
        auto& o = m_bindings.view(t).get();
        if (!o.genericData())
            throw std::out_of_range("unknown generic property");
        auto& format = serialization::generic_format(o.genericData()->format);
        auto c = format_context();
        serialization::require_opaque_context(*o.genericData(), format, c);
        auto next = serialization::parse_generic_value(value, format, c);
        o.editGenericProperty(key, std::move(next));
    }
    void generic_add(CObjectToken t, std::string_view key, std::string_view value) const {
        auto& o = m_bindings.view(t).get();
        serialization::replace_generic_snapshot(
            o,
            serialization::with_generic_added(o, key, value, m_pGenericDefault, format_context()));
    }
    void generic_erase(CObjectToken t, std::string_view key) const {
        auto& o = m_bindings.view(t).get();
        serialization::replace_generic_snapshot(o, serialization::with_generic_erased(o, key));
    }
    CDescription describe(CObjectToken t) const {
        CDescription d;
        auto& cls = m_bindings.object(t).classInfo();
        for (auto& p : reflected_properties(m_bindings.view(t)))
            d.properties.push_back(p.name());
        for (auto pM : cls.methods())
            d.methods.push_back(pM->name());
        return d;
    }
    CValue get(CObjectToken t, std::string_view n) const {
        auto p = reflected_property(m_bindings.view(t), n);
        return script(p.type(), p.boxed());
    }
    void set(CObjectToken t, std::string_view n, const CValue& v) const {
        (void)m_bindings.view(t).get();
        auto p = reflected_property(m_bindings.view(t), n);
        p.assign(native(p.type(), v), format_context());
    }
    CValue get_bitfield(CObjectToken token, std::string_view property,
                       std::string_view member) const {
        auto p = reflected_property(m_bindings.view(token), property);
        auto& field = p.type().bitfieldMember(member);
        return script(*field.type, p.type().bitfieldGet(p.boxed(), member));
    }
    void set_bitfield(CObjectToken token, std::string_view property, std::string_view member,
                      const CValue& next) const {
        (void)m_bindings.view(token).get();
        auto p = reflected_property(m_bindings.view(token), property);
        auto& field = p.type().bitfieldMember(member);
        p.assign(p.type().bitfieldSet(p.boxed(), member, native(*field.type, next)),
                 format_context());
    }
    CValue invoke(CObjectToken t, std::string_view n, const std::vector<CValue>& args) const {
        auto& o = m_bindings.object(t);
        auto& m = o.classInfo().method(n);
        if (args.size() < m.required_parameters() || args.size() > m.parameters().size())
            throw std::invalid_argument("wrong script argument count");
        std::vector<memory::any> a;
        for (std::size_t i = 0; i < args.size(); ++i) {
            auto& p = m.parameters()[i];
            if (p.passing != Passing::VALUE && p.type->kind() == TypeKind::OBJECT) {
                auto pToken = std::get_if<CObjectToken>(&args[i]);
                if (!pToken)
                    throw std::invalid_argument("expected object reference");
                a.emplace_back(
                    CObjectRef{&m_bindings.object(*pToken), m_bindings.view(*pToken).readOnly()});
            } else {
                if (p.passing == Passing::MUTABLE_REFERENCE)
                    throw std::invalid_argument(
                        "mutable native value references cannot be passed by JavaScript");
                a.push_back(native(*p.type, args[i]));
            }
        }
        auto result =
            m_bindings.view(t).readOnly() ? m.invoke(o, a) : m.invoke(m_bindings.view(t).get(), a);
        if (m.return_passing() != Passing::VALUE) {
            bool constant = m.return_passing() == Passing::CONST_REFERENCE;
            if (m.return_type().kind() == TypeKind::OBJECT)
                return m_bindings.find(m.return_type().objectReferenceFromValue(result, constant),
                                      constant);
            result = m.return_type().copyReference(result, constant);
        }
        return script(m.return_type(), result);
    }
};
} // namespace lo6rs::scripting
