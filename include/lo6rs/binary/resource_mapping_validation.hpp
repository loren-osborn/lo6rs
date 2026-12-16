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
/** Immutable ordered mapping for indexed references. Code zero denotes null;
 * other codes are the zero-based mapping slot plus one. Absent slots cannot
 * be referenced, and present identities must be nonempty and unique.
 * The same owned snapshot supplies both digest input and index interpretation.
 */
class CResourceIndexMapping {
    ResourceMapping m_entries;
    memory::Map<std::string, std::size_t, std::less<>> m_codes;
    std::string m_fingerprintInput;

public:
    CResourceIndexMapping(std::string_view catalog, ResourceMapping entries, const CContext& c)
        : m_entries(std::move(entries)) {
        if (catalog.size() > c.limits().m_maxString ||
            m_entries.size() > c.limits().m_maxCollection || m_entries.size() > UINT32_MAX)
            throw CLegacyException("indexed resource mapping limit exceeded");
        for (const auto& entry : m_entries)
            if (entry && (entry->empty() || entry->size() > c.limits().m_maxString))
                throw CLegacyException("invalid indexed resource identity");
        m_fingerprintInput = canonical_resource_mapping(
            catalog, m_entries, {c.limits().m_maxGraphBytes, c.limits().m_maxDepth});
        for (std::size_t i = 0; i < m_entries.size(); ++i)
            if (m_entries[i] && !m_codes.emplace(*m_entries[i], i + 1).second)
                throw CLegacyException("duplicate indexed resource identity");
    }
    /// Empty name is the null reference, never a present mapping entry.
    CResult<std::size_t> codeForImpl(std::string_view name, CCallStackDebugContext& ctx) const {
        if (name.empty())
            return std::size_t{0};
        auto found = m_codes.find(name);
        if (found == m_codes.end())
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION,
                                   "resource identity absent from indexed mapping"));
        return found->second;
    }
    /// Returned view borrows this immutable snapshot.
    CResult<std::string_view> nameForImpl(std::size_t code, CCallStackDebugContext& ctx) const {
        if (!code)
            return std::string_view{};
        if (code > m_entries.size() || !m_entries[code - 1])
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION,
                                   "invalid indexed resource reference"));
        return std::string_view(*m_entries[code - 1]);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    std::size_t codeFor(std::string_view name) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(codeForImpl(name, ctx));
    }
    /// @exceptionsonly
    std::string_view nameFor(std::size_t code) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(nameForImpl(code, ctx));
    }
#endif
    const std::string& fingerprintInput() const noexcept {
        return m_fingerprintInput;
    }
};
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
                throw CLegacyException("missing external resource mapping: " + m_catalog);
            if (mapping->size() > c.limits().m_maxCollection ||
                m_catalog.size() > c.limits().m_maxString)
                throw CLegacyException("external resource mapping limit exceeded");
            for (const auto& entry : *mapping)
                if (entry && entry->size() > c.limits().m_maxString)
                    throw CLegacyException("external resource identity limit exceeded");
            return canonical_resource_mapping(m_catalog, *mapping,
                                              {c.limits().m_maxGraphBytes, c.limits().m_maxDepth});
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
        : m_name(std::move(name)), m_catalog(std::move(catalog)), m_pDigest(std::move(digest_ptr)),
          m_provider(std::move(provider)) {
        if (m_name.empty() || m_catalog.empty() || !m_pDigest || m_pDigest->identity().empty() ||
            !m_provider)
            throw CLegacyException("invalid resource mapping digest section");
    }
    CStreamSectionSpec specification() const override {
        return {m_name, {}};
    }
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
/// An indexed section owns the mapping for the entire operation, including
/// the object traversal that precedes writer-side section finalization.
class CIndexedResourceMappingSection final : public CStreamSectionComponent {
    std::string m_name, m_catalog;
    std::shared_ptr<const CStreamDigest> m_pDigest;
    ResourceMappingProvider m_provider;
    class CState final : public CStreamSectionState {
        std::string m_catalog;
        std::shared_ptr<const CStreamDigest> m_pDigest;
        ResourceMappingProvider m_provider;
        std::optional<CResourceIndexMapping> m_mapping;
        CResourceIndexMapping sample(const CContext& c) const {
            auto candidate = m_provider(c);
            if (!candidate)
                throw CLegacyException("missing external resource mapping: " + m_catalog);
            return CResourceIndexMapping(m_catalog, std::move(*candidate), c);
        }
        const CResourceIndexMapping& mapping() const {
            if (!m_mapping)
                throw CLegacyException("indexed resource mapping not yet available");
            return *m_mapping;
        }

