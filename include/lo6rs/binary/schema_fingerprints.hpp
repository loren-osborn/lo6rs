/** @file
 * @brief Canonical fingerprint inputs for class layouts and indexed resource mappings.
 */
#pragma once
#include <lo6rs/binary/layouts.hpp>
#include <lo6rs/stream/checksums.hpp>
#include <lo6rs/failure_reporting.hpp>
#include <lo6rs/formats/byte_io.hpp>
#include <array>
#include <set>
#include <span>
#include <vector>

namespace lo6rs::serialization {
/// Bounds for canonical representation construction, independent of document transport.
struct CSchemaFingerprintLimits {
    std::size_t m_maxBytes = 64u * 1024u * 1024u;
    std::size_t m_maxDepth = 64;
};
namespace fingerprint_detail {
using Status = CResult<std::monostate>;
class CCanonicalBytes {
    std::string m_bytes;
    CSchemaFingerprintLimits m_limits;
    CCallStackDebugContext& m_context;

public:
    CCanonicalBytes(CSchemaFingerprintLimits limits, CCallStackDebugContext& context)
        : m_limits(limits), m_context(context) {}
    Status append(std::string_view bytes) {
        if (bytes.size() > m_limits.m_maxBytes - m_bytes.size() ||
            bytes.size() > m_bytes.max_size() - m_bytes.size())
            LO6RS_FAIL(m_context, CError(ErrorCode::OUTPUT_SIZE_EXCEEDED,
                                         "canonical schema byte limit exceeded"));
        m_bytes.append(bytes);
        return std::monostate{};
    }
    Status count(std::size_t value) {
        const auto n = static_cast<std::uint64_t>(value);
        std::array<char, 8> bytes{};
        for (std::size_t i = 0; i < bytes.size(); ++i)
            bytes[i] = static_cast<char>((n >> (8 * (7 - i))) & 0xffu);
        return append({bytes.data(), bytes.size()});
    }
    Status text(std::string_view value) {
        if (const auto status = count(value.size()); status.encounteredError())
            return status;
        return append(value);
    }
    Status type(const CBinaryTypeLayout& layout, std::size_t depth) {
        if (!depth || layout.m_tag.empty())
            LO6RS_FAIL(m_context, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                         "invalid canonical schema type or depth limit exceeded"));
        if (const auto status = text(layout.m_tag); status.encounteredError())
            return status;
        if (const auto status = count(layout.m_settings.size()); status.encounteredError())
            return status;
        for (const auto& setting : layout.m_settings)
            if (const auto status = text(setting); status.encounteredError())
                return status;
        if (const auto status = count(layout.m_children.size()); status.encounteredError())
            return status;
        for (const auto& child : layout.m_children)
            if (const auto status = type(child, depth - 1); status.encounteredError())
                return status;
        return std::monostate{};
    }
    Status record(std::span<const CBinaryClassLayout> classes, std::size_t index) {
        const auto& cls = classes[index]; // ancestry validation precedes encoding
        CCallStackDebugContext::CFrame frame(m_context,
                                             {"canonical class record", {}, {}, cls.m_name});
        if (const auto status = text(cls.m_name); status.encounteredError())
            return status;
        if (const auto status = text(cls.m_parent ? std::string_view(classes[*cls.m_parent].m_name)
                                                  : std::string_view{});
            status.encounteredError())
            return status;
        if (const auto status = count(cls.m_properties.size()); status.encounteredError())
            return status;
        for (const auto& property : cls.m_properties) {
            CCallStackDebugContext::CFrame property_frame(
                m_context, {"canonical class field", {}, property.m_name});
            if (const auto status = text(property.m_name); status.encounteredError())
                return status;
            if (const auto status = type(property.m_type, m_limits.m_maxDepth);
                status.encounteredError())
                return status;
        }
        return std::monostate{};
    }
    std::string finish() && {
        return std::move(m_bytes);
    }
};
inline CResult<std::vector<std::size_t>> ancestry(std::span<const CBinaryClassLayout> classes,
                                                  std::size_t index,
                                                  CSchemaFingerprintLimits limits,
                                                  CCallStackDebugContext& context) {
    std::vector<std::size_t> chain;
    std::set<std::string_view> names, properties;
    for (auto current = std::optional<std::size_t>(index); current;) {
        if (chain.size() >= limits.m_maxDepth || *current >= classes.size())
            LO6RS_FAIL(context, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                       "canonical class index or inheritance depth exceeded"));
        const auto& cls = classes[*current];
        CCallStackDebugContext::CFrame frame(context,
                                             {"validate canonical class", {}, {}, cls.m_name});
        if (cls.m_name.empty() || !names.insert(cls.m_name).second ||
            (cls.m_parent && *cls.m_parent >= *current))
            LO6RS_FAIL(context, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                       "invalid canonical class identity or parent"));
        for (const auto& property : cls.m_properties)
            if (property.m_name.empty() || !properties.insert(property.m_name).second)
                LO6RS_FAIL(context, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                           "empty or duplicate canonical class property"));
        chain.push_back(*current);
        current = cls.m_parent;
    }
    return chain;
}
inline Status validate_classes(std::span<const CBinaryClassLayout> classes,
                               CSchemaFingerprintLimits limits, CCallStackDebugContext& context) {
    // Every class requires at least three count prefixes, even before names.
    if (classes.size() > limits.m_maxBytes / 24)
        LO6RS_FAIL(context,
                   CError(ErrorCode::OUTPUT_SIZE_EXCEEDED, "canonical schema byte limit exceeded"));
    std::set<std::string_view> names;
    for (std::size_t i = 0; i < classes.size(); ++i) {
        if (!names.insert(classes[i].m_name).second)
            LO6RS_FAIL(context, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                       "duplicate canonical class dictionary identity"));
        if (const auto chain = ancestry(classes, i, limits, context); chain.encounteredError())
            return Status::propagateFailure(chain);
    }
    return std::monostate{};
}
} // namespace fingerprint_detail
/** Canonical ordered class dictionary, including parent names, ordered local
 * fields and recursive type layouts. Not a serialization format: bytes exist
 * solely as a stable v1 fingerprint input. Does not include native bindings,
 * separate dynamic-property type dictionaries, resource catalogs or values.
 */
