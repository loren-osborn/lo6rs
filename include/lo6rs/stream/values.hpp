/** @file
 * @brief Immutable compiled value bindings and per-document dispatch.
 */
#pragma once
#include <lo6rs/stream/strings.hpp>
#include <lo6rs/stream/integers.hpp>
#include <lo6rs/stream/booleans.hpp>
#include <array>

namespace lo6rs::serialization {
/// Value-codec bindings before validation; role-specific strings override the default.
struct CStreamValueConfiguration {
    std::shared_ptr<const CStreamStringCodec> m_pStrings;
    std::array<std::shared_ptr<const CStreamStringCodec>, 5> m_roles{};
    std::shared_ptr<const CStreamIntegerCodec> m_pIntegers;
    /// Independent unsigned encoding of the IEEE binary32/binary64 bit pattern.
    /// Null retains the native floating encoding, regardless of integer bindings.
    std::shared_ptr<const CStreamIntegerCodec> m_pFloatingBits{};
    /// Null selects the native Boolean representation.
    std::shared_ptr<const CStreamBooleanCodec> m_pBooleans{};
    void bindString(StreamStringRole role, std::shared_ptr<const CStreamStringCodec> codec_ptr) {
        auto i = static_cast<std::size_t>(role);
        if (i >= m_roles.size())
            throw CError("invalid stream string role");
        m_roles[i] = std::move(codec_ptr);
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
enum class StreamPoolAvailability { ABSENT, AVAILABLE };
enum class StreamOpaquePolicy { REJECT, PRESERVE_COMPATIBLE };
/// Immutable validated bindings. Per-document dictionary state is not stored here.
class CCompiledStreamValues {
    std::array<std::shared_ptr<const CStreamStringCodec>, 5> m_strings;
    std::shared_ptr<const CStreamIntegerCodec> m_pIntegers;
    std::shared_ptr<const CStreamIntegerCodec> m_pFloatingBits;
    std::shared_ptr<const CStreamBooleanCodec> m_pBooleans;
    bool m_bNeedsPool = false;
    std::array<memory::Vector<std::string>, 5> m_dependencies;

public:
    CCompiledStreamValues(const CStreamValueConfiguration& c, StreamDocumentKind kind,
                          StreamPoolAvailability pool_available)
        : m_pIntegers(c.m_pIntegers), m_pFloatingBits(c.m_pFloatingBits),
          m_pBooleans(c.m_pBooleans) {
        if (kind != StreamDocumentKind::TEXT && kind != StreamDocumentKind::BINARY)
            throw CError("invalid stream document kind");
        if (!m_pIntegers || !c.m_pStrings)
            throw CError("missing stream value binding");
        require_stream_representation(m_pIntegers->representation(), kind);
        const auto boundary_context = kind == StreamDocumentKind::TEXT
                                          ? StreamBoundaryContext::GRAMMAR_SEPARATED
                                          : StreamBoundaryContext::CONSECUTIVE_VALUES;
        require_stream_boundary(m_pIntegers->boundaryContract(), boundary_context);
        if (m_pFloatingBits) {
            require_stream_representation(m_pFloatingBits->representation(), kind);
            require_stream_boundary(m_pFloatingBits->boundaryContract(), boundary_context);
        }
        if (m_pBooleans) {
            require_stream_representation(m_pBooleans->representation(), kind);
            require_stream_boundary(m_pBooleans->boundaryContract(), boundary_context);
        }
        for (std::size_t i = 0; i < m_strings.size(); ++i) {
            m_strings[i] = c.m_roles[i] ? c.m_roles[i] : c.m_pStrings;
            require_stream_representation(m_strings[i]->representation(), kind);
            auto string_boundary = m_strings[i]->boundaryContract();
            require_stream_boundary(string_boundary, boundary_context);
            if (string_boundary.m_kind == StreamBoundaryKind::SCHEMA_EXTENT)
                throw CError("stream string requires an extent not supplied by its semantic API");
            m_dependencies[i] = m_strings[i]->sectionDependencies();
            switch (m_strings[i]->poolRequirement()) {
            case StreamPoolRequirement::NONE:
                break;
            case StreamPoolRequirement::STRING_POOL:
                m_bNeedsPool = true;
                break;
            default:
                throw CError("invalid stream string pool requirement");
            }
        }
        if (pool_available != StreamPoolAvailability::ABSENT &&
            pool_available != StreamPoolAvailability::AVAILABLE)
            throw CError("invalid stream pool availability");
        if (m_bNeedsPool && pool_available != StreamPoolAvailability::AVAILABLE)
            throw CError("string codec requires missing dictionary");
    }
    const CStreamStringCodec& string(StreamStringRole role) const {
        auto i = static_cast<std::size_t>(role);
        if (i >= m_strings.size())
            throw CError("invalid stream string role");
        return *m_strings[i];
    }
    const CStreamIntegerCodec& integer() const noexcept {
        return *m_pIntegers;
    }
    /// Null when the grammar's native floating encoding is selected.
    const CStreamIntegerCodec* floatingBits() const noexcept {
        return m_pFloatingBits.get();
    }
    /// Null when the native Boolean encoding is selected.
    const CStreamBooleanCodec* boolean() const noexcept {
        return m_pBooleans.get();
    }
    bool needsPool() const noexcept {
        return m_bNeedsPool;
    }
    const auto& dependencies(StreamStringRole role) const {
        auto i = static_cast<std::size_t>(role);
        if (i >= m_dependencies.size())
            throw CError("invalid stream string role");
        return m_dependencies[i];
    }
};
/// Document-local dispatch over a borrowed compiled plan and borrowed services.
/// The plan and service owners must outlive this session.
class CStreamValueSession final : public CStreamValueAccess {
    const CCompiledStreamValues& m_values;
    CStreamStringServices m_services;
    StreamOpaquePolicy m_opaque;

public:
    CStreamValueSession(const CCompiledStreamValues& values, CStreamStringServices services = {},
                        StreamOpaquePolicy opaque = StreamOpaquePolicy::REJECT)
        : m_values(values), m_services(services), m_opaque(opaque) {
        if (values.needsPool() && (!services.m_pPool || !services.m_pIndices))
            throw CError("missing stream session dictionary services");
    }
    const CStreamStringServices& services() const noexcept {
        return m_services;
    }
    bool preservesOpaqueValues() const noexcept override {
        return m_opaque == StreamOpaquePolicy::PRESERVE_COMPATIBLE;
    }
    void writeInteger(std::ostream& out, std::uint64_t bits,
                      CStreamIntegerShape shape) const override {
        if (bits > stream_detail::integer_max(shape))
            throw CError("stream integer width exceeded");
        m_values.integer().write(out, bits, shape);
        if (!out)
            throw CError("stream integer write failed");
    }
    std::uint64_t readInteger(std::istream& in, CStreamIntegerShape shape) const override {
        auto max = stream_detail::integer_max(shape);
        auto bits = m_values.integer().read(in, shape);
        if (bits > max || !in)
            throw CError("invalid stream integer");
        return bits;
    }
    bool writeFloatingBits(std::ostream& out, std::uint64_t bits,
                           unsigned bytes) const override {
        const auto* codec_ptr = m_values.floatingBits();
        if (!codec_ptr)
            return false;
        if (bytes != 4 && bytes != 8)
            throw CError("invalid floating storage width");
        const CStreamIntegerShape shape{bytes, StreamSignedness::UNSIGNED_VALUE};
        if (bits > stream_detail::integer_max(shape))
            throw CError("stream floating bit width exceeded");
        codec_ptr->write(out, bits, shape);
        if (!out)
            throw CError("stream floating write failed");
        return true;
    }
    std::optional<std::uint64_t> readFloatingBits(std::istream& in,
                                                  unsigned bytes) const override {
        const auto* codec_ptr = m_values.floatingBits();
        if (!codec_ptr)
            return std::nullopt;
        if (bytes != 4 && bytes != 8)
            throw CError("invalid floating storage width");
        const CStreamIntegerShape shape{bytes, StreamSignedness::UNSIGNED_VALUE};
        const auto bits = codec_ptr->read(in, shape);
        if (bits > stream_detail::integer_max(shape) || !in)
            throw CError("invalid stream floating bits");
        return bits;
    }
    bool writeBoolean(std::ostream& out, bool value) const override {
        const auto* codec_ptr = m_values.boolean();
        if (!codec_ptr)
            return false;
        codec_ptr->write(out, value);
        if (!out)
            throw CError("stream Boolean write failed");
        return true;
    }
    std::optional<bool> readBoolean(std::istream& in) const override {
        const auto* codec_ptr = m_values.boolean();
        if (!codec_ptr)
            return std::nullopt;
        const bool value = codec_ptr->read(in);
        if (!in)
            throw CError("stream Boolean read failed");
        return value;
    }
    void writeString(std::ostream& out, std::string_view value, const CContext& c,
                     StreamStringRole role = StreamStringRole::VALUE) const override {
        if (value.size() > c.m_maxString)
            throw CError("stream string limit exceeded");
        m_values.string(role).write(out, value, c, m_services);
        if (!out)
            throw CError("stream string write failed");
    }
    std::string readString(std::istream& in, const CContext& c,
                           StreamStringRole role = StreamStringRole::VALUE) const override {
        auto value = m_values.string(role).read(in, c, m_services);
        if (value.size() > c.m_maxString || in.bad() || in.fail())
            throw CError("invalid or excessive stream string");
        return value;
    }
};
} // namespace lo6rs::serialization
