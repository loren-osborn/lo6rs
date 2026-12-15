/** @file
 * @brief Explicit application-selected external schemas for standalone records.
 */
#pragma once
#include <lo6rs/serialization/record_layout.hpp>
#include <lo6rs/stream/checksums.hpp>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace lo6rs::serialization {
/// Scope identifies the schema family; selector is an opaque, nonempty byte
/// string (for example, a version, historical hash or external identifier).
/// Neither field supplies the schema or authorizes a compatibility transition.
struct CExternalRecordSchemaKey {
    std::string m_scope, m_selector;
    bool operator==(const CExternalRecordSchemaKey&) const = default;
};
/// A trusted provider binds actual external description bytes to an executable
/// layout. The description's grammar and its correspondence to the layout are
/// application contracts, not inferred from the bytes by LO6RS.
struct CExternalRecordSchema {
    CExternalRecordSchemaKey m_key;
    std::string m_description;
    std::shared_ptr<const CReflectedRecordLayout> m_pLayout;
};
using CExternalRecordSchemaProvider =
    std::function<std::optional<CExternalRecordSchema>(const CExternalRecordSchemaKey&)>;
/// The host selects the digest algorithm. Its evidence may originate in the
/// document header or another agreed source; it is not an authentication claim.
struct CExternalRecordSchemaVerification {
    std::shared_ptr<const CStreamDigest> m_pDigest;
    CDigestEvidence m_evidence;
};
/** Resolve one explicitly selected schema, without reading the record body.
 * A missing provider/definition, wrong key, failed evidence, incomplete layout,
 * wrong class or incompatible effective profile rejects without fallback.
 * Pass nullopt explicitly for a selector-only format; no digest is then checked.
 * Description bytes must be nonempty and fit the blob/graph budgets. Key and
 * evidence fields fit the string budget. The trusted provider is responsible
 * for bounding its own acquisition/parsing of the external description.
 * The returned snapshot retains the normal layout's ownership and transaction
 * rules. Execution still requires compatible options and validates all values.
 */
inline std::shared_ptr<const CReflectedRecordLayout>
prepare_external_record_schema(const CExternalRecordSchemaKey& key, const CClassInfo& cls,
                               const CExternalRecordSchemaProvider& provider,
                               const std::optional<CExternalRecordSchemaVerification>& verification,
                               const CContext& c) {
    const auto bounded_string = [&](std::string_view value) {
        return !value.empty() && value.size() <= c.limits().m_maxString;
    };
    if (!provider || !bounded_string(key.m_scope) || !bounded_string(key.m_selector))
        throw CLegacyException("invalid external record schema request");
    if (!c.classVisible(cls))
        throw CLegacyException("external record schema class is not visible");
    if (verification &&
        (!verification->m_pDigest || !bounded_string(verification->m_evidence.m_algorithm) ||
         !bounded_string(verification->m_evidence.m_digest) ||
         verification->m_pDigest->identity() != verification->m_evidence.m_algorithm))
        throw CLegacyException("invalid external record schema evidence");
    const auto candidate = provider(key);
    if (!candidate || candidate->m_key != key || !candidate->m_pLayout ||
        candidate->m_description.empty() ||
        candidate->m_description.size() > c.limits().m_maxBlobBytes ||
        candidate->m_description.size() > c.limits().m_maxGraphBytes)
        throw CLegacyException("external record schema unavailable or invalid");
    if (&candidate->m_pLayout->targetClass() != &cls)
        throw CLegacyException("external record schema class mismatch");
    if (verification && verify_digest(*verification->m_pDigest, verification->m_evidence,
                                      candidate->m_description) != DigestVerification::MATCH)
        throw CLegacyException("external record schema evidence mismatch");
    auto plan_ptr = candidate->m_pLayout->prepare();
    plan_ptr->requireEffectiveDefinition(c);
    return plan_ptr;
}
} // namespace lo6rs::serialization
