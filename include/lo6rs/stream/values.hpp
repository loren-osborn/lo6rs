/** @file
 * @brief Immutable compiled value bindings and per-document dispatch.
 */
#pragma once
#include <lo6rs/stream/strings.hpp>
#include <lo6rs/stream/integers.hpp>
#include <array>

namespace lo6rs::serialization {
/// Value-codec bindings before validation; role-specific strings override the default.
struct CStreamValueConfiguration {
    std::shared_ptr<const CStreamStringCodec> strings;
    std::array<std::shared_ptr<const CStreamStringCodec>, 5> roles{};
    std::shared_ptr<const CStreamIntegerCodec> integers;
    void bind_string(StreamStringRole role, std::shared_ptr<const CStreamStringCodec> codec) {
        auto i = static_cast<std::size_t>(role);
        if (i >= roles.size())
            throw Error("invalid stream string role");
        roles[i] = std::move(codec);
    }
    static CStreamValueConfiguration text() {
        return {quoted_string(), {}, decimal_integer()};
    }
    static CStreamValueConfiguration packed() {
        return {length_prefixed_string(little_endian_index32()), {}, little_endian_integer()};
    }
    static CStreamValueConfiguration wire() {
        return {length_prefixed_string(varuint_index()), {}, zigzag_integer()};
    }
};
enum class StreamPoolAvailability { absent, available };
enum class StreamOpaquePolicy { reject, preserve_compatible };
/// Immutable validated bindings. Per-document dictionary state is not stored here.
class CCompiledStreamValues {
    std::array<std::shared_ptr<const CStreamStringCodec>, 5> strings_;
    std::shared_ptr<const CStreamIntegerCodec> integers_;
    bool needs_pool_ = false;
    std::array<memory::Vector<std::string>, 5> dependencies_;

public:
    CCompiledStreamValues(const CStreamValueConfiguration& c, StreamDocumentKind kind,
                         StreamPoolAvailability pool_available)
        : integers_(c.integers) {
        if (kind != StreamDocumentKind::text && kind != StreamDocumentKind::binary)
            throw Error("invalid stream document kind");
        if (!integers_ || !c.strings)
            throw Error("missing stream value binding");
        require_stream_representation(integers_->representation(), kind);
        const auto boundary_context = kind == StreamDocumentKind::text
                                          ? StreamBoundaryContext::grammar_separated
                                          : StreamBoundaryContext::consecutive_values;
        require_stream_boundary(integers_->boundary_contract(), boundary_context);
        for (std::size_t i = 0; i < strings_.size(); ++i) {
            strings_[i] = c.roles[i] ? c.roles[i] : c.strings;
            require_stream_representation(strings_[i]->representation(), kind);
            auto string_boundary = strings_[i]->boundary_contract();
            require_stream_boundary(string_boundary, boundary_context);
            if (string_boundary.kind == StreamBoundaryKind::schema_extent)
                throw Error("stream string requires an extent not supplied by its semantic API");
            dependencies_[i] = strings_[i]->section_dependencies();
            switch (strings_[i]->pool_requirement()) {
            case StreamPoolRequirement::none:
                break;
            case StreamPoolRequirement::string_pool:
                needs_pool_ = true;
                break;
            default:
                throw Error("invalid stream string pool requirement");
            }
        }
        if (pool_available != StreamPoolAvailability::absent &&
            pool_available != StreamPoolAvailability::available)
            throw Error("invalid stream pool availability");
        if (needs_pool_ && pool_available != StreamPoolAvailability::available)
            throw Error("string codec requires missing dictionary");
    }
    const CStreamStringCodec& string(StreamStringRole role) const {
        auto i = static_cast<std::size_t>(role);
        if (i >= strings_.size())
            throw Error("invalid stream string role");
        return *strings_[i];
    }
    const CStreamIntegerCodec& integer() const noexcept {
        return *integers_;
    }
    bool needs_pool() const noexcept {
        return needs_pool_;
    }
    const auto& dependencies(StreamStringRole role) const {
        auto i = static_cast<std::size_t>(role);
        if (i >= dependencies_.size())
            throw Error("invalid stream string role");
        return dependencies_[i];
    }
};
/// Document-local dispatch over a borrowed compiled plan and borrowed services.
/// The plan and service owners must outlive this session.
class StreamValueSession final : public CStreamValueAccess {
    const CCompiledStreamValues& values_;
    CStreamStringServices services_;
    StreamOpaquePolicy opaque_;

public:
    StreamValueSession(const CCompiledStreamValues& values, CStreamStringServices services = {},
                       StreamOpaquePolicy opaque = StreamOpaquePolicy::reject)
        : values_(values), services_(services), opaque_(opaque) {
        if (values.needs_pool() && (!services.pool || !services.indices))
            throw Error("missing stream session dictionary services");
    }
    const CStreamStringServices& services() const noexcept {
        return services_;
    }
    bool preserves_opaque_values() const noexcept override {
        return opaque_ == StreamOpaquePolicy::preserve_compatible;
    }
    void write_integer(std::ostream& out, std::uint64_t bits,
                       CStreamIntegerShape shape) const override {
        if (bits > stream_detail::integer_max(shape))
            throw Error("stream integer width exceeded");
        values_.integer().write(out, bits, shape);
        if (!out)
            throw Error("stream integer write failed");
    }
    std::uint64_t read_integer(std::istream& in, CStreamIntegerShape shape) const override {
        auto max = stream_detail::integer_max(shape);
        auto bits = values_.integer().read(in, shape);
        if (bits > max || !in)
            throw Error("invalid stream integer");
        return bits;
    }
    void write_string(std::ostream& out, std::string_view value, const Context& c,
                      StreamStringRole role = StreamStringRole::value) const override {
        if (value.size() > c.max_string)
            throw Error("stream string limit exceeded");
        values_.string(role).write(out, value, c, services_);
        if (!out)
            throw Error("stream string write failed");
    }
    std::string read_string(std::istream& in, const Context& c,
                            StreamStringRole role = StreamStringRole::value) const override {
        auto value = values_.string(role).read(in, c, services_);
        if (value.size() > c.max_string || in.bad() || in.fail())
            throw Error("invalid or excessive stream string");
        return value;
    }
};
} // namespace lo6rs::serialization
