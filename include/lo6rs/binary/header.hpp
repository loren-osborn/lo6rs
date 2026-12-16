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
    /// Native result contract; custom legacy codecs must migrate explicitly.
    virtual CResult<std::size_t> extentImpl(std::size_t, CCallStackDebugContext& ctx) const {
        LO6RS_FAIL(ctx, CError("legacy Binary header extent contract"));
    }
    virtual StreamRepresentation representation() const noexcept = 0;
    virtual CResult<std::monostate> writeImpl(std::ostream&, const CStreamBinaryHeader&,
                                              CCallStackDebugContext& ctx) const {
        LO6RS_FAIL(ctx, CError("legacy Binary header write contract"));
    }
    virtual CResult<CStreamBinaryHeader> readImpl(std::istream&, std::size_t,
                                                  CCallStackDebugContext& ctx) const {
        LO6RS_FAIL(ctx, CError("legacy Binary header read contract"));
    }
#if LO6RS_HAS_EXCEPTIONS
    // Transitional dispatch retains existing custom header overrides.
    /// @exceptionsonly
    virtual std::size_t extent(std::size_t extra_sections) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(extentImpl(extra_sections, ctx));
    }
    /// @exceptionsonly
    virtual void write(std::ostream& out, const CStreamBinaryHeader& header) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(writeImpl(out, header, ctx));
    }
    /// @exceptionsonly
    virtual CStreamBinaryHeader read(std::istream& in, std::size_t extra_sections) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(readImpl(in, extra_sections, ctx));
    }
#endif
};
namespace binary_detail {
class CDefaultHeader final : public CStreamBinaryHeaderCodec {
public:
    CResult<std::size_t> extentImpl(std::size_t extra, CCallStackDebugContext& ctx) const override {
        if (extra > UINT32_MAX || extra > (std::numeric_limits<std::size_t>::max() - 48) / 8)
            LO6RS_FAIL(ctx, CError("binary header size overflow"));
        return std::size_t{44} + (extra ? 4 + 8 * extra : 0);
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    CResult<std::monostate> writeImpl(std::ostream& out, const CStreamBinaryHeader& h,
                                      CCallStackDebugContext& ctx) const override {
        using Status = CResult<std::monostate>;
        CCallStackDebugContext::CFrame frame(ctx, {"write Binary header"});
        if (h.m_magic.size() != 4 || h.m_offsets.size() < 3)
            LO6RS_FAIL(ctx, CError("invalid binary header shape"));
        const auto extra = h.m_offsets.size() - 3;
        const auto extent = extentImpl(extra, ctx);
        if (extent.encounteredError())
            return Status::propagateFailure(extent);
        if (const auto status = detail::write_bytes_impl(out, h.m_magic, ctx);
            status.encounteredError())
            return status;
        const auto put = [&](auto value) { return detail::write_fixed_impl(out, value, ctx); };
        if (const auto status = put(h.m_revision); status.encounteredError())
            return status;
        if (const auto status = put(h.m_flags); status.encounteredError())
            return status;
        for (std::size_t i = 0; i < 3; ++i)
            if (const auto status = put(h.m_offsets[i]); status.encounteredError())
                return status;
        if (const auto status = put(h.m_total); status.encounteredError())
            return status;
        if (extra) {
            if (const auto status = put(static_cast<std::uint32_t>(extra));
                status.encounteredError())
                return status;
            for (std::size_t i = 3; i < h.m_offsets.size(); ++i)
                if (const auto status = put(h.m_offsets[i]); status.encounteredError())
                    return status;
        }
        return std::monostate{};
    }
    CResult<CStreamBinaryHeader> readImpl(std::istream& in, std::size_t extra,
                                          CCallStackDebugContext& ctx) const override {
        using Result = CResult<CStreamBinaryHeader>;
        CCallStackDebugContext::CFrame frame(ctx, {"read Binary header"});
        const auto extent = extentImpl(extra, ctx);
        if (extent.encounteredError())
            return Result::propagateFailure(extent);
        CStreamBinaryHeader h;
        auto magic = detail::read_sized_string_impl(in, 4, 4, std::string{}, ctx);
        if (magic.encounteredError())
            return Result::propagateFailure(magic);
        h.m_magic = ::lo6rs::detail::take_fresh_success(std::move(magic));
        const auto revision = detail::read_fixed_impl<std::uint32_t>(in, ctx);
        if (revision.encounteredError())
            return Result::propagateFailure(revision);
        h.m_revision = revision.value();
        const auto flags = detail::read_fixed_impl<std::uint32_t>(in, ctx);
        if (flags.encounteredError())
            return Result::propagateFailure(flags);
        h.m_flags = flags.value();
        if (extra > h.m_offsets.max_size() - 3)
            LO6RS_FAIL(ctx, CError("binary header offset count overflow"));
        const auto read_offset = [&]() -> CResult<std::monostate> {
            const auto value = detail::read_fixed_impl<std::uint64_t>(in, ctx);
            if (value.encounteredError())
                return CResult<std::monostate>::propagateFailure(value);
            h.m_offsets.push_back(value.value());
            return std::monostate{};
        };
        for (std::size_t i = 0; i < 3; ++i)
            if (const auto status = read_offset(); status.encounteredError())
                return Result::propagateFailure(status);
        const auto total = detail::read_fixed_impl<std::uint64_t>(in, ctx);
        if (total.encounteredError())
            return Result::propagateFailure(total);
        h.m_total = total.value();
        if (extra) {
            const auto count = detail::read_fixed_impl<std::uint32_t>(in, ctx);
            if (count.encounteredError())
                return Result::propagateFailure(count);
            if (count.value() != extra)
                LO6RS_FAIL(ctx, CError("custom stream section count mismatch"));
            for (std::size_t i = 0; i < extra; ++i)
                if (const auto status = read_offset(); status.encounteredError())
                    return Result::propagateFailure(status);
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
