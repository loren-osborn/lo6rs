/** @file
 * @brief Per-title dynamic-property vocabulary and owned property bags.
 */
#pragma once
#include <lo6rs/runtime_value.hpp>
#include <algorithm>

namespace lo6rs {
// An explicit once-per-title type vocabulary. No dynamic properties exist
// unless the application enables the mode before its title's I/O and edits.
struct CDynamicPropertyType {
    memory::String m_tag;
    TypePtr m_pType;
};
namespace detail {
#if LO6RS_HAS_EXCEPTIONS
// Preserve the exception categories of the historical dynamic-property API.
/// @exceptionsonly
inline void require_dynamic_status(const CError* error_ptr) {
    if (!error_ptr)
        return;
    if (error_ptr->code() == ErrorCode::UNKNOWN_PROPERTY)
        throw std::out_of_range(error_ptr->what());
    if (error_ptr->code() == ErrorCode::UNSUPPORTED_PROPERTY_OPERATION)
        throw std::logic_error(error_ptr->what());
    throw std::invalid_argument(error_ptr->what());
}
#endif
} // namespace detail
/// A one-time title vocabulary, separate from inferred unknown properties.
class CDynamicPropertySchema {
    memory::Vector<CDynamicPropertyType> m_types;

    CDynamicPropertySchema() = default;

public:
    /// Validate the complete vocabulary before it can be installed.
    static CResult<CDynamicPropertySchema>
    createImpl(std::initializer_list<CDynamicPropertyType> types, CCallStackDebugContext& ctx) {
        CDynamicPropertySchema next;
        for (const auto& type : types) {
            if (type.m_tag.empty() || !detail::valid_owned_value_layout(type.m_pType) ||
                next.find(type.m_tag))
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_METADATA_DEFINITION,
                                       "invalid or duplicate dynamic type tag"));
            next.m_types.push_back(type);
        }
        return next;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CDynamicPropertySchema(std::initializer_list<CDynamicPropertyType> types) {
        CCallStackDebugContext ctx;
        auto result = createImpl(types, ctx);
        detail::require_dynamic_status(result.getError());
        *this = detail::take_fresh_success(std::move(result));
    }
#endif
    std::span<const CDynamicPropertyType> types() const noexcept {
        return m_types;
    }
    const CDynamicPropertyType* find(std::string_view tag) const noexcept {
        for (auto& entry : m_types)
            if (entry.m_tag == tag)
                return &entry;
        return nullptr;
    }
    CResult<const CDynamicPropertyType*> requireImpl(std::string_view tag,
                                                     CCallStackDebugContext& ctx) const {
        if (auto property_ptr = find(tag))
            return property_ptr;
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_METADATA_DEFINITION,
                               "unregistered dynamic property type: " + std::string(tag)));
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    const CDynamicPropertyType& require(std::string_view tag) const {
        CCallStackDebugContext ctx;
        auto result = requireImpl(tag, ctx);
        detail::require_dynamic_status(result.getError());
        return *result.value();
    }
#endif
};
namespace detail {
inline std::optional<CDynamicPropertySchema>& dynamic_schema_storage() {
    static std::optional<CDynamicPropertySchema> schema;
    return schema;
}
} // namespace detail
inline const CDynamicPropertySchema* dynamic_property_schema() noexcept {
    auto& schema = detail::dynamic_schema_storage();
    return schema ? &*schema : nullptr;
}
/// Install once; rejection never replaces the previous vocabulary.
inline CType::OperationResult configure_dynamic_properties_impl(CDynamicPropertySchema schema,
                                                                CCallStackDebugContext& ctx) {
    auto& storage = detail::dynamic_schema_storage();
    if (storage)
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "dynamic property mode already configured"));
    storage.emplace(std::move(schema));
    return std::monostate{};
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline void configure_dynamic_properties(CDynamicPropertySchema schema) {
    CCallStackDebugContext ctx;
    detail::require_dynamic_status(
        configure_dynamic_properties_impl(std::move(schema), ctx).getError());
}
#endif
inline constexpr std::string_view DYNAMIC_SECTION_NAME = "Dynamic Properties";
struct CDynamicProperty {
    memory::String m_key, m_tag;
    CRuntimeValue m_value;
};
class CDynamicPropertyBag : public memory::CAllocated, public detail::CDynamicStorage {
    memory::Vector<CDynamicProperty> m_entries;
    friend class serialization::detail::CUnknownPopulationBuilder;
    auto locate(std::string_view key) {
        return std::find_if(m_entries.begin(), m_entries.end(),
                            [&](const auto& p) { return p.m_key == key; });
    }
    CResult<CDynamicProperty*> findMutableImpl(std::string_view key, CCallStackDebugContext& ctx) {
        auto p = locate(key);
        if (p == m_entries.end())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNKNOWN_PROPERTY, "unknown dynamic property"));
        return std::addressof(*p);
    }
    CResult<const CDynamicPropertyType*> prepareAddImpl(std::string_view key, std::string_view tag,
                                                        CCallStackDebugContext& ctx) {
        const auto* schema_ptr = dynamic_property_schema();
        if (!schema_ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "dynamic property mode disabled"));
        if (key.empty() || key == DYNAMIC_SECTION_NAME || locate(key) != m_entries.end())
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_METADATA_KEY,
                                   "empty, reserved or duplicate dynamic property name"));
        return schema_ptr->requireImpl(tag, ctx);
    }

