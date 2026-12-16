/** @file
 * @brief Profile-aware serialized class names and registry lookup.
 */
#pragma once
#include <lo6rs/reflection.hpp>

namespace lo6rs::serialization::detail {
inline CResult<const CName*> graph_class_name_impl(const CClassInfo& cls, const CContext& c,
                                                   CCallStackDebugContext& ctx) {
    auto selected = c.selectedProfileImpl(cls, ctx);
    if (selected.encounteredError())
        return CResult<const CName*>::propagateFailure(selected);
    if (auto profile_ptr = selected.value(); profile_ptr && profile_ptr->m_serializedClassName)
        return &*profile_ptr->m_serializedClassName;
    return &cls.name();
}
/// A successful null pointer is an ordinary nonmatch. Ambiguous names and
/// spellings excluded by the selected profile are errors, never load/recovery
/// candidates. The caller retains authority over genuine unknown names.
inline CResult<const CClassInfo*> graph_class_impl(std::string_view name, const CFormat& f,
                                                   const CContext& c, CCallStackDebugContext& ctx) {
    using Result = CResult<const CClassInfo*>;
    CCallStackDebugContext::CFrame frame(ctx,
                                         {"resolve serialized class", {}, {}, std::string(name)});
    const CClassInfo* result_ptr = nullptr;
    for (const auto& class_ptr : c.contextualClasses()) {
        const auto names = graph_class_name_impl(*class_ptr, c, ctx);
        if (names.encounteredError())
            return Result::propagateFailure(names);
        const auto& n = *names.value();
        if ((f.m_bHumanReadable ? n.m_human : n.m_programmatic) == name) {
            if (result_ptr)
                LO6RS_FAIL(ctx, CError(ErrorCode::REJECTED_GRAPH_CLASS,
                                       "ambiguous contextual serialized class name"));
            result_ptr = class_ptr.get();
        }
    }
    // Explicit local classes shadow the native name in this bubble only.
    if (result_ptr)
        return result_ptr;
    for (auto class_ptr : class_registry()) {
        if (!c.classVisible(*class_ptr))
            continue;
        const auto names = graph_class_name_impl(*class_ptr, c, ctx);
        if (names.encounteredError())
            return Result::propagateFailure(names);
        const auto& n = *names.value();
        if ((f.m_bHumanReadable ? n.m_human : n.m_programmatic) == name) {
            if (result_ptr)
                LO6RS_FAIL(ctx, CError(ErrorCode::REJECTED_GRAPH_CLASS,
                                       "ambiguous serialized class name"));
            result_ptr = class_ptr;
        }
    }
    if (!result_ptr) {
        const auto excluded = [&](const CClassInfo& cls) -> CResult<bool> {
            if (!c.classVisible(cls))
                return false;
            const auto selected = c.selectedProfileImpl(cls, ctx);
            if (selected.encounteredError())
                return CResult<bool>::propagateFailure(selected);
            return selected.value() &&
                   (f.m_bHumanReadable ? cls.name().m_human : cls.name().m_programmatic) == name;
        };
        for (const auto& class_ptr : c.contextualClasses()) {
            const auto rejected = excluded(*class_ptr);
            if (rejected.encounteredError())
                return Result::propagateFailure(rejected);
            if (rejected.value())
                LO6RS_FAIL(ctx, CError(ErrorCode::REJECTED_GRAPH_CLASS,
                                       "native class name excluded by selected profile"));
        }
        for (auto class_ptr : class_registry()) {
            const auto rejected = excluded(*class_ptr);
            if (rejected.encounteredError())
                return Result::propagateFailure(rejected);
            if (rejected.value())
                LO6RS_FAIL(ctx, CError(ErrorCode::REJECTED_GRAPH_CLASS,
                                       "native class name excluded by selected profile"));
        }
    }
    return result_ptr;
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline const CName& graph_class_name(const CClassInfo& cls, const CContext& c) {
    CCallStackDebugContext ctx;
    const auto result = graph_class_name_impl(cls, c, ctx);
    if (result.encounteredError())
        throw std::out_of_range(result.getError()->what());
    return *result.value();
}
/// @exceptionsonly
inline const CClassInfo* graph_class(std::string_view name, const CFormat& f, const CContext& c) {
    CCallStackDebugContext ctx;
    const auto result = graph_class_impl(name, f, c, ctx);
    if (result.encounteredError() &&
        result.getError()->code() == ErrorCode::UNKNOWN_COMPATIBILITY_PROFILE)
        throw std::out_of_range(result.getError()->what());
    return legacy_result_value(result);
}
#endif
} // namespace lo6rs::serialization::detail
