/** @file
 * @brief Checked retained opaque-property editing and transitional internal adapters.
 */
#pragma once
#include <lo6rs/reflection/object_base.hpp>
#include <lo6rs/failure_reporting.hpp>

namespace lo6rs {
// After validation, moving a staged value or snapshot into its existing slot
// cannot throw. Allocation and copying remain subject to the provider contract.
static_assert(std::is_nothrow_move_assignable_v<serialization::CGenericValue>);
static_assert(std::is_nothrow_move_assignable_v<serialization::CGenericProperty>);
inline CResult<std::monostate> CObject::editGenericPropertyImpl(std::string_view key,
                                                                serialization::CGenericValue value,
                                                                CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"edit generic property", {}, std::string(key)});
    if (m_pGeneric && m_pGeneric->m_pStreamProvenance)
        LO6RS_FAIL(context,
                   CError(ErrorCode::OPAQUE_CONTEXT_RESTRICTED,
                          "opaque dictionary-backed fields cannot be edited as raw bytes"));
    if (m_pGeneric)
        for (auto& p : m_pGeneric->m_properties)
            if (p.m_key == key) {
                if (p.m_pOverrideNative)
                    LO6RS_FAIL(context, CError(ErrorCode::NATIVE_OVERRIDE_REQUIRES_TYPED_EDIT,
                                               "use typed editing for a native property override"));
                p.m_value = std::move(value);
                p.m_pPromoted.reset();
                return std::monostate{};
            }
    LO6RS_FAIL(context, CError(ErrorCode::UNKNOWN_PROPERTY, "unknown generic property"));
}
inline CResult<std::monostate>
CObject::replaceGenericPropertyImpl(serialization::CGenericProperty value,
                                    CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(
        context, {"replace generic property", {}, std::string(value.m_key)});
    if (m_pGeneric)
        for (auto& p : m_pGeneric->m_properties)
            if (p.m_key == value.m_key) {
                p = std::move(value);
                return std::monostate{};
            }
    LO6RS_FAIL(context, CError(ErrorCode::UNKNOWN_PROPERTY, "unknown generic property"));
}
inline CResult<std::monostate> CObject::tryEditGenericProperty(std::string_view key,
                                                               serialization::CGenericValue value) {
    CCallStackDebugContext context;
    return editGenericPropertyImpl(key, std::move(value), context);
}
inline CResult<std::monostate>
CObject::tryReplaceGenericProperty(serialization::CGenericProperty value) {
    CCallStackDebugContext context;
    return replaceGenericPropertyImpl(std::move(value), context);
}
#if LO6RS_ENABLE_EXCEPTIONS
inline void CObject::editGenericProperty(std::string_view key, serialization::CGenericValue value) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    (void)detail::take_fresh_success(editGenericPropertyImpl(key, std::move(value), context));
}
inline void CObject::replaceGenericProperty(serialization::CGenericProperty value) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    (void)detail::take_fresh_success(replaceGenericPropertyImpl(std::move(value), context));
}
#endif
#if LO6RS_HAS_EXCEPTIONS
namespace detail {
// Internal migration scaffolding for the still-throwing editor/scripting paths.
// Do not expose these legacy exception categories on the public CObject API.
/// @exceptionsonly
inline void legacy_edit_generic_property(CObject& object, std::string_view key,
                                         serialization::CGenericValue value) {
    auto result = object.tryEditGenericProperty(key, std::move(value));
    if (!result.encounteredError())
        return;
    switch (result.getError()->code()) {
    case ErrorCode::NATIVE_OVERRIDE_REQUIRES_TYPED_EDIT:
        throw std::invalid_argument(result.getError()->what());
    case ErrorCode::UNKNOWN_PROPERTY:
        throw std::out_of_range(result.getError()->what());
    default:
        throw CLegacyException(result.shareError(), result.shareContext());
    }
}
/// @exceptionsonly
inline void legacy_replace_generic_property(CObject& object,
                                            serialization::CGenericProperty value) {
    auto result = object.tryReplaceGenericProperty(std::move(value));
    if (result.encounteredError())
        throw std::out_of_range(result.getError()->what());
}
} // namespace detail
#endif
} // namespace lo6rs
