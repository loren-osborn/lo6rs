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
    memory::any interpreted{};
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
    std::optional<CMetadataValue> validated;
};
using RecoveredMetadata = memory::Vector<CRecoveredMetadata>;
inline const CMetadataValue* find_recovered_metadata(const RecoveredMetadata& entries,
                                                    std::string_view key) noexcept {
    for (auto& entry : entries)
        if (entry.source.key == key && entry.validated)
            return &*entry.validated;
    return nullptr;
}
/// Read-scoped property evidence, not an authoritative reflected definition.
struct CUnknownProperty {
    memory::String name;
    std::size_t observed_instances = 0;
    memory::Vector<memory::String> missing_required_metadata;
    // A provisional representation candidate, not promoted instance storage.
    std::shared_ptr<const CType> suggested_type;
    RecoveredMetadata metadata{};
    const CMetadataValue* findMetadata(std::string_view key) const noexcept {
        return find_recovered_metadata(metadata, key);
    }
};
/// Class-qualified observations from one reconstruction population, shared by its instances.
struct CUnknownPropertySet {
    memory::String class_name, format;
    const CClassInfo* native_class = nullptr;
    bool unresolved_class = false;
    std::size_t instance_count = 0;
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
    const memory::Vector<memory::String> missing_required_metadata;
    const RecoveredMetadata metadata;
    CUnknownClass(std::shared_ptr<const CUnknownPropertySet> pProperties,
                  memory::Vector<memory::String> missing, RecoveredMetadata captured = {})
        : definitions(std::move(pProperties)), missing_required_metadata(std::move(missing)),
          metadata(std::move(captured)) {
        if (!definitions || !definitions->native_class || !definitions->unresolved_class ||
            definitions->class_name.empty())
            throw std::invalid_argument("invalid unknown class definition");
    }
    const CMetadataValue* findMetadata(std::string_view key) const noexcept {
        return find_recovered_metadata(metadata, key);
    }
    std::string_view name() const noexcept {
        return definitions->class_name;
    }
    const CClassInfo& native_base() const noexcept {
        return *definitions->native_class;
    }
};
} // namespace lo6rs
