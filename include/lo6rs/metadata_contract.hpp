/** @file
 * @brief Application-linked typed metadata vocabulary and immutable schema.
 */
#pragma once
#include <lo6rs/failure_reporting.hpp>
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

private:
    struct CUnchecked {};
    CName(CUnchecked, std::string_view p, std::string_view h) : m_programmatic(p), m_human(h) {}
    CName(CUnchecked, std::string_view p) : m_programmatic(p) {
        for (std::size_t i = 0; i < p.size(); ++i) {
            char c = p[i];
            if (i && c >= 'A' && c <= 'Z')
                m_human.push_back(' ');
            if (!i && c >= 'a' && c <= 'z')
                c = static_cast<char>(c - 'a' + 'A');
            m_human.push_back(c);
        }
    }
    static CResult<CName> createImpl(CName name, CCallStackDebugContext& context) {
        auto status = name.validateImpl(context);
        if (status.encounteredError())
            return CResult<CName>::propagateFailure(status);
        return name;
    }
    friend class CMetadataSchema;
    [[nodiscard]] bool valid() const noexcept {
        return !m_programmatic.empty() && !m_human.empty();
    }

public:
    CResult<std::monostate> validateImpl(CCallStackDebugContext& context) const {
        if (!valid())
            LO6RS_FAIL(context,
                       CError(ErrorCode::INVALID_REFLECTION_NAME, "empty reflection name"));
        return std::monostate{};
    }

    /// Legacy declaration constructors. Dynamic input should use tryCreate.
    /// Until callers are migrated, retain the old exception category when the
    /// compiler supports it. Without exceptions, invalid declarations terminate.
    CName(std::string_view p, std::string_view h) : CName(CUnchecked{}, p, h) {
        validate();
    }
    CName(std::string_view p) : CName(CUnchecked{}, p) {
        validate();
    }
    [[nodiscard]] static CResult<CName> tryCreate(std::string_view p, std::string_view h) {
        CCallStackDebugContext context;
        return createImpl(CName(CUnchecked{}, p, h), context);
    }
    [[nodiscard]] static CResult<CName> tryCreate(std::string_view p) {
        CCallStackDebugContext context;
        return createImpl(CName(CUnchecked{}, p), context);
    }
    [[nodiscard]] CResult<std::monostate> tryValidate() const {
        CCallStackDebugContext context;
        return validateImpl(context);
    }
#if LO6RS_ENABLE_EXCEPTIONS
    /// @throwingoptin
    [[nodiscard]] static CName create(std::string_view p, std::string_view h) {
        CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
        return detail::take_fresh_success(createImpl(CName(CUnchecked{}, p, h), context));
    }
    /// @throwingoptin
    [[nodiscard]] static CName create(std::string_view p) {
        CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
        return detail::take_fresh_success(createImpl(CName(CUnchecked{}, p), context));
    }
