/** @file
 * @brief Shared result-native recursive type-layout framing.
 */
#pragma once
#include <lo6rs/binary/layouts.hpp>
#include <lo6rs/binary/io.hpp>

namespace lo6rs::serialization::binary_detail {
// Text encoding is a caller-selected policy (standalone or document session).
// Count encoding and recursive extent validation are common to both paths.
template <class WriteText>
CResult<std::monostate> write_type_layout_impl(std::ostream& out, const CBinaryTypeLayout& type,
                                               const CStreamIndexCodec& count, const CContext& c,
                                               std::size_t depth, const WriteText& write_text,
                                               CCallStackDebugContext& ctx) {
    if (!depth || type.m_tag.empty() || type.m_settings.size() > c.limits().m_maxCollection ||
        type.m_children.size() > c.limits().m_maxCollection)
        LO6RS_FAIL(ctx, CError("invalid binary type description"));
    if (const auto status = write_text(out, type.m_tag); status.encounteredError())
        return status;
    if (const auto status = count.writeImpl(out, type.m_settings.size(), ctx);
        status.encounteredError())
        return status;
    if (!out)
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::OUTPUT_FAILURE, "binary type description count write failed"));
    for (const auto& setting : type.m_settings)
        if (const auto status = write_text(out, setting); status.encounteredError())
            return status;
    if (const auto status = count.writeImpl(out, type.m_children.size(), ctx);
        status.encounteredError())
        return status;
    if (!out)
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::OUTPUT_FAILURE, "binary type description count write failed"));
    for (const auto& child : type.m_children)
        if (const auto status =
                write_type_layout_impl(out, child, count, c, depth - 1, write_text, ctx);
            status.encounteredError())
            return status;
    if (!out)
        LO6RS_FAIL(ctx, CError(ErrorCode::OUTPUT_FAILURE, "binary type description write failed"));
    return std::monostate{};
}

template <class ReadText>
CResult<CBinaryTypeLayout>
read_type_layout_impl(std::istream& in, const CStreamIndexCodec& count, const CContext& c,
                      std::size_t depth, const ReadText& read_text, CCallStackDebugContext& ctx) {
    using Result = CResult<CBinaryTypeLayout>;
    if (!depth)
        LO6RS_FAIL(ctx, CError("binary type description depth exceeded"));
    auto tag = read_text(in);
    if (tag.encounteredError())
        return Result::propagateFailure(tag);
    if (tag.value().empty())
        LO6RS_FAIL(ctx, CError("empty binary type tag"));
    CBinaryTypeLayout type{::lo6rs::detail::take_fresh_success(std::move(tag)), {}, {}};
    const auto settings = read_dictionary_count_impl(in, count, c, ctx);
    if (settings.encounteredError())
        return Result::propagateFailure(settings);
    if (!in)
        LO6RS_FAIL(ctx, CError(ErrorCode::INPUT_FAILURE, "invalid binary type settings count"));
    for (std::size_t i = 0; i < settings.value(); ++i) {
        auto setting = read_text(in);
        if (setting.encounteredError())
            return Result::propagateFailure(setting);
        type.m_settings.push_back(::lo6rs::detail::take_fresh_success(std::move(setting)));
    }
    const auto children = read_dictionary_count_impl(in, count, c, ctx);
    if (children.encounteredError())
        return Result::propagateFailure(children);
    if (!in)
        LO6RS_FAIL(ctx, CError(ErrorCode::INPUT_FAILURE, "invalid binary type children count"));
    for (std::size_t i = 0; i < children.value(); ++i) {
        auto child = read_type_layout_impl(in, count, c, depth - 1, read_text, ctx);
        if (child.encounteredError())
            return Result::propagateFailure(child);
        type.m_children.push_back(::lo6rs::detail::take_fresh_success(std::move(child)));
    }
    if (!in)
        LO6RS_FAIL(ctx, CError(ErrorCode::INPUT_FAILURE, "invalid binary type description"));
    return type;
}
} // namespace lo6rs::serialization::binary_detail
