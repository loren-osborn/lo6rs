/** @file
 * @brief Value-only type candidate eligibility and lossless round-trip proofs.
 */
#pragma once
#include <lo6rs/serialization/generic_values.hpp>

namespace lo6rs::serialization::detail {
// Candidate decoders are trusted, opt-in and must be value-only. Reject
// descriptors that expose reference/resource semantics before probing.
inline bool value_candidate(const CType& type, std::size_t remaining) {
    if (!remaining || type.class_accessor())
        return false;
    switch (type.kind()) {
    case TypeKind::pointer:
    case TypeKind::reference:
    case TypeKind::list_item:
    case TypeKind::object:
    case TypeKind::void_type:
        return false;
    case TypeKind::associative:
        return remaining > 2 && value_candidate(*type.key_type(), remaining - 2) &&
               value_candidate(*type.mapped_type(), remaining - 2);
    default:
        return !type.element_type() || value_candidate(*type.element_type(), remaining - 1);
    }
}
inline std::shared_ptr<const RuntimeValue> decode_candidate(const TypePtr& type,
                                                            const GenericValue& sample,
                                                            const Format& f,
                                                            const Context& probe) {
    if (!type->supports_owned_value())
        return {};
    std::any decoded;
    try {
        decoded = detail::decode_generic_candidate(*type, sample, f, probe);
    } catch (const Error&) {
        return {};
    } catch (const std::invalid_argument&) {
        return {};
    } catch (const std::out_of_range&) {
        return {};
    }
    // Construct once: promotion retains exactly the value that was proved.
    // Native lifetime failures are not codec mismatches.
    auto value = memory::make_shared<RuntimeValue>(type, decoded);
    try {
        if (detail::candidate_matches(*value, sample, f, probe))
            return value;
    } catch (const Error&) {
    } catch (const std::invalid_argument&) {
    } catch (const std::out_of_range&) {
    }
    return {};
}
} // namespace lo6rs::serialization::detail
