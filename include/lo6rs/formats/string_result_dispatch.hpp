/** @file
 * @brief Result-native strings for built-in formats and configured document sessions.
 */
#pragma once
#include <lo6rs/formats/descriptor.hpp>
#include <lo6rs/formats/string_read.hpp>
#include <lo6rs/formats/text_write.hpp>
#include <lo6rs/formats/binary.hpp>

namespace lo6rs::serialization {
struct CText;
struct CLegacyText;
} // namespace lo6rs::serialization
namespace lo6rs::serialization::detail {
inline bool native_string_format(ilcpl::CTypeId type) noexcept {
    return type == ilcpl::type_id<CLegacyText>() || type == ilcpl::type_id<CText>() ||
           type == ilcpl::type_id<CBinary>() || type == ilcpl::type_id<CWire>();
}
inline bool supports_string_result(const CFormat& f, const CContext&) noexcept {
    return native_string_format(f.m_type);
}
// Ordinary configured values prefer the stream binding. Explicit Binary schema
// roles belong to the document session; LegacyText ignores both overrides.
inline CResult<std::monostate>
write_native_string_result(std::ostream& out, std::string_view value, ilcpl::CTypeId type,
                           const CContext& c, CCallStackDebugContext& ctx,
                           StreamStringRole role = StreamStringRole::VALUE) {
    if (!native_string_format(type))
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "string format not migrated"));
    if (value.size() > c.limits().m_maxString)
        LO6RS_FAIL(ctx, CError(ErrorCode::STRING_LIMIT_EXCEEDED, "string limit exceeded"));
    if (type != ilcpl::type_id<CLegacyText>()) {
        const auto& execution = context_execution(c);
        if (type == ilcpl::type_id<CBinary>() && execution.m_pBinaryDocument &&
            role != StreamStringRole::VALUE)
            return execution.m_pBinaryDocument->writeStringImpl(out, value, c, ctx, role);
        if (execution.m_pStreamValues)
            return execution.m_pStreamValues->writeStringImpl(out, value, c, ctx);
        if (type == ilcpl::type_id<CBinary>() && execution.m_pBinaryDocument)
            return execution.m_pBinaryDocument->writeStringImpl(out, value, c, ctx, role);
    }
    if (type == ilcpl::type_id<CBinary>())
        return CBinary::stringWriteImpl(out, value, ctx);
    if (type == ilcpl::type_id<CWire>())
        return CWire::stringWriteImpl(out, value, ctx);
    return write_quoted_string_impl(out, value, ctx);
}
template <class S>
CResult<S> read_native_string_result(std::istream& in, S value, ilcpl::CTypeId type,
                                     const CContext& c, CCallStackDebugContext& ctx,
                                     StreamStringRole role = StreamStringRole::VALUE) {
    if (!native_string_format(type))
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "string format not migrated"));
    if (type != ilcpl::type_id<CLegacyText>()) {
        const auto& execution = context_execution(c);
        const bool document = type == ilcpl::type_id<CBinary>() && execution.m_pBinaryDocument;
        if (document || execution.m_pStreamValues) {
            auto decoded =
                document && (role != StreamStringRole::VALUE || !execution.m_pStreamValues)
                    ? execution.m_pBinaryDocument->readStringImpl(in, c, ctx, role)
                    : execution.m_pStreamValues->readStringImpl(in, c, ctx);
            if (decoded.encounteredError())
                return CResult<S>::propagateFailure(decoded);
            if (decoded.value().size() > c.limits().m_maxString ||
                decoded.value().size() > value.max_size())
                LO6RS_FAIL(ctx, CError(ErrorCode::STRING_LIMIT_EXCEEDED, "string limit exceeded"));
            value.assign(decoded.value().data(), decoded.value().size());
            return value;
        }
    }
    if (type == ilcpl::type_id<CBinary>())
        return CBinary::stringReadIntoImpl(in, c.limits().m_maxString, std::move(value), ctx);
    if (type == ilcpl::type_id<CWire>())
        return CWire::stringReadIntoImpl(in, c.limits().m_maxString, std::move(value), ctx);
    return read_quoted_string_impl(in, c.limits().m_maxString, std::move(value), ctx);
}
inline CResult<std::monostate>
write_string_result(std::ostream& out, std::string_view value, const CFormat& f, const CContext& c,
                    CCallStackDebugContext& ctx, StreamStringRole role = StreamStringRole::VALUE) {
    return write_native_string_result(out, value, f.m_type, c, ctx, role);
}
template <class S>
CResult<S> read_string_result(std::istream& in, S value, const CFormat& f, const CContext& c,
                              CCallStackDebugContext& ctx,
                              StreamStringRole role = StreamStringRole::VALUE) {
    return read_native_string_result(in, std::move(value), f.m_type, c, ctx, role);
}
} // namespace lo6rs::serialization::detail
