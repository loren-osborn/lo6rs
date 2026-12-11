/** @file
 * @brief Validation of separately captured metadata and required-key accounting.
 */
#pragma once
#include <lo6rs/serialization/recovery_candidates.hpp>

namespace lo6rs::serialization::detail {
inline RecoveredMetadata recover_metadata(const CUnknownPropertySet& definition,
                                          const CUnknownProperty* property_ptr, const CFormat& f,
                                          const CContext& c, std::size_t& remaining) {
    RecoveredMetadata result;
    if (!c.policy().m_captureUnknownMetadata)
        return result;
    auto values = c.policy().m_captureUnknownMetadata(definition, property_ptr, f);
    if (values.size() > c.limits().m_maxCollection)
        throw CError("metadata entry limit exceeded");
    memory::UnorderedMap<std::string_view, std::size_t> counts;
    for (auto& value : values) {
        if (value.m_key.size() > c.limits().m_maxString || value.m_key.size() > remaining)
            throw CError("metadata key limit exceeded");
        remaining -= value.m_key.size();
        if (value.m_bytes.size() > c.limits().m_maxString || value.m_bytes.size() > remaining)
            throw CError("metadata value byte limit exceeded");
        remaining -= value.m_bytes.size();
        ++counts[value.m_key];
    }
    const auto target = property_ptr ? MetadataTarget::PROPERTY : MetadataTarget::CLASS_DEFINITION;
    auto probe = value_probe_context(c);
    result.reserve(values.size());
    for (auto& value : values) {
        // Resolve duplicate keys before moving/copying their backing strings.
        CRecoveredMetadata entry{value, RecoveredMetadataStatus::UNSUPPORTED_ENCODING,
                                 std::nullopt};
        auto type_ptr = metadata_schema().find(value.m_key, target);
        if (counts.at(value.m_key) != 1)
            entry.m_status = RecoveredMetadataStatus::DUPLICATE_KEY;
        else if (!type_ptr)
            entry.m_status = RecoveredMetadataStatus::UNKNOWN_KEY;
        else if (value.m_interpreted.has_value() ||
                 (f.m_pCompleteGenericValue && f.m_pReadGeneric && f.m_pWriteGeneric &&
                  value_candidate(*type_ptr->m_pType, c.limits().m_maxDepth))) {
            try {
                auto interpreted =
                    value.m_interpreted.has_value()
                        ? value.m_interpreted
                        : decode_generic_candidate(*type_ptr->m_pType,
                                                   parse_generic_value(value.m_bytes, f, probe), f,
                                                   probe);
                type_ptr->m_pType->validateBoxed(interpreted);
                entry.m_validated = CMetadataValue{
                    value.m_key, type_ptr->m_pType->copyBoxed(interpreted), type_ptr->m_pType};
                entry.m_status = RecoveredMetadataStatus::VALID;
            } catch (const CError&) {
                entry.m_status = RecoveredMetadataStatus::INVALID_VALUE;
            } catch (const std::invalid_argument&) {
                entry.m_status = RecoveredMetadataStatus::INVALID_VALUE;
            } catch (const std::out_of_range&) {
                entry.m_status = RecoveredMetadataStatus::INVALID_VALUE;
            } catch (const memory::bad_any_cast&) {
                entry.m_status = RecoveredMetadataStatus::INVALID_VALUE;
            } catch (const std::logic_error&) {
                entry.m_status = RecoveredMetadataStatus::UNSUPPORTED_ENCODING;
            }
        }
        // The independent interpreted value is an input aid, not retained
        // as a second unvalidated native value or owning reference.
        entry.m_source.m_interpreted.reset();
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
