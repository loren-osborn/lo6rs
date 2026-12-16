/** @file
 * @brief Standalone counted dictionary storage and explicit host-provided sources.
 */
#pragma once
#include <lo6rs/binary/dictionary_providers.hpp>
#include <lo6rs/stream/strings.hpp>
#include <lo6rs/binary/io.hpp>
#include <lo6rs/detail/bounded_stream.hpp>
#include <sstream>

namespace lo6rs::serialization {
namespace binary_detail {
inline CResult<std::monostate>
validate_stored_dictionary_codecs_impl(const std::shared_ptr<const CStreamIndexCodec>& count_ptr,
                                       const std::shared_ptr<const CStreamStringCodec>& entry_ptr,
                                       CCallStackDebugContext& ctx) {
    if (!count_ptr || !entry_ptr)
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                               "missing stored dictionary codec"));
    if (const auto status = stream_detail::require_representation_impl(
            count_ptr->representation(), StreamDocumentKind::BINARY, ctx);
        status.encounteredError())
        return status;
    if (const auto status = stream_detail::require_representation_impl(
            entry_ptr->representation(), StreamDocumentKind::BINARY, ctx);
        status.encounteredError())
        return status;
    if (const auto status =
            stream_detail::require_index_boundary_impl(count_ptr->boundaryContract(), ctx);
        status.encounteredError())
        return status;
    if (const auto status = stream_detail::require_boundary_impl(
            entry_ptr->boundaryContract(), StreamBoundaryContext::CONSECUTIVE_VALUES, ctx);
        status.encounteredError())
        return status;
    if (entry_ptr->boundaryContract().m_kind == StreamBoundaryKind::SCHEMA_EXTENT ||
        entry_ptr->poolRequirement() != StreamPoolRequirement::NONE ||
        !entry_ptr->sectionDependencies().empty())
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                               "stored dictionary requires unavailable bootstrap knowledge"));
    return std::monostate{};
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline void
validate_stored_dictionary_codecs(const std::shared_ptr<const CStreamIndexCodec>& count_ptr,
                                  const std::shared_ptr<const CStreamStringCodec>& entry_ptr) {
    CCallStackDebugContext ctx;
    (void)detail::legacy_result_value(
        validate_stored_dictionary_codecs_impl(count_ptr, entry_ptr, ctx));
}
#endif
inline StreamRepresentation
stored_dictionary_representation(const CStreamIndexCodec& count,
                                 const CStreamStringCodec& entry) noexcept {
    return count.representation() == StreamRepresentation::TEXT_COMPATIBLE &&
                   entry.representation() == StreamRepresentation::TEXT_COMPATIBLE
               ? StreamRepresentation::TEXT_COMPATIBLE
               : StreamRepresentation::BINARY_ONLY;
}
} // namespace binary_detail
/** Independently encoded ordered string mapping. The count and entry codecs
 * must be self-delimiting and cannot borrow the dictionary being decoded.
 * Physical extent and logical entry/string limits are enforced independently.
 * The caller selects the physical stream; this codec never opens a path.
 */
