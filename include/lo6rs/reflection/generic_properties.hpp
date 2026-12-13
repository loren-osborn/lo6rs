/** @file
 * @brief Checked retained opaque-property editing and legacy adapters.
 */
#pragma once
#include <lo6rs/reflection/object_base.hpp>
#include <lo6rs/result.hpp>

namespace lo6rs {
// Once the edit has been validated, moving the staged value or complete
// snapshot into its existing slot cannot throw. Copying a caller's snapshot
// and allocating an error still follow the allocation-provider contract.
static_assert(std::is_nothrow_move_assignable_v<serialization::CGenericValue>);
static_assert(std::is_nothrow_move_assignable_v<serialization::CGenericProperty>);
inline CValueOrError<std::monostate> CObject::tryEditGenericProperty(
    std::string_view key, serialization::CGenericValue value) {
    auto failure = [&](ErrorCode code, const char* message_ptr) {
        return CValueOrError<std::monostate>::failure(
            std::make_unique<CError>(code, message_ptr),
            {"edit generic property", {}, std::string(key)});
    };
    if (m_pGeneric && m_pGeneric->m_pStreamProvenance)
        return failure(ErrorCode::OPAQUE_CONTEXT_RESTRICTED,
                       "opaque dictionary-backed fields cannot be edited as raw bytes");
    if (m_pGeneric)
        for (auto& p : m_pGeneric->m_properties)
            if (p.m_key == key) {
                if (p.m_pOverrideNative)
                    return failure(ErrorCode::NATIVE_OVERRIDE_REQUIRES_TYPED_EDIT,
                                   "use typed editing for a native property override");
                p.m_value = std::move(value);
                p.m_pPromoted.reset();
                return std::monostate{};
            }
    return failure(ErrorCode::UNKNOWN_PROPERTY, "unknown generic property");
}
inline CValueOrError<std::monostate> CObject::tryReplaceGenericProperty(
    serialization::CGenericProperty value) {
    if (m_pGeneric)
        for (auto& p : m_pGeneric->m_properties)
            if (p.m_key == value.m_key) {
                p = std::move(value);
                return std::monostate{};
            }
    return CValueOrError<std::monostate>::failure(
        std::make_unique<CError>(ErrorCode::UNKNOWN_PROPERTY, "unknown generic property"),
        {"replace generic property", {}, std::string(value.m_key)});
}
#if LO6RS_HAS_EXCEPTIONS
// Preserve the historical exception categories for existing callers.
inline void CObject::editGenericProperty(std::string_view key, serialization::CGenericValue value) {
    auto result = tryEditGenericProperty(key, std::move(value));
    if (!result.encounteredError())
        return;
    switch (result.getError()->code()) {
    case ErrorCode::NATIVE_OVERRIDE_REQUIRES_TYPED_EDIT:
        throw std::invalid_argument(result.getError()->what());
    case ErrorCode::UNKNOWN_PROPERTY:
        throw std::out_of_range(result.getError()->what());
    default:
        throw std::move(*result.getError());
    }
}
inline void CObject::replaceGenericProperty(serialization::CGenericProperty value) {
    auto result = tryReplaceGenericProperty(std::move(value));
    if (result.encounteredError())
        throw std::out_of_range(result.getError()->what());
}
#endif
} // namespace lo6rs
