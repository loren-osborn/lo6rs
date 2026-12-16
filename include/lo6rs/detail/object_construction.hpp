/** @file
 * @brief Shared construction of native and recovered document objects.
 */
#pragma once
#include <lo6rs/reflection/unknown_object.hpp>
#include <lo6rs/formats/descriptor.hpp>
#include <lo6rs/serialization/field_selection.hpp>

namespace lo6rs::serialization::detail {
// The representation controls parameter framing and scheduling. Both kinds
// of document require the same exact class and native factory contract.
using ParameterFactory = std::unique_ptr<CObject> (*)(std::istream&, const CClassInfo&,
                                                      const CContext&);
inline CResult<std::unique_ptr<CObject>>
construct_document_object_impl(std::istream& in, const CClassInfo& cls,
                               ParameterFactory factory_ptr, const CContext& c,
                               CCallStackDebugContext& ctx) {
    CCallStackDebugContext::CFrame frame(
        ctx, {"construct document object", {}, {}, std::string(cls.name().m_programmatic)});
    if (cls.inspectionOnly())
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                               "live metadata definitions cannot be reconstructed"));
    if (!factory_ptr) {
        auto created = cls.createImpl(ctx);
        if (created.encounteredError())
            return created;
        if (!in)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                                   "invalid document construction result or parameters"));
        return created;
    }
    auto object_ptr = factory_ptr(in, cls, c);
    if (!in || !object_ptr || &object_ptr->GetClassInfo() != &cls)
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                               "invalid document construction result or parameters"));
    const auto checked = cls.validateFactoryResultImpl(*object_ptr, ctx);
    if (checked.encounteredError())
        return CResult<std::unique_ptr<CObject>>::propagateFailure(checked);
    return object_ptr;
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::unique_ptr<CObject> construct_document_object(std::istream& in, const CClassInfo& cls,
                                                          ParameterFactory factory_ptr,
                                                          const CContext& c) {
    CCallStackDebugContext ctx;
    auto result = construct_document_object_impl(in, cls, factory_ptr, c, ctx);
    if (result.encounteredError()) {
        const auto code = result.getError()->code();
        if (code == ErrorCode::INVALID_PROPERTY_STORAGE)
            throw std::invalid_argument(result.getError()->what());
        if (code == ErrorCode::INVALID_OBJECT_FACTORY_RESULT)
            throw std::logic_error(result.getError()->what());
        throw CLegacyException(result.shareError(), result.shareContext());
    }
    return ::lo6rs::detail::take_fresh_success(std::move(result));
}
#endif

/// Create a compatible placeholder and attach the original serialized class evidence.
/// The caller must first authorize the missing class and choose its native base.
[[nodiscard]] inline CResult<std::shared_ptr<CObject>>
construct_unknown_object_impl(std::string_view name, const CClassInfo& base, const CFormat& f,
                              const CContext& c, CCallStackDebugContext& ctx) {
    CCallStackDebugContext::CFrame frame(ctx,
                                         {"recover document object", {}, {}, std::string(name)});
    if (has_selected_profile(base, c))
        LO6RS_FAIL(ctx, CError(ErrorCode::REJECTED_GRAPH_CLASS,
                               "selected class profile cannot reconstruct an unknown class"));
    auto result = ::lo6rs::detail::make_unknown_impl(base, ctx);
    if (result.encounteredError())
        return CResult<std::shared_ptr<CObject>>::propagateFailure(result);
    auto object_ptr = ::lo6rs::detail::take_fresh_success(std::move(result));
    if (!object_ptr || !object_ptr->GetClassInfo().isA(base) ||
        has_selected_profile(object_ptr->GetClassInfo(), c))
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_OBJECT_FACTORY_RESULT,
                               "rejected unknown placeholder: " + std::string(name)));
    auto data_ptr = std::make_unique<CGenericData>();
    data_ptr->m_format = f.m_id;
    data_ptr->m_unknownClassName = name;
    data_ptr->m_unknownBase = CClassReference(&base);
    object_ptr->replaceGenericData(std::move(data_ptr));
    return memory::share(std::move(object_ptr));
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::shared_ptr<CObject> construct_unknown_object(std::string_view name,
                                                         const CClassInfo& base, const CFormat& f,
                                                         const CContext& c) {
    CCallStackDebugContext ctx;
    return legacy_result_value(construct_unknown_object_impl(name, base, f, c, ctx));
}
#endif
} // namespace lo6rs::serialization::detail
