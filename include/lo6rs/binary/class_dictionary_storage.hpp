/** @file
 * @brief Standalone ordered class dictionary storage, independent of native bindings.
 */
#pragma once
#include <lo6rs/binary/dictionary_storage.hpp>
#include <lo6rs/binary/schema_fingerprints.hpp>
#include <lo6rs/binary/type_layout_codec.hpp>

namespace lo6rs::serialization {
/** Counted parent-first class layouts with independently chosen metadata codecs.
 * This representation contains class descriptions, not native factories or the
 * separate dynamic-property vocabulary. Parent references are slot plus one,
 * zero for no parent. The enclosing application selects the agreed codec and
 * physical extent. Loading a dictionary does not install any native classes.
 */
class CStoredClassDictionaryCodec {
    std::shared_ptr<const CStreamIndexCodec> m_pCount;
    std::shared_ptr<const CStreamStringCodec> m_pText;
    using Status = CResult<std::monostate>;
    using Mapping = memory::Vector<CBinaryClassLayout>;
    using MappingResult = CResult<Mapping>;
    struct CValidated {};
    CStoredClassDictionaryCodec(CValidated, std::shared_ptr<const CStreamIndexCodec> count_ptr,
                                std::shared_ptr<const CStreamStringCodec> text_ptr)
        : m_pCount(std::move(count_ptr)), m_pText(std::move(text_ptr)) {}
    Status putCountImpl(std::ostream& out, std::size_t count, const CContext& c,
                        CCallStackDebugContext& ctx) const {
        if (count > c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("stored class dictionary collection limit exceeded"));
        const auto status = m_pCount->writeImpl(out, count, ctx);
        if (status.encounteredError())
            return status;
        if (!out)
            LO6RS_FAIL(ctx, CError(ErrorCode::OUTPUT_FAILURE,
                                   "stored class dictionary count write failed"));
        return std::monostate{};
    }
    CResult<std::size_t> getCountImpl(std::istream& in, const CContext& c,
                                      CCallStackDebugContext& ctx) const {
        const auto count = binary_detail::read_dictionary_count_impl(in, *m_pCount, c, ctx);
        if (count.encounteredError())
            return count;
        if (!in)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::INPUT_FAILURE, "invalid stored class dictionary count"));
        return count;
    }
    Status putTextImpl(std::ostream& out, std::string_view text, const CContext& c,
                       CCallStackDebugContext& ctx) const {
        if (text.size() > c.limits().m_maxString)
            LO6RS_FAIL(ctx, CError(ErrorCode::STRING_LIMIT_EXCEEDED,
                                   "stored class metadata string limit exceeded"));
        const auto status = m_pText->writeImpl(out, text, c, {}, ctx);
        if (status.encounteredError())
            return status;
        if (!out)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::OUTPUT_FAILURE, "stored class metadata write failed"));
        return std::monostate{};
    }
    CResult<std::string> getTextImpl(std::istream& in, const CContext& c,
                                     CCallStackDebugContext& ctx) const {
        auto result = m_pText->readImpl(in, c, {}, ctx);
        if (result.encounteredError())
            return result;
        if (!in || result.value().size() > c.limits().m_maxString)
            LO6RS_FAIL(ctx, CError("invalid stored class metadata string"));
        return result;
    }
    static Status validateImpl(std::span<const CBinaryClassLayout> entries, const CContext& c,
                               CCallStackDebugContext& ctx) {
        if (entries.size() > c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("stored class dictionary count limit exceeded"));
        const auto canonical = canonical_class_dictionary_impl(
            entries, {c.limits().m_maxGraphBytes, c.limits().m_maxDepth}, ctx);
        if (canonical.encounteredError())
            return Status::propagateFailure(canonical);
        memory::Vector<std::size_t> flattened;
        for (const auto& entry : entries) {
            auto inherited = entry.m_parent ? flattened[*entry.m_parent] : 0;
            if (entry.m_properties.size() > c.limits().m_maxCollection - inherited)
                LO6RS_FAIL(ctx, CError("stored class inherited property limit exceeded"));
            flattened.push_back(inherited + entry.m_properties.size());
        }
        return std::monostate{};
    }

