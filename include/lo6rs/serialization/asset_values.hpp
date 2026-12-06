/** @file
 * @brief Lossless, value-only supplemental storage for permissive scalar fields.
 */
#pragma once
#include <lo6rs/serialization/recovery_candidates.hpp>
#include <lo6rs/serialization/field_selection.hpp>
#include <lo6rs/reflection/scalar_types.hpp>

namespace lo6rs::serialization::detail {
// Do not retry arbitrary readers after consuming bytes or run a user setter
// speculatively. Only the native self-delimiting Text scalar grammar has this
// initial contract. A custom physical representation needs its own proof.
inline bool asset_scalar_recovery(const CFormat& f, const CContext& c) {
    return c.acceptsDiscoveredFields() && f.m_type == typeid(CText) &&
        !f.m_pFieldPayloadRead && !f.m_pFieldPayloadWrite &&
        (!c.m_pStreamTextSyntax || c.m_pStreamTextSyntax->nativeGrammar()) &&
        (!c.m_pStreamValues || c.m_pStreamValues->preservesOpaqueValues()) && !c.m_formatState.has_value() && f.m_pCompleteGenericValue &&
        f.m_pCandidateValueEquivalent && f.m_pReadGeneric && f.m_pWriteGeneric;
}
inline bool asset_scalar_field(const CBoundField& field, const CFormat& f, const CContext& c) {
    if (!asset_scalar_recovery(f, c) || !field.m_pProperty || field.m_pAdapter)
        return false;
    const auto& type = field.type();
    return type.kind() == TypeKind::INTEGER || type.kind() == TypeKind::FLOATING ||
           type.nativeType() == typeid(bool) || type.nativeType() == typeid(std::string);
}

// The first matching alternative is the least broad of these conventional
// scalar storage representations. Keep original spelling independently of
// the typed value, so a subsequent write never guesses how to encode it.
inline std::shared_ptr<const CRuntimeValue>
asset_scalar_alternative(const CGenericValue& value, const CFormat& f, const CContext& c) {
    auto probe = value_probe_context(c);
    // Only instantiate a candidate if the configured application supports it.
    auto try_type = [&]<class T>() -> std::shared_ptr<const CRuntimeValue> {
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
        }
        return {};
    };
    if (auto result_ptr = try_type.template operator()<std::int32_t>()) return result_ptr;
    if (auto result_ptr = try_type.template operator()<std::int64_t>()) return result_ptr;
    if (auto result_ptr = try_type.template operator()<std::uint64_t>()) return result_ptr;
    if (auto result_ptr = try_type.template operator()<double>()) return result_ptr;
    if (auto result_ptr = try_type.template operator()<bool>()) return result_ptr;
    if (auto result_ptr = try_type.template operator()<std::string>()) return result_ptr;
    return {};
}
} // namespace lo6rs::serialization::detail
