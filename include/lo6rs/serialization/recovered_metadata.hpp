/** @file
 * @brief Validation of separately captured metadata and required-key accounting.
 */
#pragma once
#include <lo6rs/serialization/recovery_candidates.hpp>

namespace lo6rs::serialization::detail {
inline RecoveredMetadata recover_metadata(const CUnknownPropertySet& definition,
                                          const CUnknownProperty* pProperty, const CFormat& f,
                                          const CContext& c, std::size_t& remaining) {
    RecoveredMetadata result;
    if (!c.m_captureUnknownMetadata)
        return result;
    auto values = c.m_captureUnknownMetadata(definition, pProperty, f);
    if (values.size() > c.m_maxCollection)
        throw CError("metadata entry limit exceeded");
    memory::UnorderedMap<std::string_view, std::size_t> counts;
    for (auto& value : values) {
        if (value.key.size() > c.m_maxString || value.key.size() > remaining)
            throw CError("metadata key limit exceeded");
        remaining -= value.key.size();
        if (value.bytes.size() > c.m_maxString || value.bytes.size() > remaining)
            throw CError("metadata value byte limit exceeded");
        remaining -= value.bytes.size();
        ++counts[value.key];
    }
    const auto target = pProperty ? MetadataTarget::PROPERTY : MetadataTarget::CLASS_DEFINITION;
    auto probe = value_probe_context(c);
    result.reserve(values.size());
    for (auto& value : values) {
        // Resolve duplicate keys before moving/copying their backing strings.
        CRecoveredMetadata entry{value, RecoveredMetadataStatus::UNSUPPORTED_ENCODING,
                                 std::nullopt};
        auto type = metadata_schema().find(value.key, target);
        if (counts.at(value.key) != 1)
            entry.status = RecoveredMetadataStatus::DUPLICATE_KEY;
        else if (!type)
            entry.status = RecoveredMetadataStatus::UNKNOWN_KEY;
        else if (value.m_interpreted.has_value() ||
                 (f.complete_generic_value && f.read_generic && f.write_generic &&
                  value_candidate(*type->type, c.m_maxDepth))) {
            try {
                auto interpreted =
                    value.m_interpreted.has_value()
                        ? value.m_interpreted
                        : decode_generic_candidate(
                              *type->type, parse_generic_value(value.bytes, f, probe), f, probe);
                type->type->validateBoxed(interpreted);
                entry.m_validated =
                    CMetadataValue{value.key, type->type->copyBoxed(interpreted), type->type};
                entry.status = RecoveredMetadataStatus::VALID;
            } catch (const CError&) {
                entry.status = RecoveredMetadataStatus::INVALID_VALUE;
            } catch (const std::invalid_argument&) {
                entry.status = RecoveredMetadataStatus::INVALID_VALUE;
            } catch (const std::out_of_range&) {
                entry.status = RecoveredMetadataStatus::INVALID_VALUE;
            } catch (const memory::bad_any_cast&) {
                entry.status = RecoveredMetadataStatus::INVALID_VALUE;
            } catch (const std::logic_error&) {
                entry.status = RecoveredMetadataStatus::UNSUPPORTED_ENCODING;
            }
        }
        // The independent interpreted value is an input aid, not retained
        // as a second unvalidated native value or owning reference.
        entry.source.m_interpreted.reset();
        result.push_back(std::move(entry));
    }
    return result;
}
inline void account_metadata(memory::Vector<memory::String>& required,
                             const RecoveredMetadata& captured) {
    std::erase_if(required, [&](const auto& key) {
        return find_recovered_metadata(captured, key) != nullptr;
    });
}
} // namespace lo6rs::serialization::detail
