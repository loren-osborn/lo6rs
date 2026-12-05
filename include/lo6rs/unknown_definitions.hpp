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
// Raw metadata capture belongs to the consumer/format's physical grammar.
// An optional already interpreted value is allowed for a distinct metadata codec;
// its semantic type and constraints still come from the linked schema.
struct CSerializedMetadata {
    memory::String key, bytes;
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
    CSerializedMetadata source;
    RecoveredMetadataStatus status = RecoveredMetadataStatus::UNSUPPORTED_ENCODING;
    std::optional<CMetadataValue> m_validated;
};
using RecoveredMetadata = memory::Vector<CRecoveredMetadata>;
inline const CMetadataValue* find_recovered_metadata(const RecoveredMetadata& entries,
                                                    std::string_view key) noexcept {
    for (auto& entry : entries)
        if (entry.source.key == key && entry.m_validated)
            return &*entry.m_validated;
    return nullptr;
}
/// Read-scoped property evidence, not an authoritative reflected definition.
struct CUnknownProperty {
    memory::String name;
    std::size_t m_observedInstances = 0;
    memory::Vector<memory::String> m_missingRequiredMetadata;
    // A provisional representation candidate, not promoted instance storage.
    std::shared_ptr<const CType> m_pSuggestedType;
    RecoveredMetadata metadata{};
    const CMetadataValue* findMetadata(std::string_view key) const noexcept {
        return find_recovered_metadata(metadata, key);
    }
};
/// Class-qualified observations from one reconstruction population, shared by its instances.
struct CUnknownPropertySet {
    memory::String class_name, format;
    const CClassInfo* m_pNativeClass = nullptr;
    bool m_unresolvedClass = false;
    std::size_t m_instanceCount = 0;
    memory::Vector<CUnknownProperty> properties;
    const CUnknownProperty* find(std::string_view key) const noexcept {
        for (auto& p : properties)
            if (p.name == key)
                return &p;
        return nullptr;
    }
};
/// Unresolved logical class with a compatible native base; not a registry definition.
struct CUnknownClass {
    const std::shared_ptr<const CUnknownPropertySet> definitions;
    const memory::Vector<memory::String> m_missingRequiredMetadata;
    const RecoveredMetadata metadata;
    CUnknownClass(std::shared_ptr<const CUnknownPropertySet> pProperties,
                  memory::Vector<memory::String> missing, RecoveredMetadata captured = {})
        : definitions(std::move(pProperties)), m_missingRequiredMetadata(std::move(missing)),
          metadata(std::move(captured)) {
        if (!definitions || !definitions->m_pNativeClass || !definitions->m_unresolvedClass ||
            definitions->class_name.empty())
            throw std::invalid_argument("invalid unknown class definition");
    }
    const CMetadataValue* findMetadata(std::string_view key) const noexcept {
        return find_recovered_metadata(metadata, key);
    }
    std::string_view name() const noexcept {
        return definitions->class_name;
    }
    const CClassInfo& nativeBase() const noexcept {
        return *definitions->m_pNativeClass;
    }
};
} // namespace lo6rs
