/** @file
 * @brief Result-native configured Binary string-section encoding and decoding.
 */
#pragma once
#include <lo6rs/binary/digest_io.hpp>
#include <lo6rs/binary/schema_fingerprints.hpp>
#include <lo6rs/binary/string_dictionary.hpp>
#include <lo6rs/stream/strings.hpp>

namespace lo6rs::serialization::binary_detail {
// The surrounding document plan also validates these combinations. Keep the
// section boundary independently usable and reject an incomplete codec pair.
inline CResult<std::monostate>
validate_string_section_codecs_impl(const CStreamIndexCodec* count_ptr,
                                    const CStreamStringCodec* entry_ptr,
                                    const CStreamDigest* digest_ptr, CCallStackDebugContext& ctx) {
    if (bool(count_ptr) != bool(entry_ptr) || (digest_ptr && entry_ptr))
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                               "invalid Binary string section codecs"));
    return std::monostate{};
}

/// Build a complete section before exposing its bytes. A digest denotes an
/// external fixed mapping; a count/entry pair denotes a counted embedded pool.
[[nodiscard]] inline CResult<std::string>
encode_string_section_impl(const CStringDictionary& strings, const CStreamIndexCodec* count_ptr,
                           const CStreamStringCodec* entry_ptr, const CStreamDigest* digest_ptr,
                           const CContext& c, CCallStackDebugContext& ctx) {
    CCallStackDebugContext::CFrame frame(ctx, {"encode configured Binary string section"});
    const auto valid = validate_string_section_codecs_impl(count_ptr, entry_ptr, digest_ptr, ctx);
    if (valid.encounteredError())
        return CResult<std::string>::propagateFailure(valid);
    if (!digest_ptr && !entry_ptr)
        return strings.encodeStringsImpl(c, ctx);
    const auto entries = strings.snapshot();
    std::stringbuf buffer;
    auto remaining = c.limits().m_maxGraphBytes;
    detail::CLimitedOutput bounded(&buffer, remaining);
    std::ostream out(&bounded);
    if (digest_ptr) {
        const auto candidate = canonical_string_dictionary_impl(
            entries, {c.limits().m_maxGraphBytes, c.limits().m_maxDepth}, ctx);
        if (candidate.encounteredError())
            return CResult<std::string>::propagateFailure(candidate);
        const auto status = write_digest_evidence_impl(out, *digest_ptr, candidate.value(), c, ctx);
        if (status.encounteredError())
            return CResult<std::string>::propagateFailure(status);
    } else {
        if (entries.size() > c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError(ErrorCode::OUTPUT_SIZE_EXCEEDED,
                                   "counted string dictionary count limit exceeded"));
        auto status = count_ptr->writeImpl(out, entries.size(), ctx);
        if (status.encounteredError())
            return CResult<std::string>::propagateFailure(status);
        auto logical_remaining = c.limits().m_maxGraphBytes;
        for (const auto& entry : entries) {
            if (entry.size() > c.limits().m_maxString || entry.size() > logical_remaining)
                LO6RS_FAIL(ctx, CError(ErrorCode::OUTPUT_SIZE_EXCEEDED,
                                       "counted string dictionary entry limit exceeded"));
            logical_remaining -= entry.size();
            const auto written = entry_ptr->writeImpl(out, entry, c, {}, ctx);
            if (written.encounteredError())
                return CResult<std::string>::propagateFailure(written);
            if (!out)
                LO6RS_FAIL(ctx,
                           CError(ErrorCode::OUTPUT_FAILURE, "binary string section write failed"));
        }
    }
    if (!out)
        LO6RS_FAIL(ctx, CError(ErrorCode::OUTPUT_FAILURE, "binary string section write failed"));
    return std::move(buffer).str();
}

