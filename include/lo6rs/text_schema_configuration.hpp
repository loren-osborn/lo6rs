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
            throw CLegacyException("unsupported or supplemented Text schema configuration");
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
            throw CLegacyException("unsupported Text schema envelope revision");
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
            throw CLegacyException("Text schema configuration requires a class layout section");
        }
        return result.withRuntimeDeclarationPolicy(m_declarationPolicy);
    }
};

inline const CClassInfo& CTextSchemaConfiguration::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(&info_ptr,
        CName{"lo6rs::serialization::CTextSchemaConfiguration", "Text Schema Configuration"},
        &CObject::GetStaticClassInfo, &CTextSchemaConfiguration::GetStaticClassInfo);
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
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
/** Version 2 adds independent writer metadata emission without changing the
 * version 1 record or its positional encodings. The embedded version 1
 * settings retain their original validation and preparation contract.
 */
struct CTextSchemaConfigurationV2 final : CObject {
    std::uint32_t m_version = 2;
    CTextSchemaConfiguration m_base;
    TextSchemaEmission m_emission = TextSchemaEmission::ALL;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CTextSchemaConfigurationV2, CObject);

    /// Prepare a separate envelope; callbacks and authorization remain host-owned.
    CTextRuntimeSchemaEnvelope prepare(TextClassLayoutMismatchHandler handler = {}) const {
        if (m_version != 2 || genericData() || !dynamicProperties().empty())
            throw CLegacyException("unsupported or supplemented version 2 Text schema configuration");
        auto result = m_base.prepare(std::move(handler));
        if (m_base.m_revision == 7)
            return result.withMetadataEmission(m_emission);
        if (m_emission != TextSchemaEmission::ALL)
            throw CLegacyException("Text metadata emission requires envelope revision 7");
        return result;
    }
};

inline const CClassInfo& CTextSchemaConfigurationV2::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr =
        std::make_unique<CNormalClassInfo>(&info_ptr, CName{"lo6rs::serialization::CTextSchemaConfigurationV2",
                                           "Text Schema Configuration V2"},
                                     &CObject::GetStaticClassInfo, &CTextSchemaConfigurationV2::GetStaticClassInfo);
    cls_ptr->setFactory<CTextSchemaConfigurationV2>();
    cls_ptr->addProperty({"version", "Version"}, &CTextSchemaConfigurationV2::m_version,
                         integer_type<std::uint32_t>());
    cls_ptr->addProperty({"base", "Base"}, &CTextSchemaConfigurationV2::m_base,
                         object_type<CTextSchemaConfiguration>());
    cls_ptr->addProperty(
        {"emission", "Emission"}, &CTextSchemaConfigurationV2::m_emission,
        enum_type<TextSchemaEmission>(
            {{TextSchemaEmission::ALL, {"all", "All"}},
             {TextSchemaEmission::DECLARATIONS_ONLY, {"declarationsOnly", "Declarations Only"}},
             {TextSchemaEmission::LAYOUTS_ONLY, {"layoutsOnly", "Layouts Only"}},
             {TextSchemaEmission::NONE, {"none", "None"}}}));
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
} // namespace lo6rs::serialization