public:
    std::unique_ptr<detail::CDynamicStorage> clone() const override {
        return std::make_unique<CDynamicPropertyBag>(*this);
    }
    const auto& entries() const noexcept {
        return m_entries;
    }
    bool empty() const noexcept {
        return m_entries.empty();
    }
    /// Native result operations stage owned values before inserting/replacing them.
    CResult<const CDynamicProperty*> atImpl(std::string_view key,
                                            CCallStackDebugContext& ctx) const {
        for (const auto& entry : m_entries)
            if (entry.m_key == key)
                return &entry;
        LO6RS_FAIL(ctx, CError(ErrorCode::UNKNOWN_PROPERTY,
                               "unknown dynamic property: " + std::string(key)));
    }
    CResult<CDynamicPropertyBag> copyImpl(CCallStackDebugContext& ctx) const {
        CDynamicPropertyBag next;
        next.m_entries.reserve(m_entries.size());
        for (const auto& entry : m_entries) {
            CCallStackDebugContext::CFrame frame(
                ctx, {"copy dynamic property", {}, std::string(entry.m_key)});
            auto value = entry.m_value.copyImpl(ctx);
            if (value.encounteredError())
                return CResult<CDynamicPropertyBag>::propagateFailure(value);
            next.m_entries.push_back(
                {entry.m_key, entry.m_tag, detail::take_fresh_success(std::move(value))});
        }
        return next;
    }
    CType::OperationResult addImpl(std::string_view key, std::string_view tag,
                                   const memory::any& value, CCallStackDebugContext& ctx) {
        CCallStackDebugContext::CFrame frame(ctx, {"add dynamic property", {}, std::string(key)});
        auto type = prepareAddImpl(key, tag, ctx);
        if (type.encounteredError())
            return CType::OperationResult::propagateFailure(type);
        const auto* type_ptr = type.value();
        auto next = CRuntimeValue::createImpl(type_ptr->m_pType, value, ctx);
        if (next.encounteredError())
            return CType::OperationResult::propagateFailure(next);
        m_entries.push_back(
            {memory::String(key), type_ptr->m_tag, detail::take_fresh_success(std::move(next))});
        return std::monostate{};
    }
    CType::OperationResult setImpl(std::string_view key, const memory::any& value,
                                   CCallStackDebugContext& ctx) {
        CCallStackDebugContext::CFrame frame(ctx, {"set dynamic property", {}, std::string(key)});
        auto where = findMutableImpl(key, ctx);
        if (where.encounteredError())
            return CType::OperationResult::propagateFailure(where);
        return where.value()->m_value.assignImpl(value, ctx);
    }
    CType::OperationResult eraseImpl(std::string_view key, CCallStackDebugContext& ctx) {
        auto p = locate(key);
        if (p == m_entries.end())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNKNOWN_PROPERTY, "unknown dynamic property"));
        m_entries.erase(p);
        return std::monostate{};
    }
    CType::OperationResult renameImpl(std::string_view key, std::string_view replacement,
                                      CCallStackDebugContext& ctx) {
        auto p = locate(key);
        if (p == m_entries.end())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNKNOWN_PROPERTY, "unknown dynamic property"));
        if (key == replacement)
            return std::monostate{};
        if (replacement.empty() || replacement == DYNAMIC_SECTION_NAME ||
            locate(replacement) != m_entries.end())
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_METADATA_KEY,
                                   "empty, reserved or duplicate dynamic property name"));
        p->m_key = memory::String(replacement);
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    const CDynamicProperty& at(std::string_view key) const {
        CCallStackDebugContext ctx;
        auto result = atImpl(key, ctx);
        detail::require_dynamic_status(result.getError());
        return *result.value();
    }
    /// @exceptionsonly
    void add(std::string_view key, std::string_view tag, const memory::any& value) {
        CCallStackDebugContext ctx;
        auto result = prepareAddImpl(key, tag, ctx);
        detail::require_dynamic_status(result.getError());
        const auto& type = *result.value();
        // Custom descriptors may still implement only the legacy lifetime API.
        m_entries.push_back({memory::String(key), type.m_tag, CRuntimeValue(type.m_pType, value)});
    }
    /// @exceptionsonly
    void set(std::string_view key, const memory::any& value) {
        // Do not cast away constness from the public borrowed lookup.
        CCallStackDebugContext ctx;
        auto result = findMutableImpl(key, ctx);
        detail::require_dynamic_status(result.getError());
        result.value()->m_value.assign(value);
    }
    /// @exceptionsonly
    void erase(std::string_view key) {
        CCallStackDebugContext ctx;
        detail::require_dynamic_status(eraseImpl(key, ctx).getError());
    }
    /// @exceptionsonly
    void rename(std::string_view key, std::string_view replacement) {
        CCallStackDebugContext ctx;
        detail::require_dynamic_status(renameImpl(key, replacement, ctx).getError());
    }
#endif
};
} // namespace lo6rs
