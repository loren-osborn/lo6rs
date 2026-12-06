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
    struct CConversion {
        std::function<CValue(const memory::any&)> m_toScript;
        std::function<memory::any(const CType&, const CValue&)> m_fromScript;
    };
    memory::UnorderedMap<std::type_index, CConversion> m_conversions;

public:
    // Converters are session-local, apply only to otherwise unsupported value
    // types, and never replace built-in pointer, collection or numeric semantics.
    template <class T>
        requires std::copy_constructible<T>
    void registerValueConversion(std::function<CValue(const T&)> to_script,
                                   std::function<T(const CValue&)> from_script) {
        if (!to_script || !from_script)
            throw std::invalid_argument("empty native value converter");
        CConversion conversion{
            [fn = std::move(to_script)](const memory::any& a) {
                return fn(memory::any_cast<const T&>(a));
            },
            [fn = std::move(from_script)](const CType& type, const CValue& v) -> memory::any {
                T result = fn(v);
                type.validate(&result);
                return memory::any(std::move(result));
            }};
        if (!m_conversions.emplace(typeid(T), std::move(conversion)).second)
            throw std::invalid_argument("duplicate native value converter");
    }

    memory::any native(const CType& t, const CValue& value, const CObjectBindings& bindings) const {
        if (t.kind() == TypeKind::ASSOCIATIVE) {
            auto array_ptr = std::get_if<Array>(&value);
            if (!array_ptr)
                throw std::invalid_argument("expected associative entry array");
            AssociativeEntries entries;
            entries.reserve(array_ptr->size());
            for (auto& item : *array_ptr) {
                auto pair_ptr = std::get_if<Array>(&item);
                if (!pair_ptr || pair_ptr->size() != 2)
                    throw std::invalid_argument("expected key/value pair");
                entries.emplace_back(native(*t.keyType(), (*pair_ptr)[0], bindings),
                                     native(*t.mappedType(), (*pair_ptr)[1], bindings));
            }
            return t.composeEntries(entries);
        }

        if (t.kind() == TypeKind::ARRAY || t.kind() == TypeKind::SEQUENCE) {
            auto array_ptr = std::get_if<Array>(&value);
            if (!array_ptr)
                throw std::invalid_argument("expected array");
            std::vector<memory::any> items;
            for (auto& v : *array_ptr)
                items.push_back(native(*t.elementType(), v, bindings));
            return t.compose(items);
        }
        if (t.kind() == TypeKind::OPTIONAL) {
            if (std::holds_alternative<std::monostate>(value))
                return t.compose({});
            return t.compose({native(*t.elementType(), value, bindings)});
        }
        if (t.kind() == TypeKind::BITFIELD) {
            auto array_ptr = std::get_if<Array>(&value);
            auto fields = t.bitfieldMembers();
            if (!array_ptr || array_ptr->size() != fields.size())
                throw std::invalid_argument("expected bitfield component array");
            auto result = t.defaultValue();
            for (std::size_t i = 0; i < fields.size(); ++i)
                result = t.bitfieldSet(result, fields[i].m_name.m_programmatic,
                                        native(*fields[i].m_pType, (*array_ptr)[i], bindings));
            return result;
        }
        if (t.kind() == TypeKind::ENUMERATION) {
            auto text_ptr = std::get_if<std::string>(&value);
            if (!text_ptr)
                throw std::invalid_argument("expected enumeration name");
            return t.enumValue(*text_ptr);
        }
        if (t.kind() == TypeKind::POINTER) {
            if (!t.classAccessor())
                throw std::invalid_argument("native pointer is not scriptable");
            if (std::holds_alternative<std::monostate>(value))
                return t.objectValue(nullptr);
            auto token_ptr = std::get_if<CObjectToken>(&value);
            if (!token_ptr)
                throw std::invalid_argument("expected object token");
            return t.objectValue(&bindings.object(*token_ptr), bindings.view(*token_ptr).readOnly());
        }
        if (t.kind() == TypeKind::LIST_ITEM) {
            if (std::holds_alternative<std::monostate>(value))
                return t.listValue(-1);
            auto token_ptr = std::get_if<CListToken>(&value);
            if (!token_ptr || token_ptr->m_pList != t.targetList())
                throw std::invalid_argument("incompatible list reference");
            return t.listValue(token_ptr->m_index);
        }
        if (t.nativeType() == typeid(bool)) {
            auto boolean_ptr = std::get_if<bool>(&value);
            if (!boolean_ptr)
                throw std::invalid_argument("expected boolean");
            return *boolean_ptr;
        }
        if (t.nativeType() == typeid(std::string) || t.nativeType() == typeid(memory::String) ||
            t.nativeType() == typeid(std::pmr::string)) {
            auto text_ptr = std::get_if<std::string>(&value);
            if (!text_ptr)
                throw std::invalid_argument("expected string");
            if (t.nativeType() == typeid(memory::String))
                return memory::String(*text_ptr);
            if (t.nativeType() == typeid(std::pmr::string))
                return std::pmr::string(*text_ptr, memory::resource());
            return *text_ptr;
        }
        auto v = convert_number<memory::any>([&]<class T> { return number_in<T>(t, value); },
                                             static_cast<ScriptNumbers*>(nullptr));
        if (v)
            return std::move(*v);
        if (allows_custom_conversion(t.kind()))
            if (auto i = m_conversions.find(t.nativeType()); i != m_conversions.end())
                return i->second.m_fromScript(t, value);
        throw std::invalid_argument("type has no JavaScript conversion");
    }
    memory::any nativeCall(const CType& type, const CValue& value,
                           const CObjectBindings& bindings, ilcpl::CConversionPolicy policy) const {
        // Do not bypass the structural or semantic enum/bitfield conversions.
        if (type.kind() == TypeKind::INTEGER || type.kind() == TypeKind::FLOATING) {
            auto result = convert_number<memory::any>(
                [&]<class T> { return call_number_in<T>(type, value, policy); },
                static_cast<ScriptNumbers*>(nullptr));
            if (result)
                return std::move(*result);
        }
        return native(type, value, bindings);
    }
    CValue script(const CType& t, const memory::any& a, const CObjectBindings& bindings) const {
        if (t.kind() == TypeKind::ASSOCIATIVE) {
            Array result;
            for (auto& [key, value] : t.entries(a))
                result.push_back(Array{script(*t.keyType(), key, bindings),
                                       script(*t.mappedType(), value, bindings)});
            return result;
        }

        if (t.kind() == TypeKind::VOID_TYPE)
            return std::monostate{};
        if (t.kind() == TypeKind::ARRAY || t.kind() == TypeKind::SEQUENCE) {
            Array result;
            for (auto& v : t.elements(a))
                result.push_back(script(*t.elementType(), v, bindings));
            return result;
        }
        if (t.kind() == TypeKind::OPTIONAL) {
            auto items = t.elements(a);
            return items.empty() ? CValue(std::monostate{})
                                 : script(*t.elementType(), items.front(), bindings);
        }
        if (t.kind() == TypeKind::BITFIELD) {
            Array result;
            for (auto& field : t.bitfieldMembers())
                result.push_back(
                    script(*field.m_pType, t.bitfieldGet(a, field.m_name.m_programmatic), bindings));
            return result;
        }
        if (t.kind() == TypeKind::ENUMERATION)
            return t.enumName(a);
        if (t.kind() == TypeKind::POINTER) {
            if (!t.classAccessor())
                throw std::invalid_argument("native pointer is not scriptable");
            auto o_ptr = t.objectFromValue(a);
            return o_ptr ? CValue(bindings.find(o_ptr, t.pointeeConst())) : CValue(std::monostate{});
        }
        if (t.kind() == TypeKind::LIST_ITEM) {
            auto id = t.listIndex(a);
            return id < 0 ? CValue(std::monostate{}) : CValue(CListToken{t.targetList(), id});
        }
        if (t.nativeType() == typeid(bool))
            return memory::any_cast<bool>(a);
        if (t.nativeType() == typeid(std::string))
            return memory::any_cast<std::string>(a);
        if (t.nativeType() == typeid(memory::String))
            return std::string(memory::any_cast<const memory::String&>(a));
        if (t.nativeType() == typeid(std::pmr::string))
            return std::string(memory::any_cast<const std::pmr::string&>(a));
        auto v = convert_number<CValue>([&]<class T> { return number_out<T>(t, a); },
                                       static_cast<ScriptNumbers*>(nullptr));
        if (v)
            return std::move(*v);
        if (allows_custom_conversion(t.kind()))
            if (auto i = m_conversions.find(t.nativeType()); i != m_conversions.end())
                return i->second.m_toScript(a);
        throw std::invalid_argument("type has no JavaScript conversion");
    }
};
} // namespace lo6rs::scripting::detail