#endif
    // A Name is mutable until published. This legacy precondition check is
    // not the result API for untrusted data.
    void validate() const {
        if (!valid()) {
#if LO6RS_HAS_EXCEPTIONS
            throw std::invalid_argument("empty reflection name");
#else
            std::terminate();
#endif
        }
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

    static CResult<CMetadataSchema>
    createImpl(std::initializer_list<CMetadataDefinition> definitions,
               CCallStackDebugContext& context) {
        CMetadataSchema schema;
        CCallStackDebugContext::CFrame frame(context, {"metadata schema"});
        for (const auto& definition : definitions) {
            auto name = definition.m_name.validateImpl(context);
            if (name.encounteredError())
                return CResult<CMetadataSchema>::propagateFailure(name);
            if (!definition.m_pType || (definition.m_target != MetadataTarget::CLASS_DEFINITION &&
                                        definition.m_target != MetadataTarget::PROPERTY &&
                                        definition.m_target != MetadataTarget::BOTH))
                LO6RS_FAIL(context, CError(ErrorCode::INVALID_METADATA_DEFINITION,
                                           "invalid metadata definition: " +
                                               std::string(definition.m_name.m_programmatic)));
            for (const auto& existing : schema.m_definitions)
                if ((metadata_applies(existing.m_target, definition.m_target) ||
                     metadata_applies(definition.m_target, existing.m_target)) &&
                    (existing.m_name.m_programmatic == definition.m_name.m_programmatic ||
                     existing.m_name.m_human == definition.m_name.m_human))
                    LO6RS_FAIL(context, CError(ErrorCode::DUPLICATE_METADATA_DEFINITION,
                                               "duplicate metadata definition: " +
                                                   std::string(definition.m_name.m_programmatic)));
            schema.m_definitions.push_back(definition);
        }
        return schema;
    }

public:
    CMetadataSchema() = default;
    [[nodiscard]] static CResult<CMetadataSchema>
    tryCreate(std::initializer_list<CMetadataDefinition> definitions) {
        CCallStackDebugContext context;
        return createImpl(definitions, context);
    }
#if LO6RS_ENABLE_EXCEPTIONS
    /// @throwingoptin
    [[nodiscard]] static CMetadataSchema
    create(std::initializer_list<CMetadataDefinition> definitions) {
        CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
        return detail::take_fresh_success(createImpl(definitions, context));
    }
#endif
    // Legacy declaration adapter; dynamic definitions should use tryCreate.
    CMetadataSchema(std::initializer_list<CMetadataDefinition> definitions) {
        auto result = tryCreate(definitions);
        if (result.encounteredError()) {
#if LO6RS_HAS_EXCEPTIONS
            throw std::invalid_argument(result.getError()->what());
#else
            std::terminate();
#endif
        }
        m_definitions = detail::take_fresh_success(std::move(result)).m_definitions;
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
namespace detail {
inline CResult<const CMetadataValue*> require_metadata_value_impl(const MetadataValues& values,
                                                                  std::string_view key,
                                                                  CCallStackDebugContext& context) {
    if (auto value_ptr = find_metadata_value(values, key))
        return value_ptr;
    LO6RS_FAIL(context,
               CError(ErrorCode::MISSING_METADATA_VALUE, "absent metadata: " + std::string(key)));
}
inline CResult<std::monostate> append_metadata_impl(MetadataValues& values, std::string_view key,
                                                    memory::any value, std::string_view owner,
                                                    CCallStackDebugContext& context) {
    if (key.empty() || find_metadata_value(values, key))
        LO6RS_FAIL(context, CError(ErrorCode::INVALID_METADATA_KEY,
                                   std::string(owner) + " metadata '" + std::string(key) +
                                       "': empty or duplicate key"));
    values.push_back({memory::String(key), std::move(value), {}});
    return std::monostate{};
}
} // namespace detail
/// Missing keys produce a failure, never a null successful value. Borrowed
/// values have the same lifetime/invalidation rules as the underlying vector.
[[nodiscard]] inline CResult<const CMetadataValue*>
tryRequireMetadataValue(const MetadataValues& values, std::string_view key) {
    CCallStackDebugContext context;
    return detail::require_metadata_value_impl(values, key, context);
}
[[nodiscard]] inline CResult<std::monostate> tryAppendMetadata(MetadataValues& values,
                                                               std::string_view key,
                                                               memory::any value,
                                                               std::string_view owner) {
    CCallStackDebugContext context;
    return detail::append_metadata_impl(values, key, std::move(value), owner, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
inline const CMetadataValue& requireMetadataValue(const MetadataValues& values,
                                                  std::string_view key) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    return *detail::take_fresh_success(detail::require_metadata_value_impl(values, key, context));
}
/// @throwingoptin
inline void appendMetadata(MetadataValues& values, std::string_view key, memory::any value,
                           std::string_view owner) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    (void)detail::take_fresh_success(
        detail::append_metadata_impl(values, key, std::move(value), owner, context));
}
#endif
// Legacy reflection callers still require these native exception categories.
// Do not expose them in compiler-exception-disabled builds; callers must migrate.
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline const CMetadataValue& require_metadata_value(const MetadataValues& values,
                                                    std::string_view key) {
    auto result = tryRequireMetadataValue(values, key);
    if (result.encounteredError())
        throw std::out_of_range(result.getError()->what());
    return *result.value();
}
/// @exceptionsonly
inline void append_metadata(MetadataValues& values, std::string_view key, memory::any value,
                            std::string_view owner) {
    auto result = tryAppendMetadata(values, key, std::move(value), owner);
    if (result.encounteredError())
        throw std::invalid_argument(result.getError()->what());
}
#endif
} // namespace lo6rs
#define LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()                                                       \
    const ::lo6rs::CMetadataSchema& lo6rs::application_metadata_schema() {                         \
        static const ::lo6rs::CMetadataSchema schema;                                              \
        return schema;                                                                             \
    }
