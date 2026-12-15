/** @file
 * @brief Native overload scoring for the existing LO6RS script value algebra.
 */
#pragma once
#include <lo6rs/reflection/class_info.hpp>
#include <lo6rs/scripting/detail/value_conversion.hpp>
#include <ilcpl/overload.hpp>

namespace lo6rs::scripting::detail {
// Rank without executing user converters, native methods or semantic
// validators. Validate/convert only the unique winner. A failed semantic
// constraint is an error, not permission to try another overload.
inline ilcpl::CArgumentScore assess_call(const CValueConversions& conversions, const CType& type,
                                         const CValue& value, const CObjectBindings& bindings,
                                         Passing passing, ilcpl::CConversionPolicy policy) {
    using enum ilcpl::ConversionRank;
    const auto kind = type.kind();
    const bool object_reference_bool = kind == TypeKind::OBJECT && passing != Passing::VALUE;
    if (passing == Passing::MUTABLE_REFERENCE && !object_reference_bool)
        return {};
    if (object_reference_bool || kind == TypeKind::POINTER) {
        const auto* expected_ptr = type.referencedClass();
        if (!expected_ptr)
            return {};
        if (kind == TypeKind::POINTER && std::holds_alternative<std::monostate>(value))
            return {LOSSLESS};
        const auto* token_ptr = std::get_if<CObjectToken>(&value);
        if (!token_ptr)
            return {};
        const auto& view = bindings.view(*token_ptr);
        const auto& actual = view.read().GetClassInfo();
        const bool constant_bool =
            object_reference_bool ? passing == Passing::CONST_REFERENCE : type.pointeeConst();
        if (!actual.isA(*expected_ptr) || (!constant_bool && view.readOnly()))
            return {};
        const bool qualification_bool = constant_bool && !view.readOnly();
        if (&actual == expected_ptr)
            return {qualification_bool ? PROMOTION : PREFERRED};
        ilcpl::CArgumentScore score{LOSSLESS};
        score.m_qualificationPenalty = qualification_bool ? 1u : 0u;
        return score;
    }
    if (kind == TypeKind::INTEGER || kind == TypeKind::FLOATING) {
        auto score = convert_number<ilcpl::CArgumentScore>(
            [&]<class T> { return assess_call_number<T>(type.nativeDescriptor(), value, policy); },
            static_cast<ScriptNumbers*>(nullptr));
        if (score)
            return *score;
    }
    if (kind == TypeKind::ENUMERATION) {
        const auto* text_ptr = std::get_if<std::string>(&value);
        if (!text_ptr)
            return {};
        for (const auto& choice : type.choices())
            if (std::string_view(choice.m_programmatic) == *text_ptr ||
                std::string_view(choice.m_human) == *text_ptr)
                return {PARSED};
        return {};
    }
    if (kind == TypeKind::LIST_ITEM) {
        const auto* token_ptr = std::get_if<CListToken>(&value);
        return {std::holds_alternative<std::monostate>(value) ||
                        (token_ptr && token_ptr->m_pList == type.targetList())
                    ? LOSSLESS
                    : INCOMPATIBLE};
    }
    if (kind == TypeKind::ARRAY || kind == TypeKind::SEQUENCE || kind == TypeKind::ASSOCIATIVE ||
        kind == TypeKind::BITFIELD)
        return {std::holds_alternative<Array>(value) ? LOSSLESS : INCOMPATIBLE};
    if (kind == TypeKind::OPTIONAL) {
        if (std::holds_alternative<std::monostate>(value))
            return {LOSSLESS};
        auto score =
            assess_call(conversions, *type.elementType(), value, bindings, Passing::VALUE, policy);
        if (score.m_rank < LOSSLESS)
            score.m_rank = LOSSLESS;
        return score;
    }
    if (type.nativeType() == ilcpl::type_id<bool>())
        return {std::holds_alternative<bool>(value) ? PREFERRED : INCOMPATIBLE};
    if (type.nativeType() == ilcpl::type_id<std::string>() ||
        type.nativeType() == ilcpl::type_id<memory::String>() ||
        type.nativeType() == ilcpl::type_id<std::pmr::string>())
        return {std::holds_alternative<std::string>(value) ? PREFERRED : INCOMPATIBLE};
    if (conversions.hasCustomConversion(type))
        return {CUSTOM};
    return {};
}
inline ilcpl::CArgumentScore assess_native_call(const CValueConversions& conversions,
                                                const CNativeCallValue& type, const CValue& value,
                                                const CObjectBindings& bindings, Passing passing,
                                                ilcpl::CConversionPolicy policy) {
    using enum ilcpl::ConversionRank;
    if (type.m_pObjectClass) {
        if (type.m_bObjectPointer && std::holds_alternative<std::monostate>(value))
            return {LOSSLESS};
        auto token_ptr = std::get_if<CObjectToken>(&value);
        if (!token_ptr)
            return {};
        auto view = bindings.view(*token_ptr);
        const auto& expected = type.m_pObjectClass();
        const auto& actual = view.read().GetClassInfo();
        if (!actual.isA(expected) || (!type.m_bObjectConst && view.readOnly()))
            return {};
        const bool qualified_bool = type.m_bObjectConst && !view.readOnly();
        if (&actual == &expected)
            return {qualified_bool ? PROMOTION : PREFERRED};
        ilcpl::CArgumentScore score{LOSSLESS};
        score.m_qualificationPenalty = qualified_bool ? 1u : 0u;
        return score;
    }
    if (passing == Passing::MUTABLE_REFERENCE)
        return {};
    const auto id = type.m_pStorage->id();
    if (id == ilcpl::type_id<bool>())
        return {std::holds_alternative<bool>(value) ? PREFERRED : INCOMPATIBLE};
    if (id == ilcpl::type_id<std::string>() || id == ilcpl::type_id<std::string_view>() ||
        id == ilcpl::type_id<memory::String>() || id == ilcpl::type_id<std::pmr::string>())
        return {std::holds_alternative<std::string>(value) ? PREFERRED : INCOMPATIBLE};
    auto score = convert_number<ilcpl::CArgumentScore>(
        [&]<class T> { return assess_call_number<T>(type.m_pStorage, value, policy); },
        static_cast<ScriptNumbers*>(nullptr));
    if (score)
        return *score;
    return {conversions.hasNativeConversion(id) ? CUSTOM : INCOMPATIBLE};
}
} // namespace lo6rs::scripting::detail
