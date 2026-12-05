/** @file
 * @brief Engine-independent reflected property, method and callable access.
 */
#pragma once
#include <lo6rs/property_view.hpp>
#include <lo6rs/scripting/detail/value_conversion.hpp>

namespace lo6rs::scripting {
/// Session-scoped bindings, conversions and opaque-field context; no engine ownership.
class Session {
    detail::CObjectBindings bindings_;
    detail::CValueConversions conversions_;
    const serialization::Format* generic_default_{};
    memory::any format_state_;
    serialization::Context format_context() const {
        serialization::Context c;
        c.format_state = format_state_;
        return c;
    }
    memory::any native(const CType& type, const Value& value) const {
        return conversions_.native(type, value, bindings_);
    }
    Value script(const CType& type, const memory::any& value) const {
        return conversions_.script(type, value, bindings_);
    }

public:
    explicit Session(const serialization::Format* generic_default = nullptr) {
        for (auto f : serialization::formats())
            if (f->human_readable && f->read_generic && f->write_generic) {
                if (generic_default == f) {
                    generic_default_ = f;
                    return;
                }
                if (!generic_default_ || f == &serialization::format<serialization::Text>())
                    generic_default_ = f;
            }
        if (generic_default)
            throw std::invalid_argument(
                "generic format must be configured, readable and support opaque fields");
    }
    memory::any& format_state() noexcept {
        return format_state_;
    }
    const memory::any& format_state() const noexcept {
        return format_state_;
    }
    // A synchronous, borrowed callable boundary. The engine adapter and its
    // session must remain alive for the call; no engine handle is retained here.
    using Callable = std::function<Value(const Array&)>;
    memory::any invoke_callable(const Callable& callable, const CType& result,
                                const std::vector<Parameter>& parameters,
                                const std::vector<memory::any>& arguments) const {
        if (!callable || arguments.size() > parameters.size())
            throw std::invalid_argument("invalid script callable or argument count");
        bool optional = false;
        Array converted;
        converted.reserve(parameters.size());
        for (std::size_t i = 0; i < parameters.size(); ++i) {
            auto& p = parameters[i];
            if (!p.type || p.internal_name.empty() || p.passing != Passing::value ||
                p.type->kind() == TypeKind::void_type)
                throw std::invalid_argument("script callable requires named value parameters");
            for (std::size_t j = 0; j < i; ++j)
                if (parameters[j].internal_name == p.internal_name)
                    throw std::invalid_argument("duplicate callable parameter name");
            if (p.default_value) {
                optional = true;
                p.type->validate_boxed(*p.default_value);
            } else if (optional)
                throw std::invalid_argument("required parameter follows optional parameter");
            if (i >= arguments.size() && !p.default_value)
                throw std::invalid_argument("missing script callable argument");
            auto& value = i < arguments.size() ? arguments[i] : *p.default_value;
            p.type->validate_boxed(value);
            converted.push_back(script(*p.type, value));
        }
        auto value = callable(converted);
        if (result.kind() == TypeKind::void_type) {
            if (!std::holds_alternative<std::monostate>(value))
                throw std::invalid_argument("void callable returned a value");
            return {};
        }
        auto boxed = native(result, value);
        result.validate_boxed(boxed);
        return boxed;
    }
    // Convert using the same semantic checks as reflected property access.
    memory::any decode_value(const CType& type, const Value& value) const {
        auto result = native(type, value);
        type.validate_boxed(result);
        return result;
    }
    CObjectToken bind_receiver(CObjectView receiver) {
        return bindings_.bind(std::move(receiver));
    }
    CObjectToken bind(CObject& o) {
        return bindings_.bind(CObjectView(o));
    }
    CObjectToken bind(const CObject& o) {
        return bindings_.bind(CObjectView(o));
    }
    /// Register paired converters for otherwise unsupported native value types.
    template <class T>
        requires std::copy_constructible<T>
    void register_value_conversion(std::function<Value(const T&)> to_script,
                                   std::function<T(const Value&)> from_script) {
        conversions_.register_value_conversion<T>(std::move(to_script), std::move(from_script));
    }
    std::vector<std::string> generic_keys(CObjectToken t) const {
        std::vector<std::string> keys;
        for (auto& p : bindings_.object(t).generic_properties())
            keys.emplace_back(p.key);
        return keys;
    }
    std::string generic_get(CObjectToken t, std::string_view key) const {
        for (auto& p : bindings_.object(t).generic_properties())
            if (p.key == key)
                return p.value.render();
        throw std::out_of_range("unknown generic property");
    }
    void generic_set(CObjectToken t, std::string_view key, std::string_view value) const {
        auto& o = bindings_.view(t).get();
        if (!o.generic_data())
            throw std::out_of_range("unknown generic property");
        auto& format = serialization::generic_format(o.generic_data()->format);
        auto c = format_context();
        serialization::require_opaque_context(*o.generic_data(), format, c);
        auto next = serialization::parse_generic_value(value, format, c);
        o.edit_generic_property(key, std::move(next));
    }
    void generic_add(CObjectToken t, std::string_view key, std::string_view value) const {
        auto& o = bindings_.view(t).get();
        serialization::replace_generic_snapshot(
            o,
            serialization::with_generic_added(o, key, value, generic_default_, format_context()));
    }
    void generic_erase(CObjectToken t, std::string_view key) const {
        auto& o = bindings_.view(t).get();
        serialization::replace_generic_snapshot(o, serialization::with_generic_erased(o, key));
    }
    Description describe(CObjectToken t) const {
        Description d;
        auto& cls = bindings_.object(t).class_info();
        for (auto& p : reflected_properties(bindings_.view(t)))
            d.properties.push_back(p.name());
        for (auto m : cls.methods())
            d.methods.push_back(m->name());
        return d;
    }
    Value get(CObjectToken t, std::string_view n) const {
        auto p = reflected_property(bindings_.view(t), n);
        return script(p.type(), p.boxed());
    }
    void set(CObjectToken t, std::string_view n, const Value& v) const {
        (void)bindings_.view(t).get();
        auto p = reflected_property(bindings_.view(t), n);
        p.assign(native(p.type(), v), format_context());
    }
    Value get_bitfield(CObjectToken token, std::string_view property,
                       std::string_view member) const {
        auto p = reflected_property(bindings_.view(token), property);
        auto& field = p.type().bitfield_member(member);
        return script(*field.type, p.type().bitfield_get(p.boxed(), member));
    }
    void set_bitfield(CObjectToken token, std::string_view property, std::string_view member,
                      const Value& next) const {
        (void)bindings_.view(token).get();
        auto p = reflected_property(bindings_.view(token), property);
        auto& field = p.type().bitfield_member(member);
        p.assign(p.type().bitfield_set(p.boxed(), member, native(*field.type, next)),
                 format_context());
    }
    Value invoke(CObjectToken t, std::string_view n, const std::vector<Value>& args) const {
        auto& o = bindings_.object(t);
        auto& m = o.class_info().method(n);
        if (args.size() < m.required_parameters() || args.size() > m.parameters().size())
            throw std::invalid_argument("wrong script argument count");
        std::vector<memory::any> a;
        for (std::size_t i = 0; i < args.size(); ++i) {
            auto& p = m.parameters()[i];
            if (p.passing != Passing::value && p.type->kind() == TypeKind::object) {
                auto token = std::get_if<CObjectToken>(&args[i]);
                if (!token)
                    throw std::invalid_argument("expected object reference");
                a.emplace_back(
                    CObjectRef{&bindings_.object(*token), bindings_.view(*token).read_only()});
            } else {
                if (p.passing == Passing::mutable_reference)
                    throw std::invalid_argument(
                        "mutable native value references cannot be passed by JavaScript");
                a.push_back(native(*p.type, args[i]));
            }
        }
        auto result =
            bindings_.view(t).read_only() ? m.invoke(o, a) : m.invoke(bindings_.view(t).get(), a);
        if (m.return_passing() != Passing::value) {
            bool constant = m.return_passing() == Passing::const_reference;
            if (m.return_type().kind() == TypeKind::object)
                return bindings_.find(m.return_type().object_reference_from_value(result, constant),
                                      constant);
            result = m.return_type().copy_reference(result, constant);
        }
        return script(m.return_type(), result);
    }
};
} // namespace lo6rs::scripting
