/** @file
 * @brief Fixed-extent Binary header contract and the standard LO6B encoding.
 */
#pragma once
#include <lo6rs/formats/integer_io.hpp>
#include <lo6rs/formats/byte_io.hpp>
#include <lo6rs/stream/boundaries.hpp>
#include <lo6rs/memory.hpp>
#include <limits>

namespace lo6rs::serialization {
// The semantic header is independent of the physical header encoding.
// Offsets use canonical slots (strings, classes, objects, then extra sections).
// A header component has a fixed extent for a compiled section inventory.
struct CStreamBinaryHeader {
    std::string m_magic;
    std::uint32_t m_revision{};
    std::uint32_t m_flags{};
    memory::Vector<std::uint64_t> m_offsets;
    std::uint64_t m_total{};
};
/// Physical header codec; extent must match both read and write exactly.
class CStreamBinaryHeaderCodec {
public:
    virtual ~CStreamBinaryHeaderCodec() = default;
    /// Encoded byte extent for the agreed number of auxiliary sections.
    virtual std::size_t extent(std::size_t extra_sections) const = 0;
    virtual StreamRepresentation representation() const noexcept = 0;
    /// Write only the header; offsets and flags are computed by the document transport.
    virtual void write(std::ostream&, const CStreamBinaryHeader&) const = 0;
    /// Decode exactly extent(extra_sections) bytes. Common validation follows decoding.
    virtual CStreamBinaryHeader read(std::istream&, std::size_t extra_sections) const = 0;
};
namespace binary_detail {
class CDefaultHeader final : public CStreamBinaryHeaderCodec {
public:
    std::size_t extent(std::size_t extra) const override {
        if (extra > (std::numeric_limits<std::size_t>::max() - 48) / 8)
            throw CLegacyException("binary header size overflow");
        return 44 + (extra ? 4 + 8 * extra : 0);
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    void write(std::ostream& out, const CStreamBinaryHeader& h) const override {
        detail::literal(out, h.m_magic);
        detail::fixed_write(out, h.m_revision);
        detail::fixed_write(out, h.m_flags);
        for (std::size_t i = 0; i < 3; ++i)
            detail::fixed_write(out, h.m_offsets.at(i));
        detail::fixed_write(out, h.m_total);
        if (h.m_offsets.size() > 3) {
            detail::fixed_write(out, static_cast<std::uint32_t>(h.m_offsets.size() - 3));
            for (std::size_t i = 3; i < h.m_offsets.size(); ++i)
                detail::fixed_write(out, h.m_offsets[i]);
        }
    }
    CStreamBinaryHeader read(std::istream& in, std::size_t extra) const override {
        CStreamBinaryHeader h;
        h.m_magic = detail::sized_string_read(in, 4, 4, std::string{});
        h.m_revision = detail::fixed_read<std::uint32_t>(in);
        h.m_flags = detail::fixed_read<std::uint32_t>(in);
        for (std::size_t i = 0; i < 3; ++i)
            h.m_offsets.push_back(detail::fixed_read<std::uint64_t>(in));
        h.m_total = detail::fixed_read<std::uint64_t>(in);
        if (extra) {
            if (detail::fixed_read<std::uint32_t>(in) != extra)
                throw CLegacyException("custom stream section count mismatch");
            for (std::size_t i = 0; i < extra; ++i)
                h.m_offsets.push_back(detail::fixed_read<std::uint64_t>(in));
        }
        return h;
    }
};
} // namespace binary_detail
inline std::shared_ptr<const CStreamBinaryHeaderCodec> default_binary_header() {
    static const auto header_ptr = std::make_shared<const binary_detail::CDefaultHeader>();
    return header_ptr;
}
} // namespace lo6rs::serialization
