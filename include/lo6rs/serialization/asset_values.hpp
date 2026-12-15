/** @file
 * @brief Lossless, value-only supplemental storage for permissive fields.
 */
#pragma once
#include <lo6rs/serialization/property_overrides.hpp>
#include <lo6rs/reflection/scalar_types.hpp>

namespace lo6rs::serialization::detail {
// Do not retry arbitrary readers after consuming bytes or run a user setter
// speculatively. Only the native self-delimiting Text grammar has this
// initial contract. A custom physical representation needs its own proof.
inline bool asset_text_recovery(const CFormat& f, const CContext& c) {
    return c.acceptsDiscoveredFields() && f.m_type == ilcpl::type_id<CText>() &&
           !f.m_pFieldPayloadRead && !f.m_pFieldPayloadWrite &&
           (!detail::context_execution(c).m_pStreamTextSyntax ||
            detail::context_execution(c).m_pStreamTextSyntax->nativeGrammar()) &&
           (!detail::context_execution(c).m_pStreamValues ||
            detail::context_execution(c).m_pStreamValues->preservesOpaqueValues()) &&
           !c.formatState().has_value() && f.m_pCompleteGenericValue &&
           f.m_pCandidateValueEquivalent && f.m_pReadGeneric && f.m_pWriteGeneric;
}
inline bool asset_scalar_type(const CType& type) {
    return type.kind() == TypeKind::INTEGER || type.kind() == TypeKind::FLOATING ||
           type.nativeType() == ilcpl::type_id<bool>() ||
           type.nativeType() == ilcpl::type_id<std::string>();
}

// A compound native field is probed only with explicit consumer opt-in.
// Independent physical bindings are not semantic recovery candidates.
inline bool asset_override_field(const CBoundField& field, const CFormat& f, const CContext& c,
                                 const CClassInfo& cls) {
    if (!asset_text_recovery(f, c) || !field.m_pProperty || field.m_pAdapter ||
        field.m_pProperty->hasFieldType())
        return false;
    return asset_scalar_type(field.type()) ||
           !c.propertyOverrideTypes(cls, *field.m_pProperty).empty();
}

// The first matching alternative is the least broad of these conventional
// scalar storage representations. Keep original spelling independently of
// the typed value, so a subsequent write never guesses how to encode it.
inline std::shared_ptr<const CFallbackValue>
asset_scalar_alternative(const CGenericValue& value, const CFormat& f, const CContext& c) {
    auto probe = value_probe_context(c);
    // Only instantiate a candidate if the configured application supports it.
    auto try_type = [&]<class T>() -> std::shared_ptr<const CFallbackValue> {
        if constexpr (FullySerializable<T>) {
            TypePtr candidate_ptr;
            if constexpr (std::same_as<T, bool>)
                candidate_ptr = boolean_type();
            else if constexpr (std::same_as<T, std::string>)
                candidate_ptr = string_type();
            else if constexpr (std::integral<T>)
                candidate_ptr = integer_type<T>();
            else
                candidate_ptr = float_type<T>();
            return decode_candidate(candidate_ptr, value, f, probe);
        } else
            return {};
    };
    if (auto result_ptr = try_type.template operator()<std::int32_t>())
        return result_ptr;
    if (auto result_ptr = try_type.template operator()<std::int64_t>())
        return result_ptr;
    if (auto result_ptr = try_type.template operator()<std::uint64_t>())
        return result_ptr;
    if (auto result_ptr = try_type.template operator()<double>())
        return result_ptr;
    if (auto result_ptr = try_type.template operator()<bool>())
        return result_ptr;
    if (auto result_ptr = try_type.template operator()<std::string>())
        return result_ptr;
    return {};
}
/// Try explicitly registered alternatives before automatic scalar inference.
inline std::shared_ptr<const CFallbackValue>
asset_property_alternative(const CClassInfo& cls, const CProperty& property,
                           const CGenericValue& value, const CFormat& f, const CContext& c) {
    auto candidates = c.propertyOverrideTypes(cls, property);
    if (candidates.size() > c.limits().m_maxCollection)
        throw CLegacyException("property override candidate limit exceeded");
    auto probe = value_probe_context(c);
    for (const auto& type_ptr : candidates) {
        if (!value_candidate(*type_ptr, c.limits().m_maxDepth))
            throw CLegacyException("property override candidate depth or value contract exceeded");
        if (auto result_ptr = decode_candidate(type_ptr, value, f, probe))
            return result_ptr;
    }
    return asset_scalar_type(property.type()) ? asset_scalar_alternative(value, f, c) : nullptr;
}
} // namespace lo6rs::serialization::detail
