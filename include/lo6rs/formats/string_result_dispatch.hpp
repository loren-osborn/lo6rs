/** @file
 * @brief Result-native strings for built-in formats without legacy sessions.
 */
#pragma once
#include <lo6rs/formats/descriptor.hpp>
#include <lo6rs/formats/string_read.hpp>
#include <lo6rs/formats/text_write.hpp>
#include <lo6rs/formats/binary.hpp>

namespace lo6rs::serialization {
struct CText;
struct CLegacyText;
}
namespace lo6rs::serialization::detail {
inline bool supports_string_result(const CFormat& f, const CContext& c) noexcept {
    if (f.m_type == ilcpl::type_id<CLegacyText>())
        return true;
    const auto& execution = context_execution(c);
    if (execution.m_pStreamValues)
        return false;
    if (f.m_type == ilcpl::type_id<CBinary>())
        return !execution.m_pBinaryDocument;
    return f.m_type == ilcpl::type_id<CText>() || f.m_type == ilcpl::type_id<CWire>();
}
inline CResult<std::monostate> write_string_result(std::ostream& out, std::string_view value,
    const CFormat& f, const CContext& c, CCallStackDebugContext& ctx) {
    if (!supports_string_result(f, c))
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "string session not migrated"));
    if (value.size() > c.limits().m_maxString)
        LO6RS_FAIL(ctx, CError(ErrorCode::STRING_LIMIT_EXCEEDED, "string limit exceeded"));
    if (f.m_type == ilcpl::type_id<CBinary>())
        return CBinary::stringWriteImpl(out, value, ctx);
    if (f.m_type == ilcpl::type_id<CWire>())
        return CWire::stringWriteImpl(out, value, ctx);
    return write_quoted_string_impl(out, value, ctx);
}
template <class S>
CResult<S> read_string_result(std::istream& in, S value, const CFormat& f,
    const CContext& c, CCallStackDebugContext& ctx) {
    if (!supports_string_result(f, c))
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "string session not migrated"));
    if (f.m_type == ilcpl::type_id<CBinary>())
        return CBinary::stringReadIntoImpl(in, c.limits().m_maxString, std::move(value), ctx);
    if (f.m_type == ilcpl::type_id<CWire>())
        return CWire::stringReadIntoImpl(in, c.limits().m_maxString, std::move(value), ctx);
    return read_quoted_string_impl(in, c.limits().m_maxString, std::move(value), ctx);
}
} // namespace lo6rs::serialization::detail
