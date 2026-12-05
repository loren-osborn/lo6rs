/** @file
 * @brief Payload framing, independent skipping and checked continuations.
 */
#pragma once
#include <lo6rs/detail/bounded_stream.hpp>
#include <lo6rs/detail/checked_continuation.hpp>
#include <lo6rs/formats/context.hpp>
#include <lo6rs/stream/indices.hpp>
#include <algorithm>
#include <array>
#include <sstream>

namespace lo6rs::serialization {
enum class StreamFieldSkipping { unsupported, supported };
/// Delimit one arbitrary payload. Read/write invoke the supplied continuation
/// synchronously exactly once; a skippable frame can consume a payload without
/// invoking a semantic decoder. The continuation and stream must not be retained.
/// A frame must propagate continuation failure rather than treating it as success.
class CStreamFieldCodec {
public:
    virtual ~CStreamFieldCodec() = default;
    virtual StreamRepresentation representation() const noexcept = 0;
    virtual StreamFieldSkipping skipping() const noexcept = 0;
    // Existing third-party framing components retain their former contract.
    virtual CStreamBoundary boundary_contract() const noexcept {
        return {skipping() == StreamFieldSkipping::supported ? StreamBoundaryKind::intrinsic
                                                             : StreamBoundaryKind::delegated};
    }
    virtual void write(std::ostream&, const Context&,
                       const std::function<void(std::ostream&)>&) const = 0;
    virtual void read(std::istream&, const Context&,
                      const std::function<void(std::istream&)>&) const = 0;
    virtual void skip(std::istream&, const Context&) const = 0;
};
namespace stream_detail {
class PositionalField final : public CStreamFieldCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::text_compatible;
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::unsupported;
    }
    void write(std::ostream& out, const Context&,
               const std::function<void(std::ostream&)>& value) const override {
        value(out);
    }
    void read(std::istream& in, const Context&,
              const std::function<void(std::istream&)>& value) const override {
        value(in);
    }
    void skip(std::istream&, const Context&) const override {
        throw Error("cannot skip positional stream field");
    }
};
// Frame helpers are semantic-type agnostic. A bounded continuation is allowed
// to observe EOF, but must not fail or leave unused payload bytes.
inline std::string stage_payload(const Context& c,
                                 const std::function<void(std::ostream&)>& value) {
    std::stringbuf buffer;
    auto remaining = c.max_graph_bytes;
    detail::CLimitedOutput bounded(&buffer, remaining);
    std::ostream staged(&bounded);
    value(staged);
    if (!staged)
        throw Error("stream payload write budget exceeded");
    return std::move(buffer).str();
}
inline void read_payload(std::istream& in, std::size_t size,
                         const std::function<void(std::istream&)>& value) {
    detail::CLimitedInput bounded(in.rdbuf(), size);
    std::istream field(&bounded);
    value(field);
    if (!field || bounded.remaining())
        throw Error("stream payload extent mismatch");
}
inline void skip_payload(std::istream& in, std::size_t n) {
    std::array<char, 4096> scratch{};
    while (n) {
        auto chunk = std::min(n, scratch.size());
        if (!in.read(scratch.data(), static_cast<std::streamsize>(chunk)))
            throw Error("truncated stream payload");
        n -= chunk;
    }
}
class LengthField final : public CStreamFieldCodec {
    std::shared_ptr<const CStreamIndexCodec> length_;
    std::size_t size(std::istream& in, const Context& c) const {
        auto n = length_->read(in);
        if (n > c.max_graph_bytes)
            throw Error("stream field byte limit exceeded");
        return n;
    }

public:
    explicit LengthField(std::shared_ptr<const CStreamIndexCodec> length)
        : length_(std::move(length)) {
        if (!length_)
            throw Error("missing field length codec");
        require_stream_index_boundary(length_->boundary_contract());
    }
    CStreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::byte_length_prefix};
    }
    StreamRepresentation representation() const noexcept override {
        return length_->representation();
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::supported;
    }
    void write(std::ostream& out, const Context& c,
               const std::function<void(std::ostream&)>& value) const override {
        auto bytes = stage_payload(c, value);
        length_->write(out, bytes.size());
        detail::literal(out, bytes);
    }
    void read(std::istream& in, const Context& c,
              const std::function<void(std::istream&)>& value) const override {
        read_payload(in, size(in, c), value);
    }
    void skip(std::istream& in, const Context& c) const override {
        skip_payload(in, size(in, c));
    }
};
class FixedField final : public CStreamFieldCodec {
    std::size_t bytes_;
    void check(const Context& c) const {
        if (bytes_ > c.max_graph_bytes)
            throw Error("fixed stream payload exceeds byte limit");
    }

public:
    explicit FixedField(std::size_t bytes) : bytes_(bytes) {
        validate_stream_boundary(boundary_contract());
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::text_compatible;
    }
    CStreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::fixed_bytes, bytes_};
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::supported;
    }
    void write(std::ostream& out, const Context& c,
               const std::function<void(std::ostream&)>& value) const override {
        check(c);
        auto limit = c;
        limit.max_graph_bytes = bytes_;
        auto bytes = stage_payload(limit, value);
        if (bytes.size() != bytes_)
            throw Error("fixed stream payload extent mismatch");
        detail::literal(out, bytes);
    }
    void read(std::istream& in, const Context& c,
              const std::function<void(std::istream&)>& value) const override {
        check(c);
        read_payload(in, bytes_, value);
    }
    void skip(std::istream& in, const Context& c) const override {
        check(c);
        skip_payload(in, bytes_);
    }
};
class TerminatorField final : public CStreamFieldCodec {
    char end_;
    std::optional<char> escape_;
    template <class Consume> void scan(std::istream& in, const Context& c, Consume consume) const {
        std::size_t decoded = 0;
        for (;;) {
            char b = detail::get(in);
            if (b == end_)
                return;
            if (escape_ && b == *escape_) {
                b = detail::get(in);
                if (b != end_ && b != *escape_)
                    throw Error("invalid stream payload escape");
            }
            if (decoded >= c.max_graph_bytes)
                throw Error("stream payload byte limit exceeded");
            ++decoded;
            consume(b);
        }
    }

public:
    TerminatorField(char end, std::optional<char> escape) : end_(end), escape_(escape) {
        if (escape_ && *escape_ == end_)
            throw Error("stream escape equals terminator");
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::binary_only;
    }
    CStreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::terminator};
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::supported;
    }
    void write(std::ostream& out, const Context& c,
               const std::function<void(std::ostream&)>& value) const override {
        auto bytes = stage_payload(c, value);
        if (!escape_ && bytes.find(end_) != std::string::npos)
            throw Error("terminator occurs in unescaped stream payload");
        for (char b : bytes) {
            if (escape_ && (b == *escape_ || b == end_))
                detail::put(out, *escape_);
            detail::put(out, b);
        }
        detail::put(out, end_);
    }
    void read(std::istream& in, const Context& c,
              const std::function<void(std::istream&)>& value) const override {
        std::string bytes;
        scan(in, c, [&](char b) { bytes.push_back(b); });
        std::istringstream field(std::move(bytes));
        value(field);
        if (!field || field.rdbuf()->sgetc() != EOF)
            throw Error("unconsumed stream payload");
    }
    void skip(std::istream& in, const Context& c) const override {
        scan(in, c, [](char) {});
    }
};
class QuotedField final : public CStreamFieldCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::text_compatible;
    }
    CStreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::enclosure};
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::supported;
    }
    void write(std::ostream& out, const Context& c,
               const std::function<void(std::ostream&)>& value) const override {
        detail::quoted_write(out, stage_payload(c, value));
    }
    void read(std::istream& in, const Context& c,
              const std::function<void(std::istream&)>& value) const override {
        std::istringstream field(detail::quoted_read(in, c.max_graph_bytes));
        value(field);
        if (!field || field.rdbuf()->sgetc() != EOF)
            throw Error("unconsumed quoted payload");
    }
    void skip(std::istream& in, const Context& c) const override {
        (void)detail::quoted_read(in, c.max_graph_bytes);
    }
};
inline void require_payload_frame(const std::shared_ptr<const CStreamFieldCodec>& frame) {
    if (!frame)
        throw Error("missing stream payload framing");
    require_stream_boundary(frame->boundary_contract(), StreamBoundaryContext::consecutive_values);
    if (frame->skipping() != StreamFieldSkipping::supported)
        throw Error("payload frame requires independent extent");
}
inline void write_framed_value(const CStreamFieldCodec& frame, std::ostream& out, const Context& c,
                               const std::function<void(std::ostream&)>& write) {
    detail::checked_continuation<std::ostream&>(
        [&](const auto& next) { frame.write(out, c, next); },
        [&](std::ostream& payload) {
            write(payload);
            if (!payload)
                throw Error("stream payload write failed");
        });
    if (!out)
        throw Error("stream frame failed to write value");
}
inline void read_framed_value(const CStreamFieldCodec& frame, std::istream& in, const Context& c,
                              const std::function<void(std::istream&)>& read) {
    detail::checked_continuation<std::istream&>([&](const auto& next) { frame.read(in, c, next); },
                                                [&](std::istream& payload) {
                                                    read(payload);
                                                    if (!payload)
                                                        throw Error("stream payload read failed");
                                                });
    if (!in)
        throw Error("stream frame failed to read value");
}
} // namespace stream_detail
inline std::shared_ptr<const CStreamFieldCodec> positional_field() {
    static const auto v = std::make_shared<stream_detail::PositionalField>();
    return v;
}
inline std::shared_ptr<const CStreamFieldCodec>
length_framed_field(std::shared_ptr<const CStreamIndexCodec> length) {
    return std::make_shared<stream_detail::LengthField>(std::move(length));
}
inline std::shared_ptr<const CStreamFieldCodec> fixed_byte_field(std::size_t bytes) {
    return std::make_shared<stream_detail::FixedField>(bytes);
}
inline std::shared_ptr<const CStreamFieldCodec> terminator_field(char end) {
    return std::make_shared<stream_detail::TerminatorField>(end, std::nullopt);
}
inline std::shared_ptr<const CStreamFieldCodec> escaped_terminator_field(char end, char escape) {
    return std::make_shared<stream_detail::TerminatorField>(end, escape);
}
inline std::shared_ptr<const CStreamFieldCodec> quoted_field() {
    static const auto v = std::make_shared<stream_detail::QuotedField>();
    return v;
}
} // namespace lo6rs::serialization
