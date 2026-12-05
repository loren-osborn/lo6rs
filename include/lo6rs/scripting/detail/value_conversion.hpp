/** @file
 * @brief Recursive structural and custom conversions using reflected CType semantics.
 */
#pragma once
#include <lo6rs/scripting/detail/object_bindings.hpp>
#include <lo6rs/scripting/detail/numeric_conversion.hpp>
#include <functional>
#include <typeindex>

namespace lo6rs::scripting::detail {
/// Only value families without built-in conversions may use custom converters.
inline bool allows_custom_conversion(TypeKind kind) {
    return kind == TypeKind::VALUE || kind == TypeKind::BLOB || kind == TypeKind::IMAGE;
}

class CValueConversions {
    struct Conversion {
        std::function<Value(const memory::any&)> to_script;
        std::function<memory::any(const CType&, const Value&)> from_script;
    };
    memory::UnorderedMap<std::type_index, Conversion> conversions_;

public:
    // Converters are session-local, apply only to otherwise unsupported value
    // types, and never replace built-in pointer, collection or numeric semantics.
    template <class T>
        requires std::copy_constructible<T>
    void register_value_conversion(std::function<Value(const T&)> to_script,
                                   std::function<T(const Value&)> from_script) {
        if (!to_script || !from_script)
            throw std::invalid_argument("empty native value converter");
        Conversion conversion{
            [fn = std::move(to_script)](const memory::any& a) {
                return fn(memory::any_cast<const T&>(a));
            },
            [fn = std::move(from_script)](const CType& type, const Value& v) -> memory::any {
                T result = fn(v);
                type.validate(&result);
                return memory::any(std::move(result));
            }};
        if (!conversions_.emplace(typeid(T), std::move(conversion)).second)
            throw std::invalid_argument("duplicate native value converter");
    }

    memory::any native(const CType& t, const Value& value, const CObjectBindings& bindings) const {
        if (t.kind() == TypeKind::ASSOCIATIVE) {
            auto array = std::get_if<Array>(&value);
            if (!array)
                throw std::invalid_argument("expected associative entry array");
            AssociativeEntries entries;
            entries.reserve(array->size());
            for (auto& item : *array) {
                auto pair = std::get_if<Array>(&item);
                if (!pair || pair->size() != 2)
                    throw std::invalid_argument("expected key/value pair");
                entries.emplace_back(native(*t.key_type(), (*pair)[0], bindings),
                                     native(*t.mapped_type(), (*pair)[1], bindings));
            }
            return t.compose_entries(entries);
        }

        if (t.kind() == TypeKind::ARRAY || t.kind() == TypeKind::SEQUENCE) {
            auto a = std::get_if<Array>(&value);
            if (!a)
                throw std::invalid_argument("expected array");
            std::vector<memory::any> items;
            for (auto& v : *a)
                items.push_back(native(*t.element_type(), v, bindings));
            return t.compose(items);
        }
        if (t.kind() == TypeKind::OPTIONAL) {
            if (std::holds_alternative<std::monostate>(value))
                return t.compose({});
            return t.compose({native(*t.element_type(), value, bindings)});
        }
        if (t.kind() == TypeKind::BITFIELD) {
            auto a = std::get_if<Array>(&value);
            auto fields = t.bitfield_members();
            if (!a || a->size() != fields.size())
                throw std::invalid_argument("expected bitfield component array");
            auto result = t.default_value();
            for (std::size_t i = 0; i < fields.size(); ++i)
                result = t.bitfield_set(result, fields[i].name.programmatic,
                                        native(*fields[i].type, (*a)[i], bindings));
            return result;
        }
        if (t.kind() == TypeKind::ENUMERATION) {
            auto p = std::get_if<std::string>(&value);
            if (!p)
                throw std::invalid_argument("expected enumeration name");
            return t.enum_value(*p);
        }
        if (t.kind() == TypeKind::POINTER) {
            if (!t.class_accessor())
                throw std::invalid_argument("native pointer is not scriptable");
            if (std::holds_alternative<std::monostate>(value))
                return t.object_value(nullptr);
            auto p = std::get_if<CObjectToken>(&value);
            if (!p)
                throw std::invalid_argument("expected object token");
            return t.object_value(&bindings.object(*p), bindings.view(*p).read_only());
        }
        if (t.kind() == TypeKind::LIST_ITEM) {
            if (std::holds_alternative<std::monostate>(value))
                return t.list_value(-1);
            auto p = std::get_if<CListToken>(&value);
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
        auto v = convert_number<memory::any>([&]<class T> { return number_in<T>(t, value); },
                                             static_cast<ScriptNumbers*>(nullptr));
        if (v)
            return std::move(*v);
        if (allows_custom_conversion(t.kind()))
            if (auto i = conversions_.find(t.native_type()); i != conversions_.end())
                return i->second.from_script(t, value);
        throw std::invalid_argument("type has no JavaScript conversion");
    }
    Value script(const CType& t, const memory::any& a, const CObjectBindings& bindings) const {
        if (t.kind() == TypeKind::ASSOCIATIVE) {
            Array result;
            for (auto& [key, value] : t.entries(a))
                result.push_back(Array{script(*t.key_type(), key, bindings),
                                       script(*t.mapped_type(), value, bindings)});
            return result;
        }

        if (t.kind() == TypeKind::VOID_TYPE)
            return std::monostate{};
        if (t.kind() == TypeKind::ARRAY || t.kind() == TypeKind::SEQUENCE) {
            Array result;
            for (auto& v : t.elements(a))
                result.push_back(script(*t.element_type(), v, bindings));
            return result;
        }
        if (t.kind() == TypeKind::OPTIONAL) {
            auto items = t.elements(a);
            return items.empty() ? Value(std::monostate{})
                                 : script(*t.element_type(), items.front(), bindings);
        }
        if (t.kind() == TypeKind::BITFIELD) {
            Array result;
            for (auto& field : t.bitfield_members())
                result.push_back(
                    script(*field.type, t.bitfield_get(a, field.name.programmatic), bindings));
            return result;
        }
        if (t.kind() == TypeKind::ENUMERATION)
            return t.enum_name(a);
        if (t.kind() == TypeKind::POINTER) {
            if (!t.class_accessor())
                throw std::invalid_argument("native pointer is not scriptable");
            auto o = t.object_from_value(a);
            return o ? Value(bindings.find(o, t.pointee_const())) : Value(std::monostate{});
        }
        if (t.kind() == TypeKind::LIST_ITEM) {
            auto id = t.list_index(a);
            return id < 0 ? Value(std::monostate{}) : Value(CListToken{t.target_list(), id});
        }
        if (t.native_type() == typeid(bool))
            return memory::any_cast<bool>(a);
        if (t.native_type() == typeid(std::string))
            return memory::any_cast<std::string>(a);
        if (t.native_type() == typeid(memory::String))
            return std::string(memory::any_cast<const memory::String&>(a));
        if (t.native_type() == typeid(std::pmr::string))
            return std::string(memory::any_cast<const std::pmr::string&>(a));
        auto v = convert_number<Value>([&]<class T> { return number_out<T>(t, a); },
                                       static_cast<ScriptNumbers*>(nullptr));
        if (v)
            return std::move(*v);
        if (allows_custom_conversion(t.kind()))
            if (auto i = conversions_.find(t.native_type()); i != conversions_.end())
                return i->second.to_script(a);
        throw std::invalid_argument("type has no JavaScript conversion");
    }
};
} // namespace lo6rs::scripting::detail
