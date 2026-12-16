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
// A failed speculative decode is not automatically a failed reconstruction.
// Preserve the historical rejection of malformed or out-of-range candidate
// representations, but propagate contract/storage errors from result codecs.
// UNSPECIFIED remains a mismatch during this transitional decode only: some
// existing native collection codecs still use it for invalid physical values.
inline bool candidate_decode_mismatch(ErrorCode code) noexcept {
    switch (code) {
    case ErrorCode::UNSPECIFIED:
    case ErrorCode::UNEXPECTED_END_OF_INPUT:
    case ErrorCode::INPUT_FAILURE: // private, already captured byte stream
    case ErrorCode::INVALID_BOOLEAN:
    case ErrorCode::VARINT_OVERFLOW:
    case ErrorCode::NONCANONICAL_VARINT:
    case ErrorCode::STRING_LIMIT_EXCEEDED:
    case ErrorCode::INVALID_TEXT_DELIMITER:
    case ErrorCode::INVALID_TEXT_ESCAPE:
    case ErrorCode::UNESCAPED_CONTROL_CHARACTER:
    case ErrorCode::TEXT_TOKEN_LIMIT_EXCEEDED:
    case ErrorCode::MISSING_TEXT_TOKEN:
    case ErrorCode::INVALID_TEXT_NUMBER:
    case ErrorCode::INVALID_INTEGER_REPRESENTATION:
    case ErrorCode::INTEGER_WIDTH_EXCEEDED:
    case ErrorCode::PROPERTY_RANGE_VIOLATION:
    case ErrorCode::DUPLICATE_ASSOCIATIVE_KEY:
        return true;
    default:
        return false;
    }
}
using CandidateDecode = CResult<std::optional<memory::any>>;
enum class CandidateExtent { GENERIC, EXACT_BYTES };

#if LO6RS_HAS_EXCEPTIONS
// Unmigrated application descriptors/grammars preserve their old exception
// categories. This adapter is never called by the native candidate path.
/// @exceptionsonly
template <class Decode> std::optional<memory::any> legacy_candidate_decode(Decode&& decode) {
    try {
        return decode();
    } catch (const CLegacyException&) {
        return {};
    } catch (const std::invalid_argument&) {
        return {};
    } catch (const std::out_of_range&) {
        return {};
    }
}
#endif

// Decode only from a private captured representation, not from the original
// document stream. No graph traversal or class loading may be enabled by the
// caller's probe context. A successful empty optional means ordinary nonmatch.
inline CandidateDecode probe_candidate_decode_impl(const CType& type, std::string_view bytes,
                                                   const CFormat& f, const CContext& probe,
                                                   CandidateExtent extent,
                                                   CCallStackDebugContext& ctx,
                                                   const void* current_ptr = nullptr) {
    CCallStackDebugContext::CFrame frame(ctx, {"probe recovered value"});
    if (type.supportsResultIO(f, probe) && type.supportsResultValueOperations() &&
        (extent == CandidateExtent::EXACT_BYTES ||
         (f.m_pResultGeneric && f.m_pResultGeneric->m_pComplete))) {
        LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(ctx);
        const auto reject = [](const auto& failure) -> CandidateDecode {
            if (candidate_decode_mismatch(failure.getError()->code()))
                return std::optional<memory::any>{};
            return CandidateDecode::propagateFailure(failure);
        };
        std::istringstream source{std::string(bytes)};
        auto decoded = current_ptr ? type.readValueImpl(source, current_ptr, f, probe, ctx)
                                   : type.readDefaultImpl(source, f, probe, ctx);
        if (decoded.encounteredError())
            return reject(decoded);
        const auto validated = type.validateBoxedImpl(decoded.value(), ctx);
        if (validated.encounteredError())
            return reject(validated);
        if (extent == CandidateExtent::EXACT_BYTES) {
            if (source.bad() || source.fail() || source.rdbuf()->sgetc() != EOF)
                return std::optional<memory::any>{};
        } else {
            const auto complete = f.m_pResultGeneric->m_pComplete(source, ctx);
            if (complete.encounteredError())
                return reject(complete);
            if (!complete.value())
                return std::optional<memory::any>{};
        }
        return std::optional<memory::any>{::lo6rs::detail::take_fresh_success(std::move(decoded))};
    }
#if LO6RS_HAS_EXCEPTIONS
    if (extent == CandidateExtent::GENERIC && !f.m_pCompleteGenericValue)
        return std::optional<memory::any>{};
    return legacy_candidate_decode([&]() -> std::optional<memory::any> {
        std::istringstream source{std::string(bytes)};
        auto value = current_ptr ? type.readValue(source, current_ptr, f, probe)
                                 : type.readDefault(source, f, probe);
        type.validateBoxed(value);
        if (extent == CandidateExtent::EXACT_BYTES) {
            if (source.bad() || source.fail() || source.rdbuf()->sgetc() != EOF)
                return {};
        } else if (!f.m_pCompleteGenericValue(source))
            return {};
        return value;
    });
#else
    LO6RS_FAIL(ctx,
               CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "candidate decoder not migrated"));
#endif
}
inline std::shared_ptr<const CFallbackValue> decode_candidate(const TypePtr& type,
                                                              const CGenericValue& sample,
                                                              const CFormat& f,
                                                              const CContext& probe) {
    if (!type->supportsOwnedValue())
        return {};
    CCallStackDebugContext ctx;
    auto candidate = probe_candidate_decode_impl(*type, sample.render(), f, probe,
                                                 CandidateExtent::GENERIC, ctx);
    auto decoded = ::lo6rs::detail::legacy_property_result(std::move(candidate));
    if (!decoded)
        return {};
    // Construct once: promotion retains exactly the value that was proved.
    // Native lifetime failures are not codec mismatches.
    CRuntimeValue native(type, *decoded);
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
