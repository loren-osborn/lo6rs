/** @file
 * @brief Reflected data-only configuration of a Text runtime schema envelope.
 */
#pragma once
#include <lo6rs/text_runtime_schema.hpp>
#include <lo6rs/reflection/macros.hpp>

namespace lo6rs::serialization {
/** Versioned declaration of a fixed envelope revision and independent reader
 * policies. Decode this record with an independently selected bootstrap plan.
 * The host inspects/approves the record before preparing another operation.
 * It never supplies executable callbacks, native class authorization, asset
 * context compatibility mode or permission to change an in-flight plan.
 */
struct CTextSchemaConfiguration final : CObject {
    std::uint32_t m_version = 1;
    std::uint32_t m_revision = 1;
    TextClassLayoutPolicy m_layoutPolicy = TextClassLayoutPolicy::EXACT;
    TextRuntimeDeclarationPolicy m_declarationPolicy = TextRuntimeDeclarationPolicy::EAGER;
    TextClassLayoutMismatchPolicy m_mismatchPolicy = TextClassLayoutMismatchPolicy::REQUIRE_MATCH;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CTextSchemaConfiguration, CObject);

    /** Validate and copy the configuration into an independent envelope.
     * Any trusted callback must be supplied separately by the application.
     * Reject unsupported versions, revisions, supplemental fields, invalid
     * choices and policies not meaningful for the selected physical revision.
     */
    CTextRuntimeSchemaEnvelope prepare(TextClassLayoutMismatchHandler handler = {}) const {
        if (m_version != 1 || genericData() || !dynamicProperties().empty())
            throw CError("unsupported or supplemented Text schema configuration");
        CTextRuntimeSchemaEnvelope result;
        switch (m_revision) {
        case 1:
            break;
        case 2:
            result = CTextRuntimeSchemaEnvelope::mergeFriendly();
            break;
        case 3:
            result = CTextRuntimeSchemaEnvelope::withClassLayouts();
            break;
        case 4:
            result = CTextRuntimeSchemaEnvelope::withExtendedClassLayouts();
            break;
        case 5:
            result = CTextRuntimeSchemaEnvelope::withScalarAndBitfieldLayouts();
            break;
        case 6:
            result = CTextRuntimeSchemaEnvelope::withSelectedSchema();
            break;
        case 7:
            result = CTextRuntimeSchemaEnvelope::withOptionalSchemaSections();
            break;
        default:
            throw CError("unsupported Text schema envelope revision");
        }
        // Coverage must be selected before on-demand installation, which
        // requires supplementary coverage when the physical layout exists.
        if (m_revision >= 3) {
            result = result.withClassLayoutPolicy(m_layoutPolicy)
                         .withClassLayoutMismatchPolicy(m_mismatchPolicy);
            if (handler)
                result = result.withClassLayoutMismatchHandler(std::move(handler));
        } else if (m_layoutPolicy != TextClassLayoutPolicy::EXACT ||
                   m_mismatchPolicy != TextClassLayoutMismatchPolicy::REQUIRE_MATCH || handler) {
            throw CError("Text schema configuration requires a class layout section");
        }
        return result.withRuntimeDeclarationPolicy(m_declarationPolicy);
    }
};

inline const CClassInfo& CTextSchemaConfiguration::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CTextSchemaConfiguration", "Text Schema Configuration"},
            &CObject::staticClassInfo());
        cls_ptr->setFactory<CTextSchemaConfiguration>();
        cls_ptr->addProperty({"version", "Version"}, &CTextSchemaConfiguration::m_version,
                             integer_type<std::uint32_t>());
        cls_ptr->addProperty({"revision", "Revision"}, &CTextSchemaConfiguration::m_revision,
                             integer_type<std::uint32_t>());
        cls_ptr->addProperty(
            {"layoutPolicy", "Layout Policy"}, &CTextSchemaConfiguration::m_layoutPolicy,
            enum_type<TextClassLayoutPolicy>(
                {{TextClassLayoutPolicy::EXACT, {"exact", "Exact"}},
                 {TextClassLayoutPolicy::SUPPLEMENTARY, {"supplementary", "Supplementary"}}}));
        cls_ptr->addProperty(
            {"declarationPolicy", "Declaration Policy"},
            &CTextSchemaConfiguration::m_declarationPolicy,
            enum_type<TextRuntimeDeclarationPolicy>(
                {{TextRuntimeDeclarationPolicy::EAGER, {"eager", "Eager"}},
                 {TextRuntimeDeclarationPolicy::ON_DEMAND, {"onDemand", "On Demand"}}}));
        cls_ptr->addProperty(
            {"mismatchPolicy", "Mismatch Policy"}, &CTextSchemaConfiguration::m_mismatchPolicy,
            enum_type<TextClassLayoutMismatchPolicy>(
                {{TextClassLayoutMismatchPolicy::REQUIRE_MATCH, {"requireMatch", "Require Match"}},
                 {TextClassLayoutMismatchPolicy::ALLOW_MISMATCH,
                  {"allowMismatch", "Allow Mismatch"}}}));
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
} // namespace lo6rs::serialization
