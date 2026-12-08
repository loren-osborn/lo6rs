/** @file
 * @brief Validate a reader-supplied ordered resource mapping in a Binary section.
 */
#pragma once
#include <lo6rs/binary/digest_io.hpp>
#include <lo6rs/binary/schema_fingerprints.hpp>
#include <lo6rs/stream/sections.hpp>

namespace lo6rs::serialization {
/// An absent mapping differs from a present, empty catalog. Missing slots
/// differ from present empty resource identities.
using ResourceMapping = std::vector<std::optional<std::string>>;
using ResourceMappingProvider = std::function<std::optional<ResourceMapping>(const CContext&)>;
namespace binary_detail {
class CResourceMappingDigestSection final : public CStreamSectionComponent {
    std::string m_name, m_catalog;
    std::shared_ptr<const CStreamDigest> m_pDigest;
    ResourceMappingProvider m_provider;
    class CState final : public CStreamSectionState {
        std::string m_catalog;
        std::shared_ptr<const CStreamDigest> m_pDigest;
        ResourceMappingProvider m_provider;
        std::string candidate(const CContext& c) const {
            auto mapping = m_provider(c);
            if (!mapping)
                throw CError("missing external resource mapping: " + m_catalog);
            if (mapping->size() > c.m_maxCollection || m_catalog.size() > c.m_maxString)
                throw CError("external resource mapping limit exceeded");
            for (const auto& entry : *mapping)
                if (entry && entry->size() > c.m_maxString)
                    throw CError("external resource identity limit exceeded");
            return canonical_resource_mapping(m_catalog, *mapping,
                                              {c.m_maxGraphBytes, c.m_maxDepth});
        }
    public:
        CState(std::string catalog, std::shared_ptr<const CStreamDigest> digest_ptr,
               ResourceMappingProvider provider)
            : m_catalog(std::move(catalog)), m_pDigest(std::move(digest_ptr)),
              m_provider(std::move(provider)) {}
        void write(std::ostream& out, const CContext& c, const CStreamStringServices&) override {
            write_digest_evidence(out, *m_pDigest, candidate(c), c);
        }
        void read(std::istream& in, const CContext& c, const CStreamStringServices&) override {
            (void)read_verified_digest(in, *m_pDigest, candidate(c), c);
        }
    };
public:
    CResourceMappingDigestSection(std::string name, std::string catalog,
                                  std::shared_ptr<const CStreamDigest> digest_ptr,
                                  ResourceMappingProvider provider)
        : m_name(std::move(name)), m_catalog(std::move(catalog)),
          m_pDigest(std::move(digest_ptr)), m_provider(std::move(provider)) {
        if (m_name.empty() || m_catalog.empty() || !m_pDigest ||
            m_pDigest->identity().empty() || !m_provider)
            throw CError("invalid resource mapping digest section");
    }
    CStreamSectionSpec specification() const override { return {m_name, {}}; }
    CStreamSectionKnowledge readerKnowledge() const override {
        const CKnowledgeKey key{KnowledgeKind::RESOURCE_MAPPING, m_catalog};
        return {{{key, KnowledgeFidelity::EXACT}}, {}, {}, {key}};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    std::unique_ptr<CStreamSectionState> create(StreamDirection, const CContext&) const override {
        return std::make_unique<CState>(m_catalog, m_pDigest, m_provider);
    }
};
} // namespace binary_detail
/** Create an evidence-only section with an externally agreed catalog scope.
 * The trusted provider supplies the candidate on read and write; the section
 * does not fetch resources, publish mappings or resolve indices. The caller
 * must use the same mapping for any index-based interpretation. Inspection
 * also requires a candidate because all custom section states are decoded.
 */
inline std::shared_ptr<const CStreamSectionComponent> resource_mapping_digest_section(
    std::string name, std::string catalog, std::shared_ptr<const CStreamDigest> digest_ptr,
    ResourceMappingProvider provider) {
    return std::make_shared<const binary_detail::CResourceMappingDigestSection>(
        std::move(name), std::move(catalog), std::move(digest_ptr), std::move(provider));
}
} // namespace lo6rs::serialization
