/** @file
 * @brief Lossless evidence and metadata for classes/properties unknown at read time.
 */
#pragma once
#include <lo6rs/metadata_contract.hpp>
#include <lo6rs/reflection/class_reference.hpp>
#include <lo6rs/formats/limits.hpp>
#include <span>
#include <optional>
#include <stdexcept>

namespace lo6rs {
class CClassInfo;
class CType;
class CProperty;
// Raw metadata capture belongs to the consumer/format's physical grammar.
// An optional already interpreted value is allowed for a distinct metadata codec;
// its semantic type and constraints still come from the linked schema.
struct CSerializedMetadata {
    memory::String m_key, m_bytes;
    memory::any m_interpreted{};
};
namespace detail {
/// Validate the entire capture before advancing the operation's byte budget.
/// No semantic interpretation, registration, or callback execution occurs here.
inline CResult<std::size_t>
metadata_capture_budget_impl(std::span<const CSerializedMetadata> values,
                             const serialization::CSerializationLimits& limits,
                             std::size_t remaining, CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"captured metadata budget"});
    if (values.size() > limits.m_maxCollection)
        LO6RS_FAIL(context,
                   CError(ErrorCode::METADATA_CAPTURE_LIMIT, "metadata entry limit exceeded"));
    for (const auto& value : values) {
        CCallStackDebugContext::CFrame entry(context,
                                             {"metadata entry", {}, std::string(value.m_key)});
        if (value.m_key.size() > limits.m_maxString || value.m_key.size() > remaining)
            LO6RS_FAIL(context,
                       CError(ErrorCode::METADATA_CAPTURE_LIMIT, "metadata key limit exceeded"));
        remaining -= value.m_key.size();
        if (value.m_bytes.size() > limits.m_maxString || value.m_bytes.size() > remaining)
            LO6RS_FAIL(context, CError(ErrorCode::METADATA_CAPTURE_LIMIT,
                                       "metadata value byte limit exceeded"));
        remaining -= value.m_bytes.size();
    }
    return remaining;
}
} // namespace detail
/// Return the remaining byte budget only after all captured entries pass.
[[nodiscard]] inline CResult<std::size_t>
tryCheckMetadataCaptureBudget(std::span<const CSerializedMetadata> values,
                              const serialization::CSerializationLimits& limits,
                              std::size_t remaining) {
    CCallStackDebugContext context;
    return detail::metadata_capture_budget_impl(values, limits, remaining, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
inline std::size_t checkMetadataCaptureBudget(std::span<const CSerializedMetadata> values,
                                              const serialization::CSerializationLimits& limits,
                                              std::size_t remaining) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    return detail::take_fresh_success(
        detail::metadata_capture_budget_impl(values, limits, remaining, context));
}
#endif
enum class RecoveredMetadataStatus {
    VALID,
    UNKNOWN_KEY,
    DUPLICATE_KEY,
    INVALID_VALUE,
    UNSUPPORTED_ENCODING
};
struct CRecoveredMetadata {
    CSerializedMetadata m_source;
    RecoveredMetadataStatus m_status = RecoveredMetadataStatus::UNSUPPORTED_ENCODING;
    std::optional<CMetadataValue> m_validated;
};
using RecoveredMetadata = memory::Vector<CRecoveredMetadata>;
inline const CMetadataValue* find_recovered_metadata(const RecoveredMetadata& entries,
                                                     std::string_view key) noexcept {
    for (auto& entry : entries)
        if (entry.m_source.m_key == key && entry.m_validated)
            return &*entry.m_validated;
    return nullptr;
}
/// Read-scoped property evidence, not an authoritative reflected definition.
struct CUnknownProperty {
    memory::String m_name;
    std::size_t m_observedInstances = 0;
    memory::Vector<memory::String> m_missingRequiredMetadata;
    // A provisional representation candidate, not promoted instance storage.
    std::shared_ptr<const CType> m_pSuggestedType;
    RecoveredMetadata m_metadata{};
    // Contextual discoveries are optional by instance. These alternatives
    // describe only observed representations, not a new native member layout.
    const CProperty* m_pOverriddenNative = nullptr;
    memory::Vector<std::shared_ptr<const CType>> m_alternateTypes{};
    bool m_bOpaqueObserved = false;
    const CMetadataValue* findMetadata(std::string_view key) const noexcept {
        return find_recovered_metadata(m_metadata, key);
    }
};
/// Class-qualified observations from one reconstruction population, shared by its instances.
struct CUnknownPropertySet {
    memory::String m_className, m_format;
    CClassReference m_nativeClass;
    bool m_bUnresolvedClass = false;
    std::size_t m_instanceCount = 0;
    memory::Vector<CUnknownProperty> m_properties;
    const CUnknownProperty* find(std::string_view key) const noexcept {
        for (auto& p : m_properties)
            if (p.m_name == key)
                return &p;
        return nullptr;
    }
};
/// Unresolved logical class with a compatible native base; not a registry definition.
struct CUnknownClass {
    const std::shared_ptr<const CUnknownPropertySet> m_pDefinitions;
    const memory::Vector<memory::String> m_missingRequiredMetadata;
    const RecoveredMetadata m_metadata;

private:
    class CValidated {
        friend struct CUnknownClass;
        CValidated() = default;
    };
    static bool valid(const std::shared_ptr<const CUnknownPropertySet>& properties_ptr) noexcept {
        return properties_ptr && properties_ptr->m_nativeClass.hasBinding() &&
               properties_ptr->m_bUnresolvedClass && !properties_ptr->m_className.empty();
    }
    static CResult<std::shared_ptr<const CUnknownClass>>
    createImpl(std::shared_ptr<const CUnknownPropertySet> properties_ptr,
               memory::Vector<memory::String> missing, RecoveredMetadata captured,
               CCallStackDebugContext& context) {
        CCallStackDebugContext::CFrame frame(
            context, {"unknown class definition",
                      {},
                      {},
                      properties_ptr ? std::string(properties_ptr->m_className) : std::string{}});
        if (!valid(properties_ptr))
            LO6RS_FAIL(context, CError(ErrorCode::INVALID_UNKNOWN_CLASS_DEFINITION,
                                       "invalid unknown class definition"));
        return memory::make_shared<const CUnknownClass>(CValidated{}, std::move(properties_ptr),
                                                        std::move(missing), std::move(captured));
    }

public:
    // Public for allocator_traits construction; the private token is only
    // obtainable after validation by this class's factory.
    CUnknownClass(CValidated, std::shared_ptr<const CUnknownPropertySet> properties_ptr,
                  memory::Vector<memory::String> missing, RecoveredMetadata captured)
        : m_pDefinitions(std::move(properties_ptr)), m_missingRequiredMetadata(std::move(missing)),
          m_metadata(std::move(captured)) {}
    /// Retain immutable read-scoped observations; never publish a global class.
    [[nodiscard]] static CResult<std::shared_ptr<const CUnknownClass>>
    tryCreate(std::shared_ptr<const CUnknownPropertySet> properties_ptr,
              memory::Vector<memory::String> missing = {}, RecoveredMetadata captured = {}) {
        CCallStackDebugContext context;
        return createImpl(std::move(properties_ptr), std::move(missing), std::move(captured),
                          context);
    }
#if LO6RS_ENABLE_EXCEPTIONS
    /// @throwingoptin
    [[nodiscard]] static std::shared_ptr<const CUnknownClass>
    create(std::shared_ptr<const CUnknownPropertySet> properties_ptr,
           memory::Vector<memory::String> missing = {}, RecoveredMetadata captured = {}) {
        CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
        return detail::take_fresh_success(createImpl(std::move(properties_ptr), std::move(missing),
                                                     std::move(captured), context));
    }
#endif
#if LO6RS_HAS_EXCEPTIONS
    // Temporary declaration adapter for callers of the old constructor.
    /// @exceptionsonly
    CUnknownClass(std::shared_ptr<const CUnknownPropertySet> properties_ptr,
                  memory::Vector<memory::String> missing, RecoveredMetadata captured = {})
        : CUnknownClass(CValidated{}, std::move(properties_ptr), std::move(missing),
                        std::move(captured)) {
        if (!valid(m_pDefinitions))
            throw std::invalid_argument("invalid unknown class definition");
    }
#endif
    const CMetadataValue* findMetadata(std::string_view key) const noexcept {
        return find_recovered_metadata(m_metadata, key);
    }
    std::string_view name() const noexcept {
        return m_pDefinitions->m_className;
    }
    const CClassInfo& nativeBase() const noexcept {
        return *m_pDefinitions->m_nativeClass.get();
    }
};
} // namespace lo6rs