[[nodiscard]] inline CResult<std::string>
canonical_class_dictionary_impl(std::span<const CBinaryClassLayout> classes,
                                CSchemaFingerprintLimits limits, CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"canonical class dictionary"});
    if (const auto status = fingerprint_detail::validate_classes(classes, limits, context);
        status.encounteredError())
        return CResult<std::string>::propagateFailure(status);
    fingerprint_detail::CCanonicalBytes out(limits, context);
    if (const auto status = out.text("lo6rs.class-dictionary.v1"); status.encounteredError())
        return CResult<std::string>::propagateFailure(status);
    if (const auto status = out.count(classes.size()); status.encounteredError())
        return CResult<std::string>::propagateFailure(status);
    for (std::size_t i = 0; i < classes.size(); ++i)
        if (const auto status = out.record(classes, i); status.encounteredError())
            return CResult<std::string>::propagateFailure(status);
    return std::move(out).finish();
}
/** Canonical description of one class including inherited fields, independent
 * of unrelated classes and their dictionary indices. */
[[nodiscard]] inline CResult<std::string>
canonical_class_description_impl(std::span<const CBinaryClassLayout> classes, std::size_t index,
                                 CSchemaFingerprintLimits limits, CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"canonical class description"});
    const auto chain = fingerprint_detail::ancestry(classes, index, limits, context);
    if (chain.encounteredError())
        return CResult<std::string>::propagateFailure(chain);
    fingerprint_detail::CCanonicalBytes out(limits, context);
    if (const auto status = out.text("lo6rs.class-description.v1"); status.encounteredError())
        return CResult<std::string>::propagateFailure(status);
    if (const auto status = out.count(chain.value().size()); status.encounteredError())
        return CResult<std::string>::propagateFailure(status);
    for (auto i = chain.value().rbegin(); i != chain.value().rend(); ++i)
        if (const auto status = out.record(classes, *i); status.encounteredError())
            return CResult<std::string>::propagateFailure(status);
    return std::move(out).finish();
}
/** Canonical ordered dynamic-property type vocabulary, independent of class
 * descriptions and actual dynamic property values. */
[[nodiscard]] inline CResult<std::string>
canonical_dynamic_vocabulary_impl(std::span<const CBinaryPropertyLayout> types,
                                  CSchemaFingerprintLimits limits,
                                  CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"canonical dynamic vocabulary"});
    if (types.size() > limits.m_maxBytes / 8)
        LO6RS_FAIL(context, CError(ErrorCode::OUTPUT_SIZE_EXCEEDED,
                                   "canonical dynamic vocabulary byte limit exceeded"));
    fingerprint_detail::CCanonicalBytes out(limits, context);
    if (const auto status = out.text("lo6rs.dynamic-vocabulary.v1"); status.encounteredError())
        return CResult<std::string>::propagateFailure(status);
    if (const auto status = out.count(types.size()); status.encounteredError())
        return CResult<std::string>::propagateFailure(status);
    std::set<std::string_view> tags;
    for (const auto& type : types) {
        CCallStackDebugContext::CFrame type_frame(context,
                                                  {"canonical dynamic type", {}, type.m_name});
        if (type.m_name.empty() || !tags.insert(type.m_name).second)
            LO6RS_FAIL(context, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                       "empty or duplicate canonical dynamic type tag"));
        if (const auto status = out.text(type.m_name); status.encounteredError())
            return CResult<std::string>::propagateFailure(status);
        if (const auto status = out.type(type.m_type, limits.m_maxDepth); status.encounteredError())
            return CResult<std::string>::propagateFailure(status);
    }
    return std::move(out).finish();
}
/** Canonical ordered string dictionary, including raw bytes and empty entries.
 * The physical dictionary encoding is deliberately excluded. */