public:
    static CResult<CStoredClassDictionaryCodec>
    createImpl(std::shared_ptr<const CStreamIndexCodec> count_ptr,
               std::shared_ptr<const CStreamStringCodec> text_ptr, CCallStackDebugContext& ctx) {
        const auto valid =
            binary_detail::validate_stored_dictionary_codecs_impl(count_ptr, text_ptr, ctx);
        if (valid.encounteredError())
            return CResult<CStoredClassDictionaryCodec>::propagateFailure(valid);
        return CStoredClassDictionaryCodec(CValidated{}, std::move(count_ptr), std::move(text_ptr));
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CStoredClassDictionaryCodec(std::shared_ptr<const CStreamIndexCodec> count_ptr,
                                std::shared_ptr<const CStreamStringCodec> text_ptr)
        : CStoredClassDictionaryCodec(CValidated{}, std::move(count_ptr), std::move(text_ptr)) {
        binary_detail::validate_stored_dictionary_codecs(m_pCount, m_pText);
    }
#endif
    StreamRepresentation representation() const noexcept {
        return binary_detail::stored_dictionary_representation(*m_pCount, *m_pText);
    }
    CResult<std::string> encodeImpl(const Mapping& entries, const CContext& c,
                                    CCallStackDebugContext& ctx) const {
        using Result = CResult<std::string>;
        CCallStackDebugContext::CFrame frame(ctx, {"encode stored class dictionary"});
        if (const auto valid = validateImpl(entries, c, ctx); valid.encounteredError())
            return Result::propagateFailure(valid);
        std::stringbuf buffer;
        auto remaining = c.limits().m_maxGraphBytes;
        detail::CLimitedOutput limited(&buffer, remaining);
        std::ostream out(&limited);
        if (const auto status = putCountImpl(out, entries.size(), c, ctx);
            status.encounteredError())
            return Result::propagateFailure(status);
        auto write_text = [&](std::ostream& stream, std::string_view text) {
            return putTextImpl(stream, text, c, ctx);
        };
        for (const auto& entry : entries) {
            if (const auto status = write_text(out, entry.m_name); status.encounteredError())
                return Result::propagateFailure(status);
            if (const auto status =
                    putCountImpl(out, entry.m_parent ? *entry.m_parent + 1 : 0, c, ctx);
                status.encounteredError())
                return Result::propagateFailure(status);
            if (const auto status = putCountImpl(out, entry.m_properties.size(), c, ctx);
                status.encounteredError())
                return Result::propagateFailure(status);
            for (const auto& property : entry.m_properties) {
                if (const auto status = write_text(out, property.m_name); status.encounteredError())
                    return Result::propagateFailure(status);
                if (const auto status = binary_detail::write_type_layout_impl(
                        out, property.m_type, *m_pCount, c, c.limits().m_maxDepth, write_text, ctx);
                    status.encounteredError())
                    return Result::propagateFailure(status);
            }
        }
        return std::move(buffer).str();
    }
    /// Stage before output; transport failure may publish a partial byte sequence.
    Status writeImpl(std::ostream& out, const Mapping& entries, const CContext& c,
                     CCallStackDebugContext& ctx) const {
        const auto encoded = encodeImpl(entries, c, ctx);
        if (encoded.encounteredError())
            return Status::propagateFailure(encoded);
        return detail::write_bytes_impl(out, encoded.value(), ctx);
    }
    /// Read exactly one bounded extent; no seek or native class installation.
    MappingResult readImpl(std::istream& in, std::size_t extent, const CContext& c,
                           CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(ctx, {"read stored class dictionary"});
        if (!in || extent > c.limits().m_maxGraphBytes)
            LO6RS_FAIL(ctx, CError("stored class dictionary physical limit exceeded"));
        detail::CLimitedInput limited(in.rdbuf(), extent);
        std::istream bounded(&limited);
        const auto n = getCountImpl(bounded, c, ctx);
        if (n.encounteredError())
            return MappingResult::propagateFailure(n);
        Mapping result;
        auto read_text = [&](std::istream& stream) { return getTextImpl(stream, c, ctx); };
        for (std::size_t i = 0; i < n.value(); ++i) {
            auto name = read_text(bounded);
            if (name.encounteredError())
                return MappingResult::propagateFailure(name);
            const auto parent = getCountImpl(bounded, c, ctx);
            if (parent.encounteredError())
                return MappingResult::propagateFailure(parent);
            if (name.value().empty() || parent.value() > i)
                LO6RS_FAIL(ctx, CError("invalid stored class identity or parent"));
            CBinaryClassLayout entry{::lo6rs::detail::take_fresh_success(std::move(name)),
                                     parent.value() ? std::optional<std::size_t>(parent.value() - 1)
                                                    : std::nullopt,
                                     {}};
            const auto count = getCountImpl(bounded, c, ctx);
            if (count.encounteredError())
                return MappingResult::propagateFailure(count);
            for (std::size_t j = 0; j < count.value(); ++j) {
                auto field = read_text(bounded);
                if (field.encounteredError())
                    return MappingResult::propagateFailure(field);
                auto type = binary_detail::read_type_layout_impl(
                    bounded, *m_pCount, c, c.limits().m_maxDepth, read_text, ctx);
                if (type.encounteredError())
                    return MappingResult::propagateFailure(type);
                entry.m_properties.push_back(
                    {::lo6rs::detail::take_fresh_success(std::move(field)),
                     ::lo6rs::detail::take_fresh_success(std::move(type))});
            }
            result.push_back(std::move(entry));
        }
        if (limited.remaining())
            LO6RS_FAIL(ctx, CError("stored class dictionary extent mismatch"));
        if (const auto end = binary_detail::require_end_impl(bounded, ctx); end.encounteredError())
            return MappingResult::propagateFailure(end);
        if (const auto valid = validateImpl(result, c, ctx); valid.encounteredError())
            return MappingResult::propagateFailure(valid);
        return result;
    }
    MappingResult decodeImpl(std::string_view bytes, const CContext& c,
                             CCallStackDebugContext& ctx) const {
        if (bytes.size() > c.limits().m_maxGraphBytes)
            LO6RS_FAIL(ctx, CError("stored class dictionary physical limit exceeded"));
        std::istringstream in{std::string(bytes)};
        return readImpl(in, bytes.size(), c, ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    std::string encode(const Mapping& entries, const CContext& c = {}) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(encodeImpl(entries, c, ctx));
    }
    /// @exceptionsonly
    void write(std::ostream& out, const Mapping& entries, const CContext& c = {}) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(writeImpl(out, entries, c, ctx));
    }
    /// @exceptionsonly
    Mapping read(std::istream& in, std::size_t extent, const CContext& c = {}) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(readImpl(in, extent, c, ctx));
    }
    /// @exceptionsonly
    Mapping decode(std::string_view bytes, const CContext& c = {}) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(decodeImpl(bytes, c, ctx));
    }
#endif
};
/// Decode a host-selected storage source as the existing ordered class provider.
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline CExternalClassDictionaryProvider
stored_class_dictionary_provider(std::shared_ptr<const CStoredClassDictionaryCodec> codec_ptr,
                                 CExternalDictionaryBytesProvider source) {
    if (!codec_ptr || !source)
        throw CLegacyException("missing stored class dictionary source");
    return [codec_ptr = std::move(codec_ptr), source = std::move(source)](
               const CContext& c) -> std::optional<memory::Vector<CBinaryClassLayout>> {
        auto bytes = source(c);
        if (!bytes)
            return std::nullopt;
        return codec_ptr->decode(*bytes, c);
    };
}
#endif
} // namespace lo6rs::serialization