class CStoredStringDictionaryCodec {
    std::shared_ptr<const CStreamIndexCodec> m_pCount;
    std::shared_ptr<const CStreamStringCodec> m_pEntry;
    struct CValidated {};
    CStoredStringDictionaryCodec(CValidated, std::shared_ptr<const CStreamIndexCodec> count_ptr,
                                 std::shared_ptr<const CStreamStringCodec> entry_ptr)
        : m_pCount(std::move(count_ptr)), m_pEntry(std::move(entry_ptr)) {}
    static CResult<std::monostate> checkEntryImpl(std::string_view entry, const CContext& c,
                                                  std::size_t& remaining,
                                                  CCallStackDebugContext& ctx) {
        if (entry.size() > c.limits().m_maxString || entry.size() > remaining)
            LO6RS_FAIL(ctx, CError(ErrorCode::STRING_LIMIT_EXCEEDED,
                                   "stored string dictionary entry limit exceeded"));
        remaining -= entry.size();
        return std::monostate{};
    }

public:
    static CResult<CStoredStringDictionaryCodec>
    createImpl(std::shared_ptr<const CStreamIndexCodec> count_ptr,
               std::shared_ptr<const CStreamStringCodec> entry_ptr, CCallStackDebugContext& ctx) {
        const auto valid =
            binary_detail::validate_stored_dictionary_codecs_impl(count_ptr, entry_ptr, ctx);
        if (valid.encounteredError())
            return CResult<CStoredStringDictionaryCodec>::propagateFailure(valid);
        return CStoredStringDictionaryCodec(CValidated{}, std::move(count_ptr),
                                            std::move(entry_ptr));
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CStoredStringDictionaryCodec(std::shared_ptr<const CStreamIndexCodec> count_ptr,
                                 std::shared_ptr<const CStreamStringCodec> entry_ptr)
        : CStoredStringDictionaryCodec(CValidated{}, std::move(count_ptr), std::move(entry_ptr)) {
        binary_detail::validate_stored_dictionary_codecs(m_pCount, m_pEntry);
    }
#endif
    /// Capability of the complete stored representation, including count and entries.
    StreamRepresentation representation() const noexcept {
        return binary_detail::stored_dictionary_representation(*m_pCount, *m_pEntry);
    }
    CResult<std::string> encodeImpl(const memory::Vector<std::string>& entries, const CContext& c,
                                    CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(ctx, {"encode stored string dictionary"});
        if (entries.size() > c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError(ErrorCode::OUTPUT_SIZE_EXCEEDED,
                                   "stored string dictionary count limit exceeded"));
        memory::UnorderedSet<std::string_view> unique;
        auto logical_remaining = c.limits().m_maxGraphBytes;
        for (const auto& entry : entries) {
            const auto valid = checkEntryImpl(entry, c, logical_remaining, ctx);
            if (valid.encounteredError())
                return CResult<std::string>::propagateFailure(valid);
            if (!unique.insert(entry).second)
                LO6RS_FAIL(ctx, CError("duplicate stored string dictionary entry"));
        }
        std::stringbuf buffer;
        auto physical_remaining = c.limits().m_maxGraphBytes;
        detail::CLimitedOutput limited(&buffer, physical_remaining);
        std::ostream out(&limited);
        auto status = m_pCount->writeImpl(out, entries.size(), ctx);
        if (status.encounteredError())
            return CResult<std::string>::propagateFailure(status);
        for (const auto& entry : entries) {
            if (!out)
                LO6RS_FAIL(ctx, CError(ErrorCode::OUTPUT_FAILURE,
                                       "stored string dictionary write failed"));
            const auto written = m_pEntry->writeImpl(out, entry, c, {}, ctx);
            if (written.encounteredError())
                return CResult<std::string>::propagateFailure(written);
        }
        if (!out)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::OUTPUT_FAILURE, "stored string dictionary write failed"));
        return std::move(buffer).str();
    }
    /// Stage and validate before publishing. Transport errors may partially write.
    CResult<std::monostate> writeImpl(std::ostream& out, const memory::Vector<std::string>& entries,
                                      const CContext& c, CCallStackDebugContext& ctx) const {
        auto bytes = encodeImpl(entries, c, ctx);
        if (bytes.encounteredError())
            return CResult<std::monostate>::propagateFailure(bytes);
        return detail::write_bytes_impl(out, bytes.value(), ctx);
    }
    /// Read exactly one externally supplied extent, leaving following bytes unread.
    /// Works with nonseekable streams; failure does not rewind the transport.
    CResult<memory::Vector<std::string>> readImpl(std::istream& in, std::size_t extent,
                                                  const CContext& c,
                                                  CCallStackDebugContext& ctx) const {
        using Result = CResult<memory::Vector<std::string>>;
        CCallStackDebugContext::CFrame frame(ctx, {"read stored string dictionary"});
        if (!in || extent > c.limits().m_maxGraphBytes)
            LO6RS_FAIL(ctx, CError(ErrorCode::INPUT_FAILURE,
                                   "stored string dictionary physical limit exceeded"));
        detail::CLimitedInput limited(in.rdbuf(), extent);
        std::istream bounded(&limited);
        const auto n = binary_detail::read_dictionary_count_impl(bounded, *m_pCount, c, ctx);
        if (n.encounteredError())
            return Result::propagateFailure(n);
        if (!bounded)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::INPUT_FAILURE, "invalid stored string dictionary count"));
        memory::Vector<std::string> entries;
        memory::UnorderedSet<std::string> unique;
        auto logical_remaining = c.limits().m_maxGraphBytes;
        for (std::size_t i = 0; i < n.value(); ++i) {
            auto entry = m_pEntry->readImpl(bounded, c, {}, ctx);
            if (entry.encounteredError())
                return Result::propagateFailure(entry);
            if (!bounded)
                LO6RS_FAIL(ctx, CError(ErrorCode::INPUT_FAILURE,
                                       "invalid stored string dictionary entry"));
            const auto valid = checkEntryImpl(entry.value(), c, logical_remaining, ctx);
            if (valid.encounteredError())
                return Result::propagateFailure(valid);
            if (!unique.insert(entry.value()).second)
                LO6RS_FAIL(ctx, CError("duplicate stored string dictionary entry"));
            entries.push_back(::lo6rs::detail::take_fresh_success(std::move(entry)));
        }
        if (limited.remaining())
            LO6RS_FAIL(
                ctx, CError(ErrorCode::INPUT_FAILURE, "stored string dictionary extent mismatch"));
        const auto end = binary_detail::require_end_impl(bounded, ctx);
        if (end.encounteredError())
            return Result::propagateFailure(end);
        return entries;
    }
    CResult<memory::Vector<std::string>> decodeImpl(std::string_view bytes, const CContext& c,
                                                    CCallStackDebugContext& ctx) const {
        if (bytes.size() > c.limits().m_maxGraphBytes)
            LO6RS_FAIL(ctx, CError(ErrorCode::STRING_LIMIT_EXCEEDED,
                                   "stored string dictionary physical limit exceeded"));
        std::istringstream in{std::string(bytes)};
        return readImpl(in, bytes.size(), c, ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    // Temporary compatibility entry points for unmigrated document/Wire callers.
    /// @exceptionsonly
    std::string encode(const memory::Vector<std::string>& entries, const CContext& c = {}) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(encodeImpl(entries, c, ctx));
    }
    /// @exceptionsonly
    void write(std::ostream& out, const memory::Vector<std::string>& entries,
               const CContext& c = {}) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(writeImpl(out, entries, c, ctx));
    }
    /// @exceptionsonly
    memory::Vector<std::string> read(std::istream& in, std::size_t extent,
                                     const CContext& c = {}) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(readImpl(in, extent, c, ctx));
    }
    /// @exceptionsonly
    memory::Vector<std::string> decode(std::string_view bytes, const CContext& c = {}) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(decodeImpl(bytes, c, ctx));
    }
#endif
};
/// A trusted host supplies bytes from its chosen file, memory buffer or resource.
/// Nullopt means unavailable; malformed bytes are not treated as missing data.
using CExternalDictionaryBytesProvider = std::function<std::optional<std::string>(const CContext&)>;
/// Bridge independent storage to the existing external ordered string provider.
/// Both callback and codec are retained; no I/O occurs during configuration.
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline CExternalStringDictionaryProvider
stored_string_dictionary_provider(std::shared_ptr<const CStoredStringDictionaryCodec> codec_ptr,
                                  CExternalDictionaryBytesProvider source) {
    if (!codec_ptr || !source)
        throw CLegacyException("missing stored string dictionary source");
    return [codec_ptr = std::move(codec_ptr), source = std::move(source)](
               const CContext& c) -> std::optional<memory::Vector<std::string>> {
        auto bytes = source(c);
        if (!bytes)
            return std::nullopt;
        return codec_ptr->decode(*bytes, c);
    };
}
#endif
} // namespace lo6rs::serialization
