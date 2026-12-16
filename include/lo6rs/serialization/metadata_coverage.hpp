/** @file
 * @brief Preservation contracts for the metadata of an individual object body.
 */
#pragma once
#include <lo6rs/formats/contracts.hpp>
#include <lo6rs/reflection/object.hpp>

namespace lo6rs::serialization {
/// Whether the body grammar includes a dynamic property section. Tagged values
/// require the same registered type vocabulary on the reader and writer.
enum class DynamicPropertyCoverage { NONE, TAGGED_VOCABULARY };
/// Whether the body has a replay mechanism for retained generic information.
/// Compatible source provenance and the existing context checks are still required.
enum class RetainedDataCoverage { NONE, COMPATIBLE_PROVENANCE };
/// Structural coverage, not a proof that arbitrary values or a complete graph
/// can be serialized. Nested bodies apply their own contracts. Codec ranges,
/// limits, ownership, profiles and source evidence are checked during execution.
struct CObjectMetadataCoverage {
    DynamicPropertyCoverage m_dynamicProperties = DynamicPropertyCoverage::NONE;
    RetainedDataCoverage m_retainedData = RetainedDataCoverage::NONE;

    /// An explicit ordered field list has no open-ended metadata section.
    static constexpr CObjectMetadataCoverage fixedFields() noexcept {
        return {};
    }
    /// Ordinary reflected traversal writes tagged dynamic entries, independently
    /// of the selected primitive encodings and collection framing.
    static constexpr CObjectMetadataCoverage
    reflectedFields(RetainedDataCoverage retained) noexcept {
        return {DynamicPropertyCoverage::TAGGED_VOCABULARY, retained};
    }
    /// Check the dynamic entries against the body grammar and reader vocabulary.
    /// A missing capability is an error, never a request to change representations.
    CResult<std::monostate> validateDynamicPropertiesImpl(const CObject& object,
                                                          CCallStackDebugContext& ctx) const {
        const auto entries = object.dynamicProperties();
        if (entries.empty())
            return std::monostate{};
        if (m_dynamicProperties == DynamicPropertyCoverage::NONE)
            LO6RS_FAIL(ctx, CError("serialization body cannot preserve dynamic properties"));
        const auto* schema_ptr = dynamic_property_schema();
        if (!schema_ptr)
            LO6RS_FAIL(ctx, CError("dynamic property vocabulary is unavailable"));
        for (const auto& entry : entries) {
            const auto* type_ptr = schema_ptr->find(entry.m_tag);
            if (!type_ptr || type_ptr->m_pType != entry.m_value.descriptor())
                LO6RS_FAIL(ctx, CError("dynamic property requires its registered type definition"));
        }
        return std::monostate{};
    }
    /// Reject unsupported metadata before a fixed body is written or replaces
    /// an existing value. A provenance-capable body still needs replay validation.
    CResult<std::monostate> validateSupportedImpl(const CObject& object,
                                                  CCallStackDebugContext& ctx) const {
        if (auto valid = validateDynamicPropertiesImpl(object, ctx); valid.encounteredError())
            return valid;
        if (m_retainedData == RetainedDataCoverage::NONE && object.genericData())
            LO6RS_FAIL(ctx, CError("serialization body cannot preserve retained generic data"));
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void requireDynamicProperties(const CObject& object) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(validateDynamicPropertiesImpl(object, ctx));
    }
    /// @exceptionsonly
    void requireSupported(const CObject& object) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(validateSupportedImpl(object, ctx));
    }
#endif
};
} // namespace lo6rs::serialization
