/** @file
 * @brief Standalone counted dictionary storage and explicit host-provided sources.
 */
#pragma once
#include <lo6rs/binary/configuration.hpp>
#include <lo6rs/binary/io.hpp>
#include <lo6rs/detail/bounded_stream.hpp>
#include <sstream>

namespace lo6rs::serialization {
namespace binary_detail {
inline void
validate_stored_dictionary_codecs(const std::shared_ptr<const CStreamIndexCodec>& count_ptr,
                                  const std::shared_ptr<const CStreamStringCodec>& entry_ptr) {
    if (!count_ptr || !entry_ptr)
        throw CLegacyException("missing stored dictionary codec");
    require_stream_representation(count_ptr->representation(), StreamDocumentKind::BINARY);
    require_stream_representation(entry_ptr->representation(), StreamDocumentKind::BINARY);
    require_stream_index_boundary(count_ptr->boundaryContract());
    require_stream_boundary(entry_ptr->boundaryContract(),
                            StreamBoundaryContext::CONSECUTIVE_VALUES);
    if (entry_ptr->boundaryContract().m_kind == StreamBoundaryKind::SCHEMA_EXTENT ||
        entry_ptr->poolRequirement() != StreamPoolRequirement::NONE ||
        !entry_ptr->sectionDependencies().empty())
        throw CLegacyException("stored dictionary requires unavailable bootstrap knowledge");
}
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
    static void checkEntry(std::string_view entry, const CContext& c, std::size_t& remaining) {
        if (entry.size() > c.limits().m_maxString || entry.size() > remaining)
            throw CLegacyException("stored string dictionary entry limit exceeded");
        remaining -= entry.size();
    }

public:
    CStoredStringDictionaryCodec(std::shared_ptr<const CStreamIndexCodec> count_ptr,
                                 std::shared_ptr<const CStreamStringCodec> entry_ptr)
        : m_pCount(std::move(count_ptr)), m_pEntry(std::move(entry_ptr)) {
        binary_detail::validate_stored_dictionary_codecs(m_pCount, m_pEntry);
    }
    /// Capability of the complete stored representation, including count and entries.
    StreamRepresentation representation() const noexcept {
        return binary_detail::stored_dictionary_representation(*m_pCount, *m_pEntry);
    }
    std::string encode(const memory::Vector<std::string>& entries, const CContext& c = {}) const {
        if (entries.size() > c.limits().m_maxCollection)
            throw CLegacyException("stored string dictionary count limit exceeded");
        memory::UnorderedSet<std::string_view> unique;
        auto logical_remaining = c.limits().m_maxGraphBytes;
        for (const auto& entry : entries) {
            checkEntry(entry, c, logical_remaining);
            if (!unique.insert(entry).second)
                throw CLegacyException("duplicate stored string dictionary entry");
        }
        std::stringbuf buffer;
        auto physical_remaining = c.limits().m_maxGraphBytes;
        detail::CLimitedOutput limited(&buffer, physical_remaining);
        std::ostream out(&limited);
        m_pCount->write(out, entries.size());
        for (const auto& entry : entries) {
            if (!out)
                throw CLegacyException("stored string dictionary write failed");
            m_pEntry->write(out, entry, c, {});
        }
        if (!out)
            throw CLegacyException("stored string dictionary write failed");
        return std::move(buffer).str();
    }
    /// Stage and validate before publishing. Transport errors may partially write.
    void write(std::ostream& out, const memory::Vector<std::string>& entries,
               const CContext& c = {}) const {
        detail::literal(out, encode(entries, c));
        if (!out)
            throw CLegacyException("stored string dictionary transport failed");
    }
    /// Read exactly one externally supplied extent, leaving following bytes unread.
    /// Works with nonseekable streams; failure does not rewind the transport.
    memory::Vector<std::string> read(std::istream& in, std::size_t extent,
                                     const CContext& c = {}) const {
        if (!in || extent > c.limits().m_maxGraphBytes)
            throw CLegacyException("stored string dictionary physical limit exceeded");
        detail::CLimitedInput limited(in.rdbuf(), extent);
        std::istream bounded(&limited);
        const auto n = binary_detail::read_dictionary_count(bounded, *m_pCount, c);
        if (!bounded)
            throw CLegacyException("invalid stored string dictionary count");
        memory::Vector<std::string> entries;
        memory::UnorderedSet<std::string> unique;
        auto logical_remaining = c.limits().m_maxGraphBytes;
        for (std::size_t i = 0; i < n; ++i) {
            auto entry = m_pEntry->read(bounded, c, {});
            if (!bounded)
                throw CLegacyException("invalid stored string dictionary entry");
            checkEntry(entry, c, logical_remaining);
            if (!unique.insert(entry).second)
                throw CLegacyException("duplicate stored string dictionary entry");
            entries.push_back(std::move(entry));
        }
        if (limited.remaining())
            throw CLegacyException("stored string dictionary extent mismatch");
        binary_detail::require_end(bounded);
        return entries;
    }
    memory::Vector<std::string> decode(std::string_view bytes, const CContext& c = {}) const {
        if (bytes.size() > c.limits().m_maxGraphBytes)
            throw CLegacyException("stored string dictionary physical limit exceeded");
        std::istringstream in{std::string(bytes)};
        return read(in, bytes.size(), c);
    }
};
/// A trusted host supplies bytes from its chosen file, memory buffer or resource.
/// Nullopt means unavailable; malformed bytes are not treated as missing data.
using CExternalDictionaryBytesProvider = std::function<std::optional<std::string>(const CContext&)>;
/// Bridge independent storage to the existing external ordered string provider.
/// Both callback and codec are retained; no I/O occurs during configuration.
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
} // namespace lo6rs::serialization
