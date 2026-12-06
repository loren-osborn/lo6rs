/** @file
 * @brief Application-linked typed metadata vocabulary and immutable schema.
 */
#pragma once
#include <lo6rs/memory.hpp>
#include <lo6rs/memory/any.hpp>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

namespace lo6rs {
/// Programmatic identifier and canonical human-readable spelling; neither is translated.
struct CName {
    memory::String m_programmatic, m_human;
    bool operator==(const CName&) const = default;
    CName(std::string_view p, std::string_view h) : m_programmatic(p), m_human(h) {
        validate();
    }
    // Deterministic ASCII camel-case label; explicit two-name declarations
    // remain unchanged, including acronyms and historical spellings.
    CName(std::string_view p) : m_programmatic(p) {
        for (std::size_t i = 0; i < p.size(); ++i) {
            char c = p[i];
            if (i && c >= 'A' && c <= 'Z')
                m_human.push_back(' ');
            if (!i && c >= 'a' && c <= 'z')
                c = static_cast<char>(c - 'a' + 'A');
            m_human.push_back(c);
        }
        validate();
    }
    // A Name is a mutable value until published by a registry or descriptor.
    void validate() const {
        if (m_programmatic.empty() || m_human.empty())
            throw std::invalid_argument("empty reflection name");
    }
};
class CType;
using TypePtr = std::shared_ptr<const CType>;
enum class MetadataTarget { CLASS_DEFINITION, PROPERTY, BOTH };
inline bool metadata_applies(MetadataTarget declared, MetadataTarget target) noexcept {
    return declared == MetadataTarget::BOTH || declared == target;
}
struct CMetadataDefinition {
    CName m_name;
    MetadataTarget m_target;
    TypePtr m_pType;
    bool m_bRequired = false;
};
/// Definition-level metadata vocabulary; validates names, types and target domains.
class CMetadataSchema {
    memory::Vector<CMetadataDefinition> m_definitions;

public:
    CMetadataSchema() = default;
    CMetadataSchema(std::initializer_list<CMetadataDefinition> definitions) {
        for (const auto& definition : definitions) {
            definition.m_name.validate();
            if (!definition.m_pType || (definition.m_target != MetadataTarget::CLASS_DEFINITION &&
                                        definition.m_target != MetadataTarget::PROPERTY &&
                                        definition.m_target != MetadataTarget::BOTH))
                throw std::invalid_argument("invalid metadata definition: " +
                                            std::string(definition.m_name.m_programmatic));
            for (const auto& existing : m_definitions)
                if ((metadata_applies(existing.m_target, definition.m_target) ||
                     metadata_applies(definition.m_target, existing.m_target)) &&
                    (existing.m_name.m_programmatic == definition.m_name.m_programmatic ||
                     existing.m_name.m_human == definition.m_name.m_human))
                    throw std::invalid_argument("duplicate metadata definition: " +
                                                std::string(definition.m_name.m_programmatic));
            m_definitions.push_back(definition);
        }
    }
    const auto& definitions() const noexcept {
        return m_definitions;
    }
    const CMetadataDefinition* find(std::string_view key, MetadataTarget target) const noexcept {
        for (const auto& definition : m_definitions)
            if (metadata_applies(definition.m_target, target) &&
                definition.m_name.m_programmatic == key)
                return &definition;
        return nullptr;
    }
};
/// Exactly one definition supplied by the final application. It must return an
/// immutable, first-use schema with a lifetime spanning class registration/use.
const CMetadataSchema& application_metadata_schema();
inline const CMetadataSchema& metadata_schema() {
    static const auto& schema = application_metadata_schema();
    return schema;
}
struct CMetadataValue {
    memory::String m_key;
    memory::any m_value;
    TypePtr m_pType; // Bound to the schema on successful validation.
};
using MetadataValues = memory::Vector<CMetadataValue>;
inline const CMetadataValue* find_metadata_value(const MetadataValues& values,
                                                 std::string_view key) noexcept {
    for (const auto& value : values)
        if (value.m_key == key)
            return &value;
    return nullptr;
}
inline const CMetadataValue& require_metadata_value(const MetadataValues& values,
                                                    std::string_view key) {
    if (auto value_ptr = find_metadata_value(values, key))
        return *value_ptr;
    throw std::out_of_range("absent metadata: " + std::string(key));
}
inline void append_metadata(MetadataValues& values, std::string_view key, memory::any value,
                            std::string_view owner) {
    if (key.empty() || find_metadata_value(values, key))
        throw std::invalid_argument(std::string(owner) + " metadata '" + std::string(key) +
                                    "': empty or duplicate key");
    values.push_back({memory::String(key), std::move(value), {}});
}
} // namespace lo6rs
#define LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()                                                       \
    const ::lo6rs::CMetadataSchema& lo6rs::application_metadata_schema() {                         \
        static const ::lo6rs::CMetadataSchema schema;                                              \
        return schema;                                                                             \
    }
