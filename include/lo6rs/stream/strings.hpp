/** @file
 * @brief String representation codecs and dictionary-backed string bindings.
 */
#pragma once
#include <lo6rs/detail/bounded_stream.hpp>
#include <lo6rs/formats/byte_io.hpp>
#include <lo6rs/stream/indices.hpp>
#include <lo6rs/stream/sections.hpp>
#include <sstream>

namespace lo6rs::serialization {
enum class StreamPoolRequirement { none, string_pool };
/// Paired semantic string encoding and decoding. Implementations declare their
/// external section dependencies and must honor the supplied Context limits.
class StreamStringCodec {
public:
    virtual ~StreamStringCodec() = default;
    virtual StreamRepresentation representation() const noexcept = 0;
    virtual StreamBoundary boundary_contract() const noexcept {
        return {};
    }
    virtual StreamPoolRequirement pool_requirement() const noexcept {
        return StreamPoolRequirement::none;
    }
    // Custom sections consulted by this representation, independent of the
    // document's physical ordering. These become dependencies of the caller.
    virtual memory::Vector<std::string> section_dependencies() const {
        return {};
    }
    virtual void write(std::ostream&, std::string_view, const Context&,
                       const StreamStringServices&) const = 0;
    virtual std::string read(std::istream&, const Context&, const StreamStringServices&) const = 0;
};
namespace stream_detail {
class QuotedString final : public StreamStringCodec {
public:
    StreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::enclosure};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::text_compatible;
    }
    void write(std::ostream& out, std::string_view value, const Context&,
               const StreamStringServices&) const override {
        detail::quoted_write(out, value);
    }
    std::string read(std::istream& in, const Context& c,
                     const StreamStringServices&) const override {
        return detail::quoted_read(in, c.max_string);
    }
};
class TerminatedString final : public StreamStringCodec {
public:
    StreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::terminator};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::binary_only;
    }
    void write(std::ostream& out, std::string_view value, const Context&,
               const StreamStringServices&) const override {
        if (value.find('\0') != std::string_view::npos)
            throw Error("embedded NUL in terminated string");
        detail::literal(out, value);
        detail::put(out, 0);
    }
    std::string read(std::istream& in, const Context& c,
                     const StreamStringServices&) const override {
        std::string result;
        for (;;) {
            auto ch = detail::get(in);
            if (!ch)
                return result;
            if (result.size() >= c.max_string)
                throw Error("stream string limit exceeded");
            result.push_back(ch);
        }
    }
};
class LengthString final : public StreamStringCodec {
    std::shared_ptr<const StreamIndexCodec> length_;

public:
    explicit LengthString(std::shared_ptr<const StreamIndexCodec> length)
        : length_(std::move(length)) {
        if (!length_)
            throw Error("missing string length codec");
        require_stream_index_boundary(length_->boundary_contract());
    }
    StreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::byte_length_prefix};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::binary_only;
    }
    void write(std::ostream& out, std::string_view value, const Context&,
               const StreamStringServices&) const override {
        length_->write(out, value.size());
        detail::literal(out, value);
    }
    std::string read(std::istream& in, const Context& c,
                     const StreamStringServices&) const override {
        return detail::sized_string_read(in, length_->read(in), c.max_string, std::string{});
    }
};
class PooledString final : public StreamStringCodec {
public:
    // The selected index representation supplies the actual byte domain.
    // The current pool layout is binary-only, independently of index notation.
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::binary_only;
    }
    StreamPoolRequirement pool_requirement() const noexcept override {
        return StreamPoolRequirement::string_pool;
    }
    void write(std::ostream& out, std::string_view value, const Context& c,
               const StreamStringServices& s) const override {
        if (!s.pool || !s.indices)
            throw Error("missing stream string pool service");
        s.indices->write(out, s.pool->intern_string(value, c));
    }
    std::string read(std::istream& in, const Context&,
                     const StreamStringServices& s) const override {
        if (!s.pool || !s.indices)
            throw Error("missing stream string pool service");
        return std::string(s.pool->lookup_string(s.indices->read(in)));
    }
};
class HexString final : public StreamStringCodec {
    std::shared_ptr<const StreamStringCodec> inner_;

public:
    explicit HexString(std::shared_ptr<const StreamStringCodec> inner) : inner_(std::move(inner)) {
        if (!inner_)
            throw Error("missing inner stream string codec");
    }
    StreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::enclosure};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::text_compatible;
    }
    StreamPoolRequirement pool_requirement() const noexcept override {
        return inner_->pool_requirement();
    }
    memory::Vector<std::string> section_dependencies() const override {
        return inner_->section_dependencies();
    }
    void write(std::ostream& out, std::string_view value, const Context& c,
               const StreamStringServices& s) const override {
        std::stringbuf buffer;
        auto remaining = c.max_graph_bytes / 2;
        detail::CLimitedOutput bounded(&buffer, remaining);
        std::ostream raw(&bounded);
        inner_->write(raw, value, c, s);
        if (!raw)
            throw Error("hex adapter payload limit exceeded");
        detail::put(out, '"');
        constexpr char digits[] = "0123456789abcdef";
        for (unsigned char b : buffer.view()) {
            detail::put(out, digits[b >> 4]);
            detail::put(out, digits[b & 15]);
        }
        detail::put(out, '"');
    }
    std::string read(std::istream& in, const Context& c,
                     const StreamStringServices& s) const override {
        auto hex = detail::quoted_read(in, c.max_graph_bytes);
        if (hex.size() % 2)
            throw Error("odd hex adapter payload");
        auto digit = [](char b) -> unsigned {
            if (b >= '0' && b <= '9')
                return b - '0';
            if (b >= 'a' && b <= 'f')
                return b - 'a' + 10;
            if (b >= 'A' && b <= 'F')
                return b - 'A' + 10;
            throw Error("invalid hex adapter digit");
        };
        std::string bytes;
        bytes.reserve(hex.size() / 2);
        for (std::size_t i = 0; i < hex.size(); i += 2)
            bytes.push_back(static_cast<char>((digit(hex[i]) << 4) | digit(hex[i + 1])));
        std::istringstream raw(std::move(bytes));
        auto value = inner_->read(raw, c, s);
        if (raw.bad() || raw.fail() || raw.rdbuf()->sgetc() != EOF)
            throw Error("trailing or invalid hex adapter data");
        return value;
    }
};
} // namespace stream_detail
inline std::shared_ptr<const StreamStringCodec> quoted_string() {
    static const auto v = std::make_shared<stream_detail::QuotedString>();
    return v;
}
inline std::shared_ptr<const StreamStringCodec> terminated_string() {
    static const auto v = std::make_shared<stream_detail::TerminatedString>();
    return v;
}
inline std::shared_ptr<const StreamStringCodec>
length_prefixed_string(std::shared_ptr<const StreamIndexCodec> length) {
    return std::make_shared<stream_detail::LengthString>(std::move(length));
}
inline std::shared_ptr<const StreamStringCodec> dictionary_string() {
    static const auto v = std::make_shared<stream_detail::PooledString>();
    return v;
}
inline std::shared_ptr<const StreamStringCodec>
hex_text_string(std::shared_ptr<const StreamStringCodec> inner) {
    return std::make_shared<stream_detail::HexString>(std::move(inner));
}
} // namespace lo6rs::serialization
