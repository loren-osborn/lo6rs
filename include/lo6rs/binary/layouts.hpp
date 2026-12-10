/** @file
 * @brief Semantic class/type layouts and inspected document metadata.
 */
#pragma once
#include <lo6rs/memory.hpp>
#include <lo6rs/stream/checksums.hpp>
#include <array>
#include <functional>
#include <string_view>
#include <optional>
#include <string>
#include <span>

namespace lo6rs::serialization {
/// Semantic wire shape, not native memory layout or RTTI. Custom descriptors
/// must supply a stable shape identifier and parameters for their own codecs.
struct CBinaryTypeLayout {
    std::string m_tag;
    memory::Vector<std::string> m_settings;
    memory::Vector<CBinaryTypeLayout> m_children;
    bool operator==(const CBinaryTypeLayout&) const = default;
};
struct CBinaryPropertyLayout {
    std::string m_name;
    CBinaryTypeLayout m_type;
    bool operator==(const CBinaryPropertyLayout&) const = default;
};
/// Parent-first class entry with only locally declared serialized properties.
struct CBinaryClassLayout {
    std::string m_name;
    std::optional<std::size_t> m_parent;
    memory::Vector<CBinaryPropertyLayout> m_properties;
};
/// Borrowed, flattened ordered physical schemas for one reconcilable class.
/// Both spans include inherited fields. Approval never overrides hard format,
/// identity, framing, recovery, or validation constraints.
struct CBinarySchemaMismatch {
    std::string_view m_className;
    std::span<const CBinaryPropertyLayout> m_stored;
    std::span<const CBinaryPropertyLayout> m_expected;
};
/// External version evidence. The application may attest that the stored
/// version uses the already selected layout; LO6RS cannot infer that fact.
struct CBinaryVersionMismatch {
    std::string_view m_className;
    std::uint32_t m_stored;
    std::uint32_t m_expected;
};
/** Independently owned physical buffers from one sectioned Binary document.
 * Header bytes describe the ordinary concatenated representation. Named blobs
 * can be stored or transferred independently; the prepared profile determines
 * their physical ordering. This is not a self-describing file-location manifest.
 */
struct CBinarySectionBuffers {
    std::string m_header;
    memory::Map<std::string, std::string, std::less<>> m_sections;
};
/// Trusted host callback selecting a named physical section of the exact requested extent.
/// Missing data is nullopt; an empty string is a valid zero-byte section. No path is implicit.
using BinarySectionSource =
    std::function<std::optional<std::string>(std::string_view, std::size_t)>;
/** Host-owned single-publication transaction for independently stored sections.
 * Stage methods must not change the published document. Commit must either
 * publish the complete snapshot or fail without changing the prior snapshot.
 * Rollback must discard private staging, including after a failed commit, and
 * must not throw. Views are borrowed only for the duration of each call.
 * Atomicity across actual files is the destination implementation's contract,
 * not a guarantee supplied by ordinary stream writes.
 */
class CBinarySectionDestination {
public:
    virtual ~CBinarySectionDestination() = default;
    virtual void stageHeader(std::string_view bytes) = 0;
    virtual void stageSection(std::string_view name, std::string_view bytes) = 0;
    virtual void commit() = 0;
    virtual void rollback() noexcept = 0;
};
/// Inspected dictionaries and physical section offsets; no native objects are created.
struct CBinaryDocumentInfo {
    memory::Vector<std::string> m_strings;
    memory::Vector<CBinaryClassLayout> m_classes;
    memory::Vector<CBinaryPropertyLayout> m_dynamicTypes;
    std::array<std::uint64_t, 3> m_sectionOffsets{};
    memory::Map<std::string, std::uint64_t> m_extraSectionOffsets;
    std::uint64_t m_size{};
    /// Present only after successful external string mapping verification.
    std::optional<CDigestEvidence> m_stringDictionaryEvidence;
    /// Present only after successful embedded or externally supplied class dictionary verification.
    std::optional<CDigestEvidence> m_classDictionaryEvidence;
    /// Present only after successful embedded dynamic vocabulary verification.
    std::optional<CDigestEvidence> m_dynamicVocabularyEvidence;
    /// Verified per-class evidence, keyed by serialized class identity.
    memory::Map<std::string, CDigestEvidence> m_classDescriptionEvidence;
    /// External candidate evidence collected without consulting native bindings.
    memory::Map<std::string, CDigestEvidence> m_unverifiedClassDescriptionEvidence;
};
} // namespace lo6rs::serialization
