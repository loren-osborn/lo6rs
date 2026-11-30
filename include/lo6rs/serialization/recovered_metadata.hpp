/** @file
 * @brief Validation of separately captured metadata and required-key accounting.
 */
#pragma once
#include <lo6rs/serialization/recovery_candidates.hpp>

namespace lo6rs::serialization::detail {
inline RecoveredMetadata recover_metadata(const CUnknownPropertySet& definition,
                                          const CUnknownProperty* property, const Format& f,
                                          const Context& c, std::size_t& remaining) {
    RecoveredMetadata result;
    if (!c.capture_unknown_metadata)
        return result;
    auto values = c.capture_unknown_metadata(definition, property, f);
    if (values.size() > c.max_collection)
        throw Error("metadata entry limit exceeded");
    memory::UnorderedMap<std::string_view, std::size_t> counts;
    for (auto& value : values) {
        if (value.key.size() > c.max_string || value.key.size() > remaining)
            throw Error("metadata key limit exceeded");
        remaining -= value.key.size();
        if (value.bytes.size() > c.max_string || value.bytes.size() > remaining)
            throw Error("metadata value byte limit exceeded");
        remaining -= value.bytes.size();
        ++counts[value.key];
    }
    const auto target = property ? MetadataTarget::property : MetadataTarget::class_definition;
    auto probe = value_probe_context(c);
    result.reserve(values.size());
    for (auto& value : values) {
        // Resolve duplicate keys before moving/copying their backing strings.
        CRecoveredMetadata entry{value, RecoveredMetadataStatus::unsupported_encoding,
                                 std::nullopt};
        auto type = metadata_schema().find(value.key, target);
        if (counts.at(value.key) != 1)
            entry.status = RecoveredMetadataStatus::duplicate_key;
        else if (!type)
            entry.status = RecoveredMetadataStatus::unknown_key;
        else if (value.interpreted.has_value() ||
                 (f.complete_generic_value && f.read_generic && f.write_generic &&
                  value_candidate(*type->type, c.max_depth))) {
            try {
                auto interpreted =
                    value.interpreted.has_value()
                        ? value.interpreted
                        : decode_generic_candidate(*type->type,
                                                   parse_generic_value(value.bytes, f, probe),
                                                   f, probe);
                type->type->validate_boxed(interpreted);
                entry.validated =
                    MetadataValue{value.key, type->type->copy_boxed(interpreted), type->type};
                entry.status = RecoveredMetadataStatus::valid;
            } catch (const Error&) {
                entry.status = RecoveredMetadataStatus::invalid_value;
            } catch (const std::invalid_argument&) {
                entry.status = RecoveredMetadataStatus::invalid_value;
            } catch (const std::out_of_range&) {
                entry.status = RecoveredMetadataStatus::invalid_value;
            } catch (const std::bad_any_cast&) {
                entry.status = RecoveredMetadataStatus::invalid_value;
            } catch (const std::logic_error&) {
                entry.status = RecoveredMetadataStatus::unsupported_encoding;
            }
        }
        // The independent interpreted value is an input aid, not retained
        // as a second unvalidated native value or owning reference.
        entry.source.interpreted.reset();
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