/// Decode a complete section. The dictionary remains unchanged on a rejected
/// counted section or external digest, including trailing data. The external
/// entries come from the trusted host, never from the evidence record itself.
[[nodiscard]] inline CResult<std::optional<CDigestEvidence>>
decode_string_section_impl(CStringDictionary& strings, std::string_view bytes,
                           const CStreamIndexCodec* count_ptr, const CStreamStringCodec* entry_ptr,
                           const CStreamDigest* digest_ptr,
                           const memory::Vector<std::string>* external_ptr, const CContext& c,
                           CCallStackDebugContext& ctx) {
    using Result = CResult<std::optional<CDigestEvidence>>;
    CCallStackDebugContext::CFrame frame(ctx, {"decode configured Binary string section"});
    const auto valid = validate_string_section_codecs_impl(count_ptr, entry_ptr, digest_ptr, ctx);
    if (valid.encounteredError())
        return Result::propagateFailure(valid);
    if (bytes.size() > c.limits().m_maxGraphBytes)
        LO6RS_FAIL(ctx, CError(ErrorCode::STRING_LIMIT_EXCEEDED,
                               "binary string section byte limit exceeded"));
    if (!digest_ptr && !entry_ptr) {
        const auto status = strings.decodeStringsImpl(bytes, c, ctx);
        if (status.encounteredError())
            return Result::propagateFailure(status);
        return std::optional<CDigestEvidence>{};
    }
    std::istringstream in{std::string(bytes)};
    if (digest_ptr) {
        if (!external_ptr)
            LO6RS_FAIL(ctx, CError("external string dictionary unavailable"));
        // Check the caller's supplied mapping bounds before digest computation.
        if (external_ptr->size() > c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError(ErrorCode::STRING_LIMIT_EXCEEDED,
                                   "external string dictionary count limit exceeded"));
        for (const auto& entry : *external_ptr)
            if (entry.size() > c.limits().m_maxString)
                LO6RS_FAIL(ctx, CError(ErrorCode::STRING_LIMIT_EXCEEDED,
                                       "external string dictionary entry limit exceeded"));
        const auto candidate = canonical_string_dictionary_impl(
            *external_ptr, {c.limits().m_maxGraphBytes, c.limits().m_maxDepth}, ctx);
        if (candidate.encounteredError())
            return Result::propagateFailure(candidate);
        auto evidence = read_verified_digest_impl(in, *digest_ptr, candidate.value(), c, ctx);
        if (evidence.encounteredError())
            return Result::propagateFailure(evidence);
        const auto end = require_end_impl(in, ctx);
        if (end.encounteredError())
            return Result::propagateFailure(end);
        const auto installed = strings.installFixedImpl(*external_ptr, c, ctx);
        if (installed.encounteredError())
            return Result::propagateFailure(installed);
        return std::optional<CDigestEvidence>(
            ::lo6rs::detail::take_fresh_success(std::move(evidence)));
    }
    const auto count = read_dictionary_count_impl(in, *count_ptr, c, ctx);
    if (count.encounteredError())
        return Result::propagateFailure(count);
    memory::Vector<std::string> entries;
    auto remaining = c.limits().m_maxGraphBytes;
    for (std::size_t i = 0; i < count.value(); ++i) {
        auto entry = entry_ptr->readImpl(in, c, {}, ctx);
        if (entry.encounteredError())
            return Result::propagateFailure(entry);
        if (!in || entry.value().size() > c.limits().m_maxString ||
            entry.value().size() > remaining)
            LO6RS_FAIL(ctx, CError(ErrorCode::STRING_LIMIT_EXCEEDED,
                                   "counted string dictionary entry limit exceeded"));
        remaining -= entry.value().size();
        entries.push_back(::lo6rs::detail::take_fresh_success(std::move(entry)));
    }
    const auto end = require_end_impl(in, ctx);
    if (end.encounteredError())
        return Result::propagateFailure(end);
    const auto installed = strings.installFixedImpl(entries, c, ctx);
    if (installed.encounteredError())
        return Result::propagateFailure(installed);
    return std::optional<CDigestEvidence>{};
}
} // namespace lo6rs::serialization::binary_detail