    public:
        CState(std::string catalog, std::shared_ptr<const CStreamDigest> digest_ptr,
               ResourceMappingProvider provider, StreamDirection direction, const CContext& c)
            : m_catalog(std::move(catalog)), m_pDigest(std::move(digest_ptr)),
              m_provider(std::move(provider)) {
            if (direction == StreamDirection::WRITE)
                m_mapping.emplace(sample(c));
        }
        void write(std::ostream& out, const CContext& c, const CStreamStringServices&) override {
            write_digest_evidence(out, *m_pDigest, mapping().fingerprintInput(), c);
        }
        void read(std::istream& in, const CContext& c, const CStreamStringServices&) override {
            auto candidate = sample(c);
            (void)read_verified_digest(in, *m_pDigest, candidate.fingerprintInput(), c);
            m_mapping.emplace(std::move(candidate));
        }
        CResult<std::size_t> resourceCodeImpl(std::string_view name,
                                              CCallStackDebugContext& ctx) const override {
            if (!m_mapping)
                LO6RS_FAIL(ctx, CError("indexed resource mapping not yet available"));
            return m_mapping->codeForImpl(name, ctx);
        }
        CResult<std::string> resourceNameImpl(std::size_t code,
                                              CCallStackDebugContext& ctx) const override {
            if (!m_mapping)
                LO6RS_FAIL(ctx, CError("indexed resource mapping not yet available"));
            const auto name = m_mapping->nameForImpl(code, ctx);
            if (name.encounteredError())
                return CResult<std::string>::propagateFailure(name);
            return std::string(name.value());
        }
#if LO6RS_HAS_EXCEPTIONS
        /// @exceptionsonly
        std::size_t resourceCode(std::string_view name) const override {
            CCallStackDebugContext ctx;
            return detail::legacy_result_value(resourceCodeImpl(name, ctx));
        }
        /// @exceptionsonly
        std::string resourceName(std::size_t code) const override {
            CCallStackDebugContext ctx;
            return detail::legacy_result_value(resourceNameImpl(code, ctx));
        }
#endif
    };

public:
private:
    CIndexedResourceMappingSection(std::string name, std::string catalog,
                                   std::shared_ptr<const CStreamDigest> digest_ptr,
                                   ResourceMappingProvider provider)
        : m_name(std::move(name)), m_catalog(std::move(catalog)), m_pDigest(std::move(digest_ptr)),
          m_provider(std::move(provider)) {}

public:
    static CResult<std::shared_ptr<const CStreamSectionComponent>>
    createImpl(std::string name, std::string catalog,
               std::shared_ptr<const CStreamDigest> digest_ptr, ResourceMappingProvider provider,
               CCallStackDebugContext& ctx) {
        if (name.empty() || catalog.empty() || !digest_ptr || digest_ptr->identity().empty() ||
            !provider)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                   "invalid indexed resource mapping section"));
        return std::shared_ptr<const CStreamSectionComponent>(new CIndexedResourceMappingSection(
            std::move(name), std::move(catalog), std::move(digest_ptr), std::move(provider)));
    }
    CStreamSectionSpec specification() const override {
        return {m_name, {}};
    }
    std::string_view indexedResourceCatalog() const noexcept override {
        return m_catalog;
    }
    CStreamSectionKnowledge readerKnowledge() const override {
        const CKnowledgeKey key{KnowledgeKind::RESOURCE_MAPPING, m_catalog};
        return {{{key, KnowledgeFidelity::EXACT}}, {}, {}, {key}};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    std::unique_ptr<CStreamSectionState> create(StreamDirection direction,
                                                const CContext& c) const override {
        return std::make_unique<CState>(m_catalog, m_pDigest, m_provider, direction, c);
    }
};
} // namespace binary_detail
/** Create an evidence-only section with an externally agreed catalog scope.
 * The trusted provider supplies the candidate on read and write; the section
 * does not fetch resources, publish mappings or resolve indices. The caller
 * must use the same mapping for any index-based interpretation. Inspection
 * also requires a candidate because all custom section states are decoded.
 */
inline std::shared_ptr<const CStreamSectionComponent>
resource_mapping_digest_section(std::string name, std::string catalog,
                                std::shared_ptr<const CStreamDigest> digest_ptr,
                                ResourceMappingProvider provider) {
    return std::make_shared<const binary_detail::CResourceMappingDigestSection>(
        std::move(name), std::move(catalog), std::move(digest_ptr), std::move(provider));
}
/** Create a verified indexed resource section for an agreed Binary revision > 3.
 * The catalog identity is its programmatic list name. Mapping entries use the
 * selected native resource-name domain; zero encodes null, other codes select
 * slot + 1 using the document index codec. The host supplies one snapshot per
 * operation; a reader validates it before any object references are decoded.
 * The decoded name is resolved in the reader's existing native catalog. This
 * does not install or load resources, nor change native catalog slot numbers.
 */
[[nodiscard]] inline CResult<std::shared_ptr<const CStreamSectionComponent>>
tryIndexedResourceMappingSection(std::string name, std::string catalog,
                                 std::shared_ptr<const CStreamDigest> digest_ptr,
                                 ResourceMappingProvider provider) {
    CCallStackDebugContext ctx;
    return binary_detail::CIndexedResourceMappingSection::createImpl(
        std::move(name), std::move(catalog), std::move(digest_ptr), std::move(provider), ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::shared_ptr<const CStreamSectionComponent>
indexed_resource_mapping_section(std::string name, std::string catalog,
                                 std::shared_ptr<const CStreamDigest> digest_ptr,
                                 ResourceMappingProvider provider) {
    return detail::legacy_result_value(tryIndexedResourceMappingSection(
        std::move(name), std::move(catalog), std::move(digest_ptr), std::move(provider)));
}
#endif

} // namespace lo6rs::serialization
