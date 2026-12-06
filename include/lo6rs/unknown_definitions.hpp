/** @file
 * @brief Lossless evidence and metadata for classes/properties unknown at read time.
 */
#pragma once
#include <lo6rs/metadata_contract.hpp>
#include <optional>
#include <stdexcept>

namespace lo6rs {
class CClassInfo;
class CType;
class CProperty;
// Raw metadata capture belongs to the consumer/format's physical grammar.
// An optional already interpreted value is allowed for a distinct metadata codec;
// its semantic type and constraints still come from the linked schema.
struct CSerializedMetadata {
    memory::String m_key, m_bytes;
    memory::any m_interpreted{};
};
enum class RecoveredMetadataStatus {
    VALID,
    UNKNOWN_KEY,
    DUPLICATE_KEY,
    INVALID_VALUE,
    UNSUPPORTED_ENCODING
};
struct CRecoveredMetadata {
    CSerializedMetadata m_source;
    RecoveredMetadataStatus m_status = RecoveredMetadataStatus::UNSUPPORTED_ENCODING;
    std::optional<CMetadataValue> m_validated;
};
using RecoveredMetadata = memory::Vector<CRecoveredMetadata>;
inline const CMetadataValue* find_recovered_metadata(const RecoveredMetadata& entries,
                                                     std::string_view key) noexcept {
    for (auto& entry : entries)
        if (entry.m_source.m_key == key && entry.m_validated)
            return &*entry.m_validated;
    return nullptr;
}
/// Read-scoped property evidence, not an authoritative reflected definition.
struct CUnknownProperty {
    memory::String m_name;
    std::size_t m_observedInstances = 0;
    memory::Vector<memory::String> m_missingRequiredMetadata;
    // A provisional representation candidate, not promoted instance storage.
    std::shared_ptr<const CType> m_pSuggestedType;
    RecoveredMetadata m_metadata{};
    // Contextual discoveries are optional by instance. These alternatives
    // describe only observed representations, not a new native member layout.
    const CProperty* m_pOverriddenNative = nullptr;
    memory::Vector<std::shared_ptr<const CType>> m_alternateTypes{};
    bool m_bOpaqueObserved = false;
    const CMetadataValue* findMetadata(std::string_view key) const noexcept {
        return find_recovered_metadata(m_metadata, key);
    }
};
/// Class-qualified observations from one reconstruction population, shared by its instances.
struct CUnknownPropertySet {
    memory::String m_className, m_format;
    const CClassInfo* m_pNativeClass = nullptr;
    std::shared_ptr<const CClassInfo> m_pContextClassOwner{};
    bool m_bUnresolvedClass = false;
    std::size_t m_instanceCount = 0;
    memory::Vector<CUnknownProperty> m_properties;
    const CUnknownProperty* find(std::string_view key) const noexcept {
        for (auto& p : m_properties)
            if (p.m_name == key)
                return &p;
        return nullptr;
    }
};
/// Unresolved logical class with a compatible native base; not a registry definition.
struct CUnknownClass {
    const std::shared_ptr<const CUnknownPropertySet> m_pDefinitions;
    const memory::Vector<memory::String> m_missingRequiredMetadata;
    const RecoveredMetadata m_metadata;
    CUnknownClass(std::shared_ptr<const CUnknownPropertySet> properties_ptr,
                  memory::Vector<memory::String> missing, RecoveredMetadata captured = {})
        : m_pDefinitions(std::move(properties_ptr)), m_missingRequiredMetadata(std::move(missing)),
          m_metadata(std::move(captured)) {
        if (!m_pDefinitions || !m_pDefinitions->m_pNativeClass ||
            !m_pDefinitions->m_bUnresolvedClass || m_pDefinitions->m_className.empty())
            throw std::invalid_argument("invalid unknown class definition");
    }
    const CMetadataValue* findMetadata(std::string_view key) const noexcept {
        return find_recovered_metadata(m_metadata, key);
    }
    std::string_view name() const noexcept {
        return m_pDefinitions->m_className;
    }
    const CClassInfo& nativeBase() const noexcept {
        return *m_pDefinitions->m_pNativeClass;
    }
};
} // namespace lo6rs
