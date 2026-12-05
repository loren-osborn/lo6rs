/** @file
 * @brief Composition of payload framing with string and integer codecs.
 */
#pragma once
#include <lo6rs/stream/fields.hpp>
#include <lo6rs/stream/strings.hpp>
#include <lo6rs/stream/integers.hpp>

namespace lo6rs::serialization {
namespace stream_detail {
class FramedString final : public CStreamStringCodec {
    std::shared_ptr<const CStreamFieldCodec> frame_;

public:
    explicit FramedString(std::shared_ptr<const CStreamFieldCodec> frame)
        : frame_(std::move(frame)) {
        require_payload_frame(frame_);
    }
    // Arbitrary string bytes are not guaranteed to be text, even with a textual prefix.
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::binary_only;
    }
    CStreamBoundary boundary_contract() const noexcept override {
        return frame_->boundary_contract();
    }
    void write(std::ostream& out, std::string_view v, const Context& c,
               const CStreamStringServices&) const override {
        auto limit = c;
        limit.max_graph_bytes = std::min(c.max_graph_bytes, c.max_string);
        if (v.size() > limit.max_graph_bytes)
            throw Error("stream string limit exceeded");
        write_framed_value(*frame_, out, limit,
                           [&](std::ostream& payload) { detail::literal(payload, v); });
    }
    std::string read(std::istream& in, const Context& c,
                     const CStreamStringServices&) const override {
        auto limit = c;
        limit.max_graph_bytes = std::min(c.max_graph_bytes, c.max_string);
        std::string v;
        read_framed_value(*frame_, in, limit, [&](std::istream& payload) {
            for (auto b = payload.rdbuf()->sbumpc(); b != EOF; b = payload.rdbuf()->sbumpc()) {
                if (v.size() >= limit.max_graph_bytes)
                    throw Error("stream string limit exceeded");
                v.push_back(static_cast<char>(b));
            }
        });
        return v;
    }
};
class FramedInteger final : public CStreamIntegerCodec {
    std::shared_ptr<const CStreamIntegerCodec> inner_;
    std::shared_ptr<const CStreamFieldCodec> frame_;
    std::size_t maximum_;
    Context context() const {
        Context c;
        c.max_graph_bytes = maximum_;
        return c;
    }

public:
    FramedInteger(std::shared_ptr<const CStreamIntegerCodec> inner,
                  std::shared_ptr<const CStreamFieldCodec> frame, std::size_t maximum)
        : inner_(std::move(inner)), frame_(std::move(frame)), maximum_(maximum) {
        require_payload_frame(frame_);
        if (!inner_ || !maximum_)
            throw Error("invalid framed integer configuration");
        validate_stream_boundary(inner_->boundary_contract());
        if (inner_->boundary_contract().kind == StreamBoundaryKind::delegated)
            throw Error("missing inner integer boundary");
    }
    StreamRepresentation representation() const noexcept override {
        return inner_->representation() == StreamRepresentation::text_compatible &&
                       frame_->representation() == StreamRepresentation::text_compatible
                   ? StreamRepresentation::text_compatible
                   : StreamRepresentation::binary_only;
    }
    CStreamBoundary boundary_contract() const noexcept override {
        return frame_->boundary_contract();
    }
    void write(std::ostream& out, std::uint64_t bits, CStreamIntegerShape shape) const override {
        write_framed_value(*frame_, out, context(),
                           [&](std::ostream& payload) { inner_->write(payload, bits, shape); });
    }
    std::uint64_t read(std::istream& in, CStreamIntegerShape shape) const override {
        std::uint64_t result = 0;
        read_framed_value(*frame_, in, context(),
                          [&](std::istream& payload) { result = inner_->read(payload, shape); });
        return result;
    }
};
} // namespace stream_detail
inline std::shared_ptr<const CStreamStringCodec>
framed_string(std::shared_ptr<const CStreamFieldCodec> frame) {
    return std::make_shared<stream_detail::FramedString>(std::move(frame));
}
inline std::shared_ptr<const CStreamIntegerCodec>
framed_integer(std::shared_ptr<const CStreamIntegerCodec> inner,
               std::shared_ptr<const CStreamFieldCodec> frame,
               std::size_t maximum_encoded_bytes = 4096) {
    return std::make_shared<stream_detail::FramedInteger>(std::move(inner), std::move(frame),
                                                          maximum_encoded_bytes);
}
} // namespace lo6rs::serialization
