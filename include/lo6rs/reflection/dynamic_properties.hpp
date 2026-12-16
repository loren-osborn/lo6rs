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
/// A one-time title vocabulary, separate from inferred unknown properties.
class CDynamicPropertySchema {
    memory::Vector<CDynamicPropertyType> m_types;

public:
    CDynamicPropertySchema(std::initializer_list<CDynamicPropertyType> types) {
        for (const auto& type : types) {
            if (type.m_tag.empty() || !detail::valid_owned_value_layout(type.m_pType) ||
                find(type.m_tag))
                throw std::invalid_argument("invalid or duplicate dynamic type tag");
            m_types.push_back(type);
        }
    }
    std::span<const CDynamicPropertyType> types() const noexcept {
        return m_types;
    }
    const CDynamicPropertyType* find(std::string_view tag) const noexcept {
        for (auto& entry : m_types)
            if (entry.m_tag == tag)
                return &entry;
        return nullptr;
    }
    const CDynamicPropertyType& require(std::string_view tag) const {
        if (auto property_ptr = find(tag))
            return *property_ptr;
        throw std::invalid_argument("unregistered dynamic property type: " + std::string(tag));
    }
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
inline void configure_dynamic_properties(CDynamicPropertySchema schema) {
    auto& storage = detail::dynamic_schema_storage();
    if (storage)
        throw std::logic_error("dynamic property mode already configured");
    storage.emplace(std::move(schema));
}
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
        const auto* schema_ptr = dynamic_property_schema();
        if (!schema_ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "dynamic property mode disabled"));
        if (key.empty() || key == DYNAMIC_SECTION_NAME || locate(key) != m_entries.end())
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_METADATA_KEY,
                                   "empty, reserved or duplicate dynamic property name"));
        const auto* type_ptr = schema_ptr->find(tag);
        if (!type_ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_METADATA_DEFINITION,
                                   "unregistered dynamic property type: " + std::string(tag)));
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
        auto p = locate(key);
        if (p == m_entries.end())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNKNOWN_PROPERTY, "unknown dynamic property"));
        return p->m_value.assignImpl(value, ctx);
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
    const CDynamicProperty& at(std::string_view key) const {
        for (const auto& entry : m_entries)
            if (entry.m_key == key)
                return entry;
        throw std::out_of_range("unknown dynamic property: " + std::string(key));
    }
    void add(std::string_view key, std::string_view tag, const memory::any& value) {
        auto schema_ptr = dynamic_property_schema();
        if (!schema_ptr)
            throw std::logic_error("dynamic property mode disabled");
        if (key.empty() || key == DYNAMIC_SECTION_NAME || locate(key) != m_entries.end())
            throw std::invalid_argument("empty, reserved or duplicate dynamic property name");
        auto& type = schema_ptr->require(tag);
        m_entries.push_back({memory::String(key), type.m_tag, CRuntimeValue(type.m_pType, value)});
    }
    void set(std::string_view key, const memory::any& value) {
        auto p = locate(key);
        if (p == m_entries.end())
            throw std::out_of_range("unknown dynamic property");
        p->m_value.assign(value);
    }
    void erase(std::string_view key) {
        auto p = locate(key);
        if (p == m_entries.end())
            throw std::out_of_range("unknown dynamic property");
        m_entries.erase(p);
    }
    void rename(std::string_view key, std::string_view replacement) {
        auto p = locate(key);
        if (p == m_entries.end())
            throw std::out_of_range("unknown dynamic property");
        if (key == replacement)
            return;
        if (replacement.empty() || replacement == DYNAMIC_SECTION_NAME ||
            locate(replacement) != m_entries.end())
            throw std::invalid_argument("empty, reserved or duplicate dynamic property name");
        p->m_key = memory::String(replacement);
    }
};
} // namespace lo6rs
