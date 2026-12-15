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
            throw CLegacyException("invalid stream string role");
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
            throw CLegacyException("invalid stream document kind");
        if (!m_pIntegers || !c.m_pStrings)
            throw CLegacyException("missing stream value binding");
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
                throw CLegacyException("stream string requires an extent not supplied by its semantic API");
            m_dependencies[i] = m_strings[i]->sectionDependencies();
            switch (m_strings[i]->poolRequirement()) {
            case StreamPoolRequirement::NONE:
                break;
            case StreamPoolRequirement::STRING_POOL:
                m_bNeedsPool = true;
                break;
            default:
                throw CLegacyException("invalid stream string pool requirement");
            }
        }
        if (pool_available != StreamPoolAvailability::ABSENT &&
            pool_available != StreamPoolAvailability::AVAILABLE)
            throw CLegacyException("invalid stream pool availability");
        if (m_bNeedsPool && pool_available != StreamPoolAvailability::AVAILABLE)
            throw CLegacyException("string codec requires missing dictionary");
    }
    CResult<const CStreamStringCodec*> stringImpl(StreamStringRole role,
        CCallStackDebugContext& context) const {
        auto i = static_cast<std::size_t>(role);
        if (i >= m_strings.size())
            LO6RS_FAIL(context, CError("invalid stream string role"));
        return m_strings[i].get();
    }
#if LO6RS_HAS_EXCEPTIONS
    const CStreamStringCodec& string(StreamStringRole role) const {
        CCallStackDebugContext context;
        return *detail::legacy_result_value(stringImpl(role, context));
    }
