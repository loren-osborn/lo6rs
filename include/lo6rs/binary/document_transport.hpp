/** @file
 * @brief Physical Binary header and section transport, independent of reconstruction.
 */
#pragma once
#include <lo6rs/binary/plan.hpp>
#include <lo6rs/binary/io.hpp>
#include <lo6rs/detail/bounded_stream.hpp>
#include <sstream>

namespace lo6rs::serialization::binary_detail {
enum class DocumentMode { GRAPH, TREE, FOREST, DIRECT_OBJECT };
inline constexpr std::uint32_t GRAPH_FLAG = 1u << 7;
inline constexpr std::uint32_t DYNAMIC_VOCABULARY_FLAG = 1u << 8;
inline constexpr std::uint32_t ADDRESS_IDENTITY_FLAG = 1u << 12;
inline constexpr std::uint32_t LEGACY_RESOURCE_FLAG = 1u << 13;
inline constexpr std::uint32_t DIRECT_OBJECT_FLAG = 1u << 25;
inline constexpr std::uint32_t CLASS_DICTIONARY_DIGEST_FLAG = 1u << 26;
inline constexpr std::uint32_t CLASS_DESCRIPTION_DIGEST_FLAG = 1u << 27;
inline constexpr std::uint32_t EXTERNAL_STRING_DICTIONARY_FLAG = 1u << 28;
inline constexpr std::uint32_t COUNTED_STRING_DICTIONARY_FLAG = 1u << 29;
inline constexpr std::uint32_t EXTERNAL_CLASS_DICTIONARY_FLAG = 1u << 30;
inline constexpr std::uint32_t INDEPENDENT_CLASS_DICTIONARY_FLAG = 1u << 31;
inline std::uint32_t flags(const CBinaryConfiguration& f, DocumentMode mode, const CContext& c,
                           bool has_dynamic_vocabulary_bool) {
    const bool graph_bool = mode == DocumentMode::GRAPH;
    // Stable bit assignments within revision 1. Evolution policy is reader-local.
    return static_cast<std::uint32_t>(f.m_strings) |
           (static_cast<std::uint32_t>(f.m_indices) << 3) |
           (static_cast<std::uint32_t>(f.m_schemas) << 4) |
           (static_cast<std::uint32_t>(f.m_framing) << 6) | (graph_bool ? GRAPH_FLAG : 0u) |
           (has_dynamic_vocabulary_bool ? DYNAMIC_VOCABULARY_FLAG : 0u) |
           (static_cast<std::uint32_t>(f.m_collectionCounts) << 9) |
           (static_cast<std::uint32_t>(f.m_integers) << 10) |
           (static_cast<std::uint32_t>(f.m_references) << 11) |
           (graph_bool && c.identityEncoding() == ObjectIdentityEncoding::ADDRESS32
                ? ADDRESS_IDENTITY_FLAG
                : 0u) |
           (c.policy().m_bLegacyResourceNameDomain ? LEGACY_RESOURCE_FLAG : 0u) |
           (static_cast<std::uint32_t>(f.m_stringOffsets) << 14) |
           (static_cast<std::uint32_t>(f.representation(StreamStringRole::CLASS_NAME)) << 15) |
           (static_cast<std::uint32_t>(f.representation(StreamStringRole::SCHEMA)) << 17) |
           (static_cast<std::uint32_t>(f.representation(StreamStringRole::ENUM_NAME)) << 19) |
           (static_cast<std::uint32_t>(f.representation(StreamStringRole::RESOURCE_NAME)) << 21) |
           (std::uint32_t(f.customComponents()) << 23) |
           (std::uint32_t(!f.m_extraSections.empty()) << 24) |
           (mode == DocumentMode::DIRECT_OBJECT ? DIRECT_OBJECT_FLAG : 0u) |
           (f.m_pClassDictionaryDigest ? CLASS_DICTIONARY_DIGEST_FLAG : 0u) |
           (f.m_pClassDescriptionDigest ? CLASS_DESCRIPTION_DIGEST_FLAG : 0u) |
           (f.m_externalStrings ? EXTERNAL_STRING_DICTIONARY_FLAG : 0u) |
           (f.m_pStringEntryComponent ? COUNTED_STRING_DICTIONARY_FLAG : 0u) |
           (f.m_externalClasses ? EXTERNAL_CLASS_DICTIONARY_FLAG : 0u) |
           (f.m_pClassStringComponent ? INDEPENDENT_CLASS_DICTIONARY_FLAG : 0u);
}
/// Sequential stream view over already owned, validated section bytes.
/// Views borrow the buffers; no seek, putback or contiguous document copy.
class CSectionBufferInput final : public std::streambuf {
    memory::Vector<std::string_view> m_segments;
    std::size_t m_size;
    std::size_t m_segment = 0, m_offset = 0;
    bool advance() noexcept {
        while (m_segment < m_segments.size() && m_offset == m_segments[m_segment].size()) {
            ++m_segment;
            m_offset = 0;
        }
        return m_segment < m_segments.size();
    }

protected:
    int_type underflow() override {
        return advance() ? traits_type::to_int_type(m_segments[m_segment][m_offset])
                         : traits_type::eof();
    }
    int_type uflow() override {
        auto ch = underflow();
        if (!traits_type::eq_int_type(ch, traits_type::eof()))
            ++m_offset;
        return ch;
    }
    std::streamsize xsgetn(char* buffer_ptr, std::streamsize n) override {
        if (n <= 0)
            return 0;
        auto remaining = static_cast<std::size_t>(n);
        while (remaining && advance()) {
            const auto segment = m_segments[m_segment];
            const auto count = std::min(remaining, segment.size() - m_offset);
            traits_type::copy(buffer_ptr, segment.data() + m_offset, count);
            buffer_ptr += count;
            m_offset += count;
            remaining -= count;
        }
        return n - static_cast<std::streamsize>(remaining);
    }

public:
    CSectionBufferInput(memory::Vector<std::string_view> segments, std::size_t size)
        : m_segments(std::move(segments)), m_size(size) {}
    CSectionBufferInput(const CSectionBufferInput&) = delete;
    CSectionBufferInput& operator=(const CSectionBufferInput&) = delete;
    std::size_t size() const noexcept {
        return m_size;
    }
};
/// Borrowed compiled section layout; does not own native object reconstruction.
struct CDocumentTransport {
    const CBinaryConfiguration& m_configuration;
    const CSectionLayout& m_layout;
    const CStreamBinaryHeaderCodec& m_header;
    std::size_t m_extent;
    std::size_t headerSize() const noexcept {
        return m_extent;
    }
    /// Calculate and stage the ordinary header without publishing any bytes.
    std::string encodeHeader(const memory::Vector<std::string>& sections, std::size_t max_bytes,
                             std::uint32_t flags) const {
        if (m_configuration.m_magic.empty() ||
            sections.size() != 3 + m_configuration.m_extraSections.size())
            throw CLegacyException("sectioned binary document required");
        memory::Vector<std::uint64_t> offsets(sections.size());
        std::uint64_t total = headerSize();
        for (auto slot : m_layout.m_slots) {
            offsets[slot] = total;
            if (total > max_bytes || sections[slot].size() > max_bytes - total)
                throw CLegacyException("configured binary document byte budget exceeded");
            total += sections[slot].size();
        }
        CStreamBinaryHeader header{m_configuration.m_magic, m_configuration.m_revision, flags,
                                   std::move(offsets), total};
        std::stringbuf header_buffer;
        auto header_remaining = headerSize();
        detail::CLimitedOutput header_limit(&header_buffer, header_remaining);
        std::ostream header_out(&header_limit);
        m_header.write(header_out, header);
        if (!header_out || header_remaining)
            throw CLegacyException("binary header extent mismatch");
        return std::move(header_buffer).str();
    }
    /// Assemble already encoded sections, without native schema or object knowledge.
    void write(std::ostream& out, const memory::Vector<std::string>& sections,
               std::size_t max_bytes, std::uint32_t flags) const {
        if (m_configuration.m_magic.empty()) {
            detail::literal(out, sections[2]);
            if (!out)
                throw CLegacyException("configured binary document write failed");
            return;
        }
        detail::literal(out, encodeHeader(sections, max_bytes, flags));
        for (auto slot : m_layout.m_slots)
            detail::literal(out, sections[slot]);
        if (!out)
            throw CLegacyException("configured binary document write failed");
    }
    CBinarySectionBuffers stage(memory::Vector<std::string> sections, std::size_t max_bytes,
                                std::uint32_t flags) const {
        CBinarySectionBuffers result;
        result.m_header = encodeHeader(sections, max_bytes, flags);
        for (std::size_t i = 0; i < m_layout.m_slots.size(); ++i)
            result.m_sections.emplace(m_layout.m_plan.sections()[i].m_name,
                                      std::move(sections[m_layout.m_slots[i]]));
        return result;
    }
    /// Parse an exact header before any payload is accessed.
    CStreamBinaryHeader readHeader(std::istream& in, std::size_t max_bytes) const {
        if (m_configuration.m_magic.empty())
            throw CLegacyException("bare binary has no inspectable document header");
        if (max_bytes < headerSize())
            throw CLegacyException("binary header byte limit exceeded");
        detail::CLimitedInput header_limit(in.rdbuf(), headerSize());
        std::istream header_in(&header_limit);
        auto header = m_header.read(header_in, m_configuration.m_extraSections.size());
        if (!header_in || header_limit.remaining() || header.m_magic != m_configuration.m_magic ||
            header.m_revision != m_configuration.m_revision)
            throw CLegacyException("invalid binary header, magic or revision");
        if (header.m_offsets.size() != 3 + m_configuration.m_extraSections.size())
            throw CLegacyException("binary header offset inventory mismatch");
        if ((header.m_flags & GRAPH_FLAG) && (header.m_flags & DIRECT_OBJECT_FLAG))
            throw CLegacyException("invalid binary document mode");
        return header;
    }
    /// Validate every offset, including disabled slots and empty auxiliary sections.
    memory::Vector<std::optional<std::size_t>> sectionSizes(const CStreamBinaryHeader& header,
                                                            std::size_t max_bytes,
                                                            bool allow_empty_objects_bool) const {
        const auto& offsets = header.m_offsets;
        const auto total = header.m_total;
        if (total > max_bytes || total < headerSize())
            throw CLegacyException("binary document size limit exceeded");
        memory::Vector<std::optional<std::size_t>> sizes(offsets.size());
        std::uint64_t cursor = headerSize();
        for (std::size_t j = 0; j < m_layout.m_slots.size(); ++j) {
            auto i = m_layout.m_slots[j];
            auto end = j + 1 == m_layout.m_slots.size() ? total : offsets[m_layout.m_slots[j + 1]];
            if (offsets[i] != cursor || end < cursor || end > total ||
                (end == cursor && i < 3 &&
                 !(allow_empty_objects_bool && i == 2 && !(header.m_flags & GRAPH_FLAG))))
                throw CLegacyException("invalid binary section offsets");
            sizes[i] = static_cast<std::size_t>(end - cursor);
            cursor = end;
        }
        for (std::size_t i = 0; i < offsets.size(); ++i)
            if (!sizes[i] && offsets[i])
                throw CLegacyException("unexpected binary section offset");
        return sizes;
    }
    CStreamBinaryHeader independentHeader(const std::string& bytes, std::size_t max_bytes) const {
        if (bytes.size() != headerSize())
            throw CLegacyException("invalid independent binary header extent");
        std::istringstream in(bytes);
        auto header = readHeader(in, max_bytes);
        require_end(in);
        return header;
    }
    /// Validate physical inventory without allocating a joined document.
    std::size_t validateBuffers(const CBinarySectionBuffers& buffers, std::size_t max_bytes) const {
        const auto header = independentHeader(buffers.m_header, max_bytes);
        const auto sizes = sectionSizes(header, max_bytes, true);
        if (buffers.m_sections.size() != m_layout.m_slots.size())
            throw CLegacyException("invalid independent binary section inventory");
        for (std::size_t i = 0; i < m_layout.m_slots.size(); ++i) {
            auto found = buffers.m_sections.find(m_layout.m_plan.sections()[i].m_name);
            if (found == buffers.m_sections.end() ||
                found->second.size() != *sizes[m_layout.m_slots[i]])
                throw CLegacyException("invalid independent binary section extent");
        }
        return static_cast<std::size_t>(header.m_total);
    }
    /// Validate all extents before joining. Semantic flags/content are checked by the reader.
    std::string join(const CBinarySectionBuffers& buffers, std::size_t max_bytes) const {
        const auto total = validateBuffers(buffers, max_bytes);
        std::string result = buffers.m_header;
        result.reserve(total);
        for (const auto& section : m_layout.m_plan.sections())
            result.append(buffers.m_sections.at(section.m_name));
        return result;
    }
    /// Borrow a sequential view of the validated buffers in physical order.
    CSectionBufferInput input(const CBinarySectionBuffers& buffers, std::size_t max_bytes) const {
        const auto total = validateBuffers(buffers, max_bytes);
        memory::Vector<std::string_view> segments;
        segments.reserve(1 + buffers.m_sections.size());
        segments.emplace_back(buffers.m_header);
        for (const auto& section : m_layout.m_plan.sections())
            segments.emplace_back(buffers.m_sections.at(section.m_name));
        return CSectionBufferInput(std::move(segments), total);
    }
    /// Read independently selected byte sources in physical section order.
    CBinarySectionBuffers load(std::string header_bytes, const BinarySectionSource& source,
                               std::size_t max_bytes) const {
        if (!source)
            throw CLegacyException("missing binary section source");
        const auto header = independentHeader(header_bytes, max_bytes);
        const auto sizes = sectionSizes(header, max_bytes, true);
        CBinarySectionBuffers result;
        result.m_header = std::move(header_bytes);
        for (std::size_t i = 0; i < m_layout.m_slots.size(); ++i) {
            const auto& name = m_layout.m_plan.sections()[i].m_name;
            const auto extent = *sizes[m_layout.m_slots[i]];
            auto bytes = source(name, extent);
            if (!bytes || bytes->size() != extent)
                throw CLegacyException("missing or incorrect independent binary section extent");
            result.m_sections.emplace(name, std::move(*bytes));
        }
        return result;
    }
    /// Validate before touching the host transaction. Roll back every failed publication.
    void publish(const CBinarySectionBuffers& buffers, CBinarySectionDestination& destination,
                 std::size_t max_bytes) const {
        (void)validateBuffers(buffers, max_bytes);
        try {
            destination.stageHeader(buffers.m_header);
            for (const auto& section : m_layout.m_plan.sections())
                destination.stageSection(section.m_name, buffers.m_sections.at(section.m_name));
            destination.commit();
        } catch (...) {
            destination.rollback();
            throw;
        }
    }
    struct CParsedSections {
        CStreamBinaryHeader m_header;
        memory::Vector<std::string> m_sections;
    };
    /// Validate the entire directory before consuming any section payload.
    /// Inspection discards the object section without constructing native objects.
    CParsedSections read(std::istream& in, std::size_t max_bytes, std::optional<DocumentMode> mode,
                         std::uint32_t expected_flags) const {
        const bool inspect_bool = !mode;
        const bool allow_empty_objects_bool = inspect_bool || mode == DocumentMode::FOREST;
        auto header = readHeader(in, max_bytes);
        const auto flags = header.m_flags;
        // Inspection has no native graph/identity/schema context. All other
        // representation bits are still checked against the compiled profile.
        constexpr auto INSPECT_BITS = GRAPH_FLAG | DIRECT_OBJECT_FLAG | DYNAMIC_VOCABULARY_FLAG |
                                      ADDRESS_IDENTITY_FLAG | LEGACY_RESOURCE_FLAG;
        if ((flags ^ expected_flags) & ~(inspect_bool ? INSPECT_BITS : 0u))
            throw CLegacyException("binary document configuration or mode mismatch");
        const auto sizes = sectionSizes(header, max_bytes, allow_empty_objects_bool);
        memory::Vector<std::string> sections(sizes.size());
        for (auto i : m_layout.m_slots) {
            auto size = *sizes[i];
            if (inspect_bool && i == 2) {
                std::array<char, 4096> scratch{};
                while (size) {
                    auto chunk = std::min(size, scratch.size());
                    if (!in.read(scratch.data(), static_cast<std::streamsize>(chunk)))
                        throw CLegacyException("truncated binary object section");
                    size -= chunk;
                }
            } else
                sections[i] = bytes_read(in, size, max_bytes);
        }
        return {std::move(header), std::move(sections)};
    }
};
} // namespace lo6rs::serialization::binary_detail
