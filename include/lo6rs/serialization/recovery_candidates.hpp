/** @file
 * @brief Value-only type candidate eligibility and lossless round-trip proofs.
 */
#pragma once
#include <lo6rs/serialization/generic_values.hpp>

namespace lo6rs::serialization::detail {
// Candidate decoders are trusted, opt-in and must be value-only. Reject
// descriptors that expose reference/resource semantics before probing.
inline bool value_candidate(const CType& type, std::size_t remaining) {
    if (!remaining || type.classAccessor())
        return false;
    switch (type.kind()) {
    case TypeKind::POINTER:
    case TypeKind::REFERENCE:
    case TypeKind::LIST_ITEM:
    case TypeKind::OBJECT:
    case TypeKind::VOID_TYPE:
        return false;
    case TypeKind::VARIANT:
        if (!type.alternativeCount())
            return false;
        for (std::size_t i = 0; i < type.alternativeCount(); ++i) {
            auto* alternative_ptr = type.alternativeType(i);
            if (!alternative_ptr || !value_candidate(*alternative_ptr, remaining - 1))
                return false;
        }
        return true;
    case TypeKind::ASSOCIATIVE:
        return remaining > 2 && type.keyType() && type.mappedType() &&
               value_candidate(*type.keyType(), remaining - 2) &&
               value_candidate(*type.mappedType(), remaining - 2);
    default:
        return !type.elementType() || value_candidate(*type.elementType(), remaining - 1);
    }
}
inline std::shared_ptr<const CFallbackValue> decode_candidate(const TypePtr& type,
                                                              const CGenericValue& sample,
                                                              const CFormat& f,
                                                              const CContext& probe) {
    if (!type->supportsOwnedValue())
        return {};
    memory::any decoded;
    try {
        decoded = detail::decode_generic_candidate(*type, sample, f, probe);
    } catch (const CLegacyException&) {
        return {};
    } catch (const std::invalid_argument&) {
        return {};
    } catch (const std::out_of_range&) {
        return {};
    }
    // Construct once: promotion retains exactly the value that was proved.
    // Native lifetime failures are not codec mismatches.
    CRuntimeValue native(type, decoded);
    try {
        if (!detail::candidate_matches(native, sample, f, probe))
            return {};
    } catch (const CLegacyException&) {
        return {};
    } catch (const std::invalid_argument&) {
        return {};
    } catch (const std::out_of_range&) {
        return {};
    }
    // Preserve the actual initialized storage used by the witness. Lifetime
    // and allocation failures during fallback construction are not mismatches.
    return memory::make_shared<CFallbackValue>(std::move(native));
}
} // namespace lo6rs::serialization::detail