#endif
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
            throw CLegacyException("invalid stream string role");
        return m_dependencies[i];
    }
};
/// Document-local dispatch over a borrowed compiled plan and borrowed services.
/// The plan and service owners must outlive this session.
class CStreamValueSession : public CStreamValueAccess {
    const CCompiledStreamValues& m_values;
    CStreamStringServices m_services;
    StreamOpaquePolicy m_opaque;

public:
    CStreamValueSession(const CCompiledStreamValues& values, CStreamStringServices services = {},
                        StreamOpaquePolicy opaque = StreamOpaquePolicy::REJECT)
        : m_values(values), m_services(services), m_opaque(opaque) {
        if (values.needsPool() && (!services.m_pPool || !services.m_pIndices))
            throw CLegacyException("missing stream session dictionary services");
    }
    const CStreamStringServices& services() const noexcept {
        return m_services;
    }
    bool preservesOpaqueValues() const noexcept override {
        return m_opaque == StreamOpaquePolicy::PRESERVE_COMPATIBLE;
    }
    CResult<std::monostate> writeIntegerImpl(std::ostream& out, std::uint64_t bits,
        CStreamIntegerShape shape, CCallStackDebugContext& context) const override {
        CCallStackDebugContext::CFrame frame(context, {"configured integer output"});
        const auto max = stream_detail::integer_max_impl(shape, context);
        if (max.encounteredError())
            return CResult<std::monostate>::propagateFailure(max);
        if (bits > max.value())
            LO6RS_FAIL(context, CError(ErrorCode::INTEGER_WIDTH_EXCEEDED, "stream integer width exceeded"));
        const auto status = m_values.integer().writeImpl(out, bits, shape, context);
        if (status.encounteredError())
            return status;
        if (!out)
            LO6RS_FAIL(context, CError(ErrorCode::OUTPUT_FAILURE, "stream integer write failed"));
        return std::monostate{};
    }
    CResult<std::uint64_t> readIntegerImpl(std::istream& in, CStreamIntegerShape shape,
        CCallStackDebugContext& context) const override {
        CCallStackDebugContext::CFrame frame(context, {"configured integer"});
        const auto max = stream_detail::integer_max_impl(shape, context);
        if (max.encounteredError())
            return max;
        const auto bits = m_values.integer().readImpl(in, shape, context);
        if (bits.encounteredError())
            return bits;
        if (bits.value() > max.value() || !in)
            LO6RS_FAIL(context, CError("invalid stream integer"));
        return bits.value();
    }
    CResult<bool> writeFloatingBitsImpl(std::ostream& out, std::uint64_t bits, unsigned bytes,
        CCallStackDebugContext& context) const override {
        const auto* codec_ptr = m_values.floatingBits();
        if (!codec_ptr)
            return false;
        CCallStackDebugContext::CFrame frame(context, {"configured floating bits output"});
        if (bytes != 4 && bytes != 8)
            LO6RS_FAIL(context, CError(ErrorCode::INVALID_INTEGER_SHAPE, "invalid floating storage width"));
        const CStreamIntegerShape shape{bytes, StreamSignedness::UNSIGNED_VALUE};
        const auto max = stream_detail::integer_max_impl(shape, context);
        if (max.encounteredError())
            return CResult<bool>::propagateFailure(max);
        if (bits > max.value())
            LO6RS_FAIL(context, CError(ErrorCode::INTEGER_WIDTH_EXCEEDED, "stream floating bit width exceeded"));
        const auto status = codec_ptr->writeImpl(out, bits, shape, context);
        if (status.encounteredError())
            return CResult<bool>::propagateFailure(status);
        if (!out)
            LO6RS_FAIL(context, CError(ErrorCode::OUTPUT_FAILURE, "stream floating write failed"));
        return true;
    }
    CResult<std::optional<std::uint64_t>> readFloatingBitsImpl(std::istream& in, unsigned bytes,
        CCallStackDebugContext& context) const override {
        const auto* codec_ptr = m_values.floatingBits();
        if (!codec_ptr)
            return std::optional<std::uint64_t>{};
        CCallStackDebugContext::CFrame frame(context, {"configured floating bits"});
        if (bytes != 4 && bytes != 8)
            LO6RS_FAIL(context, CError(ErrorCode::INVALID_INTEGER_SHAPE, "invalid floating storage width"));
        const CStreamIntegerShape shape{bytes, StreamSignedness::UNSIGNED_VALUE};
        const auto max = stream_detail::integer_max_impl(shape, context);
        if (max.encounteredError())
            return CResult<std::optional<std::uint64_t>>::propagateFailure(max);
        const auto bits = codec_ptr->readImpl(in, shape, context);
        if (bits.encounteredError())
            return CResult<std::optional<std::uint64_t>>::propagateFailure(bits);
        if (bits.value() > max.value() || !in)
            LO6RS_FAIL(context, CError("invalid stream floating bits"));
        return std::optional<std::uint64_t>{bits.value()};
    }
    CResult<bool> writeBooleanImpl(std::ostream& out, bool value,
        CCallStackDebugContext& context) const override {
        const auto* codec_ptr = m_values.boolean();
        if (!codec_ptr)
            return false;
        CCallStackDebugContext::CFrame frame(context, {"configured Boolean output"});
        const auto status = codec_ptr->writeImpl(out, value, context);
        if (status.encounteredError())
            return CResult<bool>::propagateFailure(status);
        if (!out)
            LO6RS_FAIL(context, CError(ErrorCode::OUTPUT_FAILURE, "stream Boolean write failed"));
        return true;
    }
    CResult<std::optional<bool>> readBooleanImpl(std::istream& in,
        CCallStackDebugContext& context) const override {
        const auto* codec_ptr = m_values.boolean();
        if (!codec_ptr)
            return std::optional<bool>{};
        CCallStackDebugContext::CFrame frame(context, {"configured Boolean"});
        const auto value = codec_ptr->readImpl(in, context);
        if (value.encounteredError())
            return CResult<std::optional<bool>>::propagateFailure(value);
        if (!in)
            LO6RS_FAIL(context, CError(ErrorCode::INPUT_FAILURE, "stream Boolean read failed"));
        return std::optional<bool>{value.value()};
    }
    CResult<std::monostate> writeStringImpl(std::ostream& out, std::string_view value, const CContext& c,
        CCallStackDebugContext& context, StreamStringRole role = StreamStringRole::VALUE) const override {
        CCallStackDebugContext::CFrame frame(context, {"configured string output", {}, std::string(c.field().m_name)});
        if (value.size() > c.limits().m_maxString)
            LO6RS_FAIL(context, CError(ErrorCode::STRING_LIMIT_EXCEEDED, "stream string limit exceeded"));
        const auto codec = m_values.stringImpl(role, context);
        if (codec.encounteredError())
            return CResult<std::monostate>::propagateFailure(codec);
        const auto status = codec.value()->writeImpl(out, value, c, m_services, context);
        if (status.encounteredError())
            return status;
        if (!out)
            LO6RS_FAIL(context, CError(ErrorCode::OUTPUT_FAILURE, "stream string write failed"));
        return std::monostate{};
    }
    CResult<std::string> readStringImpl(std::istream& in, const CContext& c,
        CCallStackDebugContext& context, StreamStringRole role = StreamStringRole::VALUE) const override {
        CCallStackDebugContext::CFrame frame(context, {"configured string", {}, std::string(c.field().m_name)});
        const auto codec = m_values.stringImpl(role, context);
        if (codec.encounteredError())
            return CResult<std::string>::propagateFailure(codec);
        auto value = codec.value()->readImpl(in, c, m_services, context);
        if (value.encounteredError())
            return value;
        if (value.value().size() > c.limits().m_maxString)
            LO6RS_FAIL(context, CError(ErrorCode::STRING_LIMIT_EXCEEDED, "stream string limit exceeded"));
        if (in.bad() || in.fail())
            LO6RS_FAIL(context, CError(ErrorCode::INPUT_FAILURE, "invalid stream string"));
        return value;
    }
};
} // namespace lo6rs::serialization
