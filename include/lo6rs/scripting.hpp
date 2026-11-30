/** @file
 * @brief Engine-independent scripting values, dispatch and extension points.
 *
 * Engine adapters translate into this vocabulary so application behavior is
 * not coupled to Duktape, Lua, Node, or a GUI toolkit.
 */
#pragma once
#include <lo6rs/lists.hpp>
#include <lo6rs/property_view.hpp>
#include <variant>
namespace lo6rs::scripting {
struct ObjectToken {
    std::size_t id{};
    bool operator==(const ObjectToken&) const = default;
};
struct ListToken {
    const CListBase* list{};
    std::int32_t index = -1;
    bool operator==(const ListToken&) const = default;
};
struct Value;
using Array = std::vector<Value>;
struct Value
    : std::variant<std::monostate, bool, double, std::string, ObjectToken, ListToken, Array> {
    using variant::variant;
    using variant::operator=;
};
struct Description {
    std::vector<Name> properties, methods;
};
class Session {
    mutable memory::Vector<ObjectView> objects_;
    struct Conversion {
        std::function<Value(const std::any&)> to_script;
        std::function<std::any(const CType&, const Value&)> from_script;
    };
    memory::UnorderedMap<std::type_index, Conversion> conversions_;
    const serialization::Format* generic_default_{};
    std::any format_state_;
    serialization::Context format_context() const {
        serialization::Context c;
        c.format_state = format_state_;
        return c;
    }
    ObjectToken bind_view(ObjectView view) {
        for (std::size_t i = 0; i < objects_.size(); ++i)
            if (objects_[i].alive() && objects_[i].identity() == view.identity() &&
                objects_[i].read_only() == view.read_only())
                return {i};
        objects_.push_back(std::move(view));
        return {objects_.size() - 1};
    }
    const ObjectView& view(ObjectToken t) const {
        if (t.id >= objects_.size())
            throw std::out_of_range("invalid script object token");
        return objects_[t.id];
    }
    const CObject& object(ObjectToken t) const {
        return view(t).read();
    }
    ObjectToken find(const CObject* o, bool read_only = false) const {
        bool exposed = false;
        for (std::size_t i = 0; i < objects_.size(); ++i)
            if (objects_[i].alive() && objects_[i].identity() == o) {
                exposed = true;
                if (objects_[i].read_only() == read_only)
                    return {i};
            }
        if (exposed && read_only) {
            objects_.emplace_back(*o);
            return {objects_.size() - 1};
        }
        throw std::invalid_argument("object is not exposed with requested access");
    }
    template <class T>
    static std::optional<std::any> number_in(const CType& type, const Value& value) {
        if (type.native_type() != typeid(T))
            return std::nullopt;
        auto p = std::get_if<double>(&value);
        if (!p || !std::isfinite(*p))
            throw std::invalid_argument("expected finite JavaScript number");
        if constexpr (std::integral<T>) {
            constexpr double safe = 9007199254740991.0;
            if (std::trunc(*p) != *p || std::abs(*p) > safe ||
                static_cast<long double>(*p) <
                    static_cast<long double>(std::numeric_limits<T>::lowest()) ||
                static_cast<long double>(*p) >
                    static_cast<long double>(std::numeric_limits<T>::max()))
                throw std::out_of_range("integer not representable");
        } else if (std::abs(*p) > std::numeric_limits<T>::max())
            throw std::out_of_range("floating value not representable");
        T result = static_cast<T>(*p);
        type.validate(&result);
        return std::any(result);
    }
    template <class T>
    static std::optional<Value> number_out(const CType& type, const std::any& a) {
        if (type.native_type() != typeid(T))
            return std::nullopt;
        auto v = std::any_cast<T>(a);
        auto d = static_cast<double>(v);
        if (!std::isfinite(d) || (std::integral<T> && std::abs(d) > 9007199254740991.0))
            throw std::out_of_range("value not representable as a JavaScript number");
        return Value(d);
    }
    std::any native(const CType& t, const Value& value) const {
        if (t.kind() == TypeKind::associative) {
            auto array = std::get_if<Array>(&value);
            if (!array)
                throw std::invalid_argument("expected associative entry array");
            AssociativeEntries entries;
            entries.reserve(array->size());
            for (auto& item : *array) {
                auto pair = std::get_if<Array>(&item);
                if (!pair || pair->size() != 2)
                    throw std::invalid_argument("expected key/value pair");
                entries.emplace_back(native(*t.key_type(), (*pair)[0]),
                                     native(*t.mapped_type(), (*pair)[1]));
            }
            return t.compose_entries(entries);
        }

        if (t.kind() == TypeKind::array || t.kind() == TypeKind::sequence) {
            auto a = std::get_if<Array>(&value);
            if (!a)
                throw std::invalid_argument("expected array");
            std::vector<std::any> items;
            for (auto& v : *a)
                items.push_back(native(*t.element_type(), v));
            return t.compose(items);
        }
        if (t.kind() == TypeKind::optional) {
            if (std::holds_alternative<std::monostate>(value))
                return t.compose({});
            return t.compose({native(*t.element_type(), value)});
        }
        if (t.kind() == TypeKind::bitfield) {
            auto a = std::get_if<Array>(&value);
            auto fields = t.bitfield_members();
            if (!a || a->size() != fields.size())
                throw std::invalid_argument("expected bitfield component array");
            auto result = t.default_value();
            for (std::size_t i = 0; i < fields.size(); ++i)
                result = t.bitfield_set(result, fields[i].name.programmatic,
                                        native(*fields[i].type, (*a)[i]));
            return result;
        }
        if (t.kind() == TypeKind::enumeration) {
            auto p = std::get_if<std::string>(&value);
            if (!p)
                throw std::invalid_argument("expected enumeration name");
            return t.enum_value(*p);
        }
        if (t.kind() == TypeKind::pointer) {
            if (!t.class_accessor())
                throw std::invalid_argument("native pointer is not scriptable");
            if (std::holds_alternative<std::monostate>(value))
                return t.object_value(nullptr);
            auto p = std::get_if<ObjectToken>(&value);
            if (!p)
                throw std::invalid_argument("expected object token");
            return t.object_value(&object(*p), view(*p).read_only());
        }
        if (t.kind() == TypeKind::list_item) {
            if (std::holds_alternative<std::monostate>(value))
                return t.list_value(-1);
            auto p = std::get_if<ListToken>(&value);
            if (!p || p->list != t.target_list())
                throw std::invalid_argument("incompatible list reference");
            return t.list_value(p->index);
        }
        if (t.native_type() == typeid(bool)) {
            auto p = std::get_if<bool>(&value);
            if (!p)
                throw std::invalid_argument("expected boolean");
            return *p;
        }
        if (t.native_type() == typeid(std::string) || t.native_type() == typeid(memory::String) ||
            t.native_type() == typeid(std::pmr::string)) {
            auto p = std::get_if<std::string>(&value);
            if (!p)
                throw std::invalid_argument("expected string");
            if (t.native_type() == typeid(memory::String))
                return memory::String(*p);
            if (t.native_type() == typeid(std::pmr::string))
                return std::pmr::string(*p, memory::resource());
            return *p;
        }
        // Use native fundamental types, not typedef aliases, so all widths on supported toolchains
        // work.
        auto convert = [&]<class... T>(std::tuple<T...>*) {
            std::optional<std::any> result;
            ((result ? void() : void(result = number_in<T>(t, value))), ...);
            return result;
        };
        using Numbers =
            std::tuple<signed char, unsigned char, char, short, unsigned short, int, unsigned int,
                       long, unsigned long, long long, unsigned long long, float, double>;
        auto v = convert(static_cast<Numbers*>(nullptr));
        if (v)
            return std::move(*v);
        if (t.kind() == TypeKind::value || t.kind() == TypeKind::blob ||
            t.kind() == TypeKind::image)
            if (auto i = conversions_.find(t.native_type()); i != conversions_.end())
                return i->second.from_script(t, value);
        throw std::invalid_argument("type has no JavaScript conversion");
    }
    Value script(const CType& t, const std::any& a) const {
        if (t.kind() == TypeKind::associative) {
            Array result;
            for (auto& [key, value] : t.entries(a))
                result.push_back(
                    Array{script(*t.key_type(), key), script(*t.mapped_type(), value)});
            return result;
        }

        if (t.kind() == TypeKind::void_type)
            return std::monostate{};
        if (t.kind() == TypeKind::array || t.kind() == TypeKind::sequence) {
            Array result;
            for (auto& v : t.elements(a))
                result.push_back(script(*t.element_type(), v));
            return result;
        }
        if (t.kind() == TypeKind::optional) {
            auto items = t.elements(a);
            return items.empty() ? Value(std::monostate{})
                                 : script(*t.element_type(), items.front());
        }
        if (t.kind() == TypeKind::bitfield) {
            Array result;
            for (auto& field : t.bitfield_members())
                result.push_back(script(*field.type, t.bitfield_get(a, field.name.programmatic)));
            return result;
        }
        if (t.kind() == TypeKind::enumeration)
            return t.enum_name(a);
        if (t.kind() == TypeKind::pointer) {
            if (!t.class_accessor())
                throw std::invalid_argument("native pointer is not scriptable");
            auto o = t.object_from_value(a);
            return o ? Value(find(o, t.pointee_const())) : Value(std::monostate{});
        }
        if (t.kind() == TypeKind::list_item) {
            auto id = t.list_index(a);
            return id < 0 ? Value(std::monostate{}) : Value(ListToken{t.target_list(), id});
        }
        if (t.native_type() == typeid(bool))
            return std::any_cast<bool>(a);
        if (t.native_type() == typeid(std::string))
            return std::any_cast<std::string>(a);
        if (t.native_type() == typeid(memory::String))
            return std::string(std::any_cast<const memory::String&>(a));
        if (t.native_type() == typeid(std::pmr::string))
            return std::string(std::any_cast<const std::pmr::string&>(a));
        auto convert = [&]<class... T>(std::tuple<T...>*) {
            std::optional<Value> result;
            ((result ? void() : void(result = number_out<T>(t, a))), ...);
            return result;
        };
        using Numbers =
            std::tuple<signed char, unsigned char, char, short, unsigned short, int, unsigned int,
                       long, unsigned long, long long, unsigned long long, float, double>;
        auto v = convert(static_cast<Numbers*>(nullptr));
        if (v)
            return std::move(*v);
        if (t.kind() == TypeKind::value || t.kind() == TypeKind::blob ||
            t.kind() == TypeKind::image)
            if (auto i = conversions_.find(t.native_type()); i != conversions_.end())
                return i->second.to_script(a);
        throw std::invalid_argument("type has no JavaScript conversion");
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
    std::any& format_state() noexcept {
        return format_state_;
    }
    const std::any& format_state() const noexcept {
        return format_state_;
    }
    // A synchronous, borrowed callable boundary. The engine adapter and its
    // session must remain alive for the call; no engine handle is retained here.
    using Callable = std::function<Value(const Array&)>;
    std::any invoke_callable(const Callable& callable, const CType& result,
                             const std::vector<Parameter>& parameters,
                             const std::vector<std::any>& arguments) const {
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
    std::any decode_value(const CType& type, const Value& value) const {
        auto result = native(type, value);
        type.validate_boxed(result);
        return result;
    }
    ObjectToken bind_receiver(ObjectView receiver) {
        return bind_view(std::move(receiver));
    }
    ObjectToken bind(CObject& o) {
        return bind_view(ObjectView(o));
    }
    ObjectToken bind(const CObject& o) {
        return bind_view(ObjectView(o));
    }
    // Converters are session-local, apply only to otherwise unsupported value
    // types, and never replace built-in pointer, collection or numeric semantics.
    template <class T>
        requires std::copy_constructible<T>
    void register_value_conversion(std::function<Value(const T&)> to_script,
                                   std::function<T(const Value&)> from_script) {
        if (!to_script || !from_script)
            throw std::invalid_argument("empty native value converter");
        Conversion conversion{
            [fn = std::move(to_script)](const std::any& a) {
                return fn(std::any_cast<const T&>(a));
            },
            [fn = std::move(from_script)](const CType& type, const Value& v) -> std::any {
                T result = fn(v);
                type.validate(&result);
                return std::any(std::move(result));
            }};
        if (!conversions_.emplace(typeid(T), std::move(conversion)).second)
            throw std::invalid_argument("duplicate native value converter");
    }
    std::vector<std::string> generic_keys(ObjectToken t) const {
        std::vector<std::string> keys;
        for (auto& p : object(t).generic_properties())
            keys.emplace_back(p.key);
        return keys;
    }
    std::string generic_get(ObjectToken t, std::string_view key) const {
        for (auto& p : object(t).generic_properties())
            if (p.key == key)
                return p.value.render();
        throw std::out_of_range("unknown generic property");
    }
    void generic_set(ObjectToken t, std::string_view key, std::string_view value) const {
        auto& o = view(t).get();
        if (!o.generic_data())
            throw std::out_of_range("unknown generic property");
        auto& format = serialization::generic_format(o.generic_data()->format);
        auto c = format_context();
        serialization::require_opaque_context(*o.generic_data(), format, c);
        auto next = serialization::parse_generic_value(value, format, c);
        o.edit_generic_property(key, std::move(next));
    }
    void generic_add(ObjectToken t, std::string_view key, std::string_view value) const {
        auto& o = view(t).get();
        serialization::replace_generic_snapshot(
            o,
            serialization::with_generic_added(o, key, value, generic_default_, format_context()));
    }
    void generic_erase(ObjectToken t, std::string_view key) const {
        auto& o = view(t).get();
        serialization::replace_generic_snapshot(o, serialization::with_generic_erased(o, key));
    }
    Description describe(ObjectToken t) const {
        Description d;
        auto& cls = object(t).class_info();
        for (auto& p : reflected_properties(view(t)))
            d.properties.push_back(p.name());
        for (auto m : cls.methods())
            d.methods.push_back(m->name());
        return d;
    }
    Value get(ObjectToken t, std::string_view n) const {
        auto p = reflected_property(view(t), n);
        return script(p.type(), p.boxed());
    }
    void set(ObjectToken t, std::string_view n, const Value& v) const {
        (void)view(t).get();
        auto p = reflected_property(view(t), n);
        p.assign(native(p.type(), v), format_context());
    }
    Value get_bitfield(ObjectToken token, std::string_view property,
                       std::string_view member) const {
        auto p = reflected_property(view(token), property);
        auto& field = p.type().bitfield_member(member);
        return script(*field.type, p.type().bitfield_get(p.boxed(), member));
    }
    void set_bitfield(ObjectToken token, std::string_view property, std::string_view member,
                      const Value& next) const {
        (void)view(token).get();
        auto p = reflected_property(view(token), property);
        auto& field = p.type().bitfield_member(member);
        p.assign(p.type().bitfield_set(p.boxed(), member, native(*field.type, next)),
                 format_context());
    }
    Value invoke(ObjectToken t, std::string_view n, const std::vector<Value>& args) const {
        auto& o = object(t);
        auto& m = o.class_info().method(n);
        if (args.size() < m.required_parameters() || args.size() > m.parameters().size())
            throw std::invalid_argument("wrong script argument count");
        std::vector<std::any> a;
        for (std::size_t i = 0; i < args.size(); ++i) {
            auto& p = m.parameters()[i];
            if (p.passing != Passing::value && p.type->kind() == TypeKind::object) {
                auto token = std::get_if<ObjectToken>(&args[i]);
                if (!token)
                    throw std::invalid_argument("expected object reference");
                a.emplace_back(ObjectRef{&object(*token), view(*token).read_only()});
            } else {
                if (p.passing == Passing::mutable_reference)
                    throw std::invalid_argument(
                        "mutable native value references cannot be passed by JavaScript");
                a.push_back(native(*p.type, args[i]));
            }
        }
        auto result = view(t).read_only() ? m.invoke(o, a) : m.invoke(view(t).get(), a);
        if (m.return_passing() != Passing::value) {
            bool constant = m.return_passing() == Passing::const_reference;
            if (m.return_type().kind() == TypeKind::object)
                return find(m.return_type().object_reference_from_value(result, constant),
                            constant);
            result = m.return_type().copy_reference(result, constant);
        }
        return script(m.return_type(), result);
    }
};
} // namespace lo6rs::scripting