[[nodiscard]] inline CResult<std::string>
canonical_string_dictionary_impl(std::span<const std::string> entries,
                                 CSchemaFingerprintLimits limits, CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"canonical string dictionary"});
    if (entries.size() > limits.m_maxBytes / 8)
        LO6RS_FAIL(context, CError(ErrorCode::OUTPUT_SIZE_EXCEEDED,
                                   "canonical string dictionary byte limit exceeded"));
    fingerprint_detail::CCanonicalBytes out(limits, context);
    if (const auto status = out.text("lo6rs.string-dictionary.v1"); status.encounteredError())
        return CResult<std::string>::propagateFailure(status);
    if (const auto status = out.count(entries.size()); status.encounteredError())
        return CResult<std::string>::propagateFailure(status);
    std::set<std::string_view> unique;
    for (const auto& entry : entries) {
        if (!unique.insert(entry).second)
            LO6RS_FAIL(context, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                       "duplicate canonical string dictionary entry"));
        if (const auto status = out.text(entry); status.encounteredError())
            return CResult<std::string>::propagateFailure(status);
    }
    return std::move(out).finish();
}
/** Canonical ordered resource-index mapping. Absent slots are distinct from
 * present empty names. Entries are stable resource identities, not contents. */
[[nodiscard]] inline CResult<std::string>
canonical_resource_mapping_impl(std::string_view catalog,
                                std::span<const std::optional<std::string>> entries,
                                CSchemaFingerprintLimits limits, CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"canonical resource mapping"});
    if (catalog.empty())
        LO6RS_FAIL(context, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                   "empty canonical resource catalog identity"));
    fingerprint_detail::CCanonicalBytes out(limits, context);
    if (const auto status = out.text("lo6rs.resource-mapping.v1"); status.encounteredError())
        return CResult<std::string>::propagateFailure(status);
    if (const auto status = out.text(catalog); status.encounteredError())
        return CResult<std::string>::propagateFailure(status);
    if (const auto status = out.count(entries.size()); status.encounteredError())
        return CResult<std::string>::propagateFailure(status);
    for (const auto& entry : entries) {
        if (const auto status =
                out.append(entry ? std::string_view("\1", 1) : std::string_view("\0", 1));
            status.encounteredError())
            return CResult<std::string>::propagateFailure(status);
        if (entry)
            if (const auto status = out.text(*entry); status.encounteredError())
                return CResult<std::string>::propagateFailure(status);
    }
    return std::move(out).finish();
}
#if LO6RS_HAS_EXCEPTIONS
// Transitional adapters: preserve the legacy category while all canonical
// validation and encoding use one implementation.
/// @exceptionsonly
inline std::string canonical_class_dictionary(std::span<const CBinaryClassLayout> classes,
                                              CSchemaFingerprintLimits limits = {}) {
    CCallStackDebugContext context;
    return detail::legacy_result_value(canonical_class_dictionary_impl(classes, limits, context));
}
/// @exceptionsonly
inline std::string canonical_class_description(std::span<const CBinaryClassLayout> classes,
                                               std::size_t index,
                                               CSchemaFingerprintLimits limits = {}) {
    CCallStackDebugContext context;
    return detail::legacy_result_value(
        canonical_class_description_impl(classes, index, limits, context));
}
/// @exceptionsonly
inline std::string canonical_dynamic_vocabulary(std::span<const CBinaryPropertyLayout> types,
                                                CSchemaFingerprintLimits limits = {}) {
    CCallStackDebugContext context;
    return detail::legacy_result_value(canonical_dynamic_vocabulary_impl(types, limits, context));
}
/// @exceptionsonly
inline std::string canonical_string_dictionary(std::span<const std::string> entries,
                                               CSchemaFingerprintLimits limits = {}) {
    CCallStackDebugContext context;
    return detail::legacy_result_value(canonical_string_dictionary_impl(entries, limits, context));
}
/// @exceptionsonly
inline std::string canonical_resource_mapping(std::string_view catalog,
                                              std::span<const std::optional<std::string>> entries,
                                              CSchemaFingerprintLimits limits = {}) {
    CCallStackDebugContext context;
    return detail::legacy_result_value(
        canonical_resource_mapping_impl(catalog, entries, limits, context));
}
#endif
} // namespace lo6rs::serialization
