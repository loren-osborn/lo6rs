/** @file
 * @brief Bounded section assembly, header validation and dependency-ordered decoding.
 */
#pragma once
#include <lo6rs/binary/session.hpp>

namespace lo6rs::serialization::binary_detail {
inline std::uint32_t flags(const BinaryConfiguration& f, bool graph, const Context& c) {
    // Stable bit assignments within revision 1. Evolution policy is reader-local.
    return static_cast<std::uint32_t>(f.strings) | (static_cast<std::uint32_t>(f.indices) << 3) |
           (static_cast<std::uint32_t>(f.schemas) << 4) |
           (static_cast<std::uint32_t>(f.framing) << 6) | (std::uint32_t(graph) << 7) |
           (std::uint32_t(dynamic_property_schema() != nullptr) << 8) |
           (static_cast<std::uint32_t>(f.collection_counts) << 9) |
           (static_cast<std::uint32_t>(f.integers) << 10) |
           (static_cast<std::uint32_t>(f.references) << 11) |
           (std::uint32_t(graph && c.object_identity == ObjectIdentityEncoding::address32) << 12) |
           (std::uint32_t(c.legacy_resource_name_domain) << 13) |
           (static_cast<std::uint32_t>(f.string_offsets) << 14) |
           (static_cast<std::uint32_t>(f.representation(BinaryStringRole::class_name)) << 15) |
           (static_cast<std::uint32_t>(f.representation(BinaryStringRole::schema)) << 17) |
           (static_cast<std::uint32_t>(f.representation(BinaryStringRole::enum_name)) << 19) |
           (static_cast<std::uint32_t>(f.representation(BinaryStringRole::resource_name)) << 21) |
           (std::uint32_t(f.custom_components()) << 23) |
           (std::uint32_t(!f.extra_sections.empty()) << 24);
}
enum class DocumentMode { graph, tree, forest, direct_object };
/// Borrowed compiled section layout; does not own native object reconstruction.
struct DocumentTransport {
    const BinaryConfiguration& f_;
    const SectionLayout& layout_;
    const StreamBinaryHeaderCodec& header_;
    std::size_t extent;
    std::size_t header_size() const noexcept { return extent; }
    void write(std::ostream& out, Session& session, const Context& c, DocumentMode mode,
               std::string objects) const {
        memory::Vector<std::string> sections(3 + f_.extra_sections.size());
        sections[2] = std::move(objects);
        if (f_.magic.empty()) {
            detail::literal(out, sections[2]);
            if (!out)
                throw Error("configured binary document write failed");
            return;
        }
        // Schemas may intern additional strings. Finalize them before the pool,
        // independent of physical section order; never revisit an object.
        for (auto i : layout_.plan.finalization_order()) {
            auto slot = layout_.slots[i];
            switch (slot) {
            case 2:
                break; // staged by the single traversal
            case 1:
                sections[1] = session.encode_classes(c);
                break;
            case 0:
                sections[0] = session.encode_strings(c);
                break;
            default:
                sections[slot] = session.encode_extra(layout_.extra_names[slot - 3], c);
                break;
            }
        }
        memory::Vector<std::uint64_t> offsets(sections.size());
        std::uint64_t total = header_size();
        for (auto slot : layout_.slots) {
            offsets[slot] = total;
            if (total > c.max_graph_bytes || sections[slot].size() > c.max_graph_bytes - total)
                throw Error("configured binary document byte budget exceeded");
            total += sections[slot].size();
        }
        StreamBinaryHeader header{f_.magic, f_.revision,
                                  binary_detail::flags(f_, mode == DocumentMode::graph, c) |
                                      (std::uint32_t(mode == DocumentMode::direct_object) << 25),
                                  std::move(offsets), total};
        // Stage and check the header before touching the destination, just like
        // the object payload. The component cannot overrun its declared extent.
        std::stringbuf header_buffer;
        auto header_remaining = header_size();
        detail::LimitedOutput header_limit(&header_buffer, header_remaining);
        std::ostream header_out(&header_limit);
        header_.write(header_out, header);
        if (!header_out || header_remaining)
            throw Error("binary header extent mismatch");
        detail::literal(out, std::move(header_buffer).str());
        for (auto slot : layout_.slots)
            detail::literal(out, sections[slot]);
        if (!out)
            throw Error("configured binary document write failed");
    }
    struct Parsed {
        std::string objects;
        BinaryDocumentInfo info;
    };
    Parsed parse(std::istream& in, binary_detail::Session& session, const Context& c,
                 std::optional<DocumentMode> mode) const {
        const bool inspect = !mode;
        const bool allow_empty_objects = inspect || mode == DocumentMode::forest;
        if (f_.magic.empty())
            throw Error("bare binary has no inspectable document header");
        if (c.max_graph_bytes < header_size())
            throw Error("binary header byte limit exceeded");
        detail::LimitedInput header_limit(in.rdbuf(), header_size());
        std::istream header_in(&header_limit);
        auto header = header_.read(header_in, f_.extra_sections.size());
        if (!header_in || header_limit.remaining() || header.magic != f_.magic ||
            header.revision != f_.revision)
            throw Error("invalid binary header, magic or revision");
        if (header.offsets.size() != 3 + f_.extra_sections.size())
            throw Error("binary header offset inventory mismatch");
        auto flags = header.flags;
        auto expected_flags =
            binary_detail::flags(f_, inspect ? bool(flags & 128) : mode == DocumentMode::graph, c) |
            (std::uint32_t(inspect ? bool(flags & (1u << 25)) : mode == DocumentMode::direct_object)
             << 25);
        if ((flags & 128) && (flags & (1u << 25)))
            throw Error("invalid binary document mode");
        constexpr std::uint32_t context_bits = (1u << 8) | (1u << 12) | (1u << 13);
        if ((flags ^ expected_flags) & ~(inspect ? context_bits : 0u))
            throw Error("binary document configuration or mode mismatch");
        auto offsets = std::move(header.offsets);
        auto total = header.total;
        if (total > c.max_graph_bytes || total < header_size())
            throw Error("binary document size limit exceeded");
        memory::Vector<std::string> sections(offsets.size());
        memory::Vector<bool> seen(offsets.size());
        std::uint64_t cursor = header_size();
        for (std::size_t j = 0; j < layout_.slots.size(); ++j) {
            auto i = layout_.slots[j];
            auto end = j + 1 == layout_.slots.size() ? total : offsets[layout_.slots[j + 1]];
            if (offsets[i] != cursor || end < cursor || end > total ||
                (end == cursor && i < 3 && !(allow_empty_objects && i == 2 && !(flags & 128))))
                throw Error("invalid binary section offsets");
            auto size = static_cast<std::size_t>(end - cursor);
            if (inspect && i == 2) {
                std::array<char, 4096> scratch{};
                while (size) {
                    auto chunk = std::min(size, scratch.size());
                    if (!in.read(scratch.data(), static_cast<std::streamsize>(chunk)))
                        throw Error("truncated binary object section");
                    size -= chunk;
                }
            } else
                sections[i] = binary_detail::bytes_read(in, size, c.max_graph_bytes);
            cursor = end;
            seen[i] = true;
        }
        for (std::size_t i = 0; i < offsets.size(); ++i)
            if (!seen[i] && offsets[i])
                throw Error("unexpected binary section offset");
        for (auto i : layout_.plan.read_order()) {
            auto slot = layout_.slots[i];
            switch (slot) {
            case 0:
                session.decode_strings(sections[0], c);
                break;
            case 1:
                session.decode_classes(sections[1], c, bool(flags & (1u << 8)));
                if (!inspect)
                    session.validate_dynamic_types(c);
                break;
            case 2:
                break; // reconstruction after schema preparation
            default:
                session.decode_extra(layout_.extra_names[slot - 3], sections[slot], c);
                break;
            }
        }
        BinaryDocumentInfo info;
        if (inspect)
            info = session.info();
        std::copy_n(offsets.begin(), 3, info.section_offsets.begin());
        if (inspect)
            for (std::size_t i = 3; i < offsets.size(); ++i)
                info.extra_section_offsets.emplace(layout_.extra_names[i - 3], offsets[i]);
        info.size = total;
        return {std::move(sections[2]), std::move(info)};
    }
};
} // namespace lo6rs::serialization::binary_detail
