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
    CResult<std::monostate> bindStringImpl(StreamStringRole role,
                                           std::shared_ptr<const CStreamStringCodec> codec_ptr,
                                           CCallStackDebugContext& ctx) {
        auto i = static_cast<std::size_t>(role);
        if (i >= m_roles.size())
            LO6RS_FAIL(
                ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION, "invalid stream string role"));
        m_roles[i] = std::move(codec_ptr);
        return std::monostate{};
    }
    static CStreamValueConfiguration text() {
        return {quoted_string(), {}, decimal_integer()};
    }
    static CResult<CStreamValueConfiguration> packedImpl(CCallStackDebugContext& ctx) {
        auto codec = stream_detail::CLengthString::createImpl(little_endian_index32(), ctx);
        if (codec.encounteredError())
            return CResult<CStreamValueConfiguration>::propagateFailure(codec);
        return CStreamValueConfiguration{codec.value(), {}, little_endian_integer()};
    }
    static CResult<CStreamValueConfiguration> wireImpl(CCallStackDebugContext& ctx) {
        auto codec = stream_detail::CLengthString::createImpl(varuint_index(), ctx);
        if (codec.encounteredError())
            return CResult<CStreamValueConfiguration>::propagateFailure(codec);
        return CStreamValueConfiguration{codec.value(), {}, zigzag_integer()};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void bindString(StreamStringRole role, std::shared_ptr<const CStreamStringCodec> codec_ptr) {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(bindStringImpl(role, std::move(codec_ptr), ctx));
    }
    /// @exceptionsonly
    static CStreamValueConfiguration packed() {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(packedImpl(ctx));
    }
    /// @exceptionsonly
    static CStreamValueConfiguration wire() {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(wireImpl(ctx));
    }
#endif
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

    struct CUnchecked {};
    explicit CCompiledStreamValues(CUnchecked, const CStreamValueConfiguration& c)
        : m_pIntegers(c.m_pIntegers), m_pFloatingBits(c.m_pFloatingBits),
          m_pBooleans(c.m_pBooleans) {}
    CResult<std::monostate> initializeImpl(const CStreamValueConfiguration& c,
                                           StreamDocumentKind kind,
                                           StreamPoolAvailability pool_available,
                                           CCallStackDebugContext& ctx) {
        CCallStackDebugContext::CFrame frame(ctx, {"compile stream value configuration"});
        if (kind != StreamDocumentKind::TEXT && kind != StreamDocumentKind::BINARY)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                   "invalid stream document kind"));
        if (!m_pIntegers || !c.m_pStrings)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                   "missing stream value binding"));
        const auto boundary_context = kind == StreamDocumentKind::TEXT
                                          ? StreamBoundaryContext::GRAMMAR_SEPARATED
                                          : StreamBoundaryContext::CONSECUTIVE_VALUES;
        const auto validate = [&](const auto& codec) -> CResult<std::monostate> {
            if (const auto status =
                    stream_detail::require_representation_impl(codec.representation(), kind, ctx);
                status.encounteredError())
                return status;
            return stream_detail::require_boundary_impl(codec.boundaryContract(), boundary_context,
                                                        ctx);
        };
        if (const auto status = validate(*m_pIntegers); status.encounteredError())
            return status;
        if (m_pFloatingBits)
            if (const auto status = validate(*m_pFloatingBits); status.encounteredError())
                return status;
        if (m_pBooleans)
            if (const auto status = validate(*m_pBooleans); status.encounteredError())
                return status;
        for (std::size_t i = 0; i < m_strings.size(); ++i) {
            m_strings[i] = c.m_roles[i] ? c.m_roles[i] : c.m_pStrings;
            if (const auto status = validate(*m_strings[i]); status.encounteredError())
                return status;
            if (m_strings[i]->boundaryContract().m_kind == StreamBoundaryKind::SCHEMA_EXTENT)
                LO6RS_FAIL(
                    ctx,
                    CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                           "stream string requires an extent not supplied by its semantic API"));
            m_dependencies[i] = m_strings[i]->sectionDependencies();
            switch (m_strings[i]->poolRequirement()) {
            case StreamPoolRequirement::NONE:
                break;
            case StreamPoolRequirement::STRING_POOL:
                m_bNeedsPool = true;
                break;
            default:
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                       "invalid stream string pool requirement"));
            }
        }
        if (pool_available != StreamPoolAvailability::ABSENT &&
            pool_available != StreamPoolAvailability::AVAILABLE)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                   "invalid stream pool availability"));
        if (m_bNeedsPool && pool_available != StreamPoolAvailability::AVAILABLE)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                   "string codec requires missing dictionary"));
        return std::monostate{};
    }

public:
    static CResult<CCompiledStreamValues> compileImpl(const CStreamValueConfiguration& c,
                                                      StreamDocumentKind kind,
                                                      StreamPoolAvailability pool_available,
                                                      CCallStackDebugContext& ctx) {
        CCompiledStreamValues staged(CUnchecked{}, c);
        const auto status = staged.initializeImpl(c, kind, pool_available, ctx);
        if (status.encounteredError())
            return CResult<CCompiledStreamValues>::propagateFailure(status);
        return staged;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CCompiledStreamValues(const CStreamValueConfiguration& c, StreamDocumentKind kind,
                          StreamPoolAvailability pool_available)
        : CCompiledStreamValues(CUnchecked{}, c) {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(initializeImpl(c, kind, pool_available, ctx));
    }
#endif
    CResult<const CStreamStringCodec*> stringImpl(StreamStringRole role,
                                                  CCallStackDebugContext& context) const {
        auto i = static_cast<std::size_t>(role);
        if (i >= m_strings.size())
            LO6RS_FAIL(context, CError("invalid stream string role"));
        return m_strings[i].get();
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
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
    CResult<const memory::Vector<std::string>*>
    dependenciesImpl(StreamStringRole role, CCallStackDebugContext& ctx) const {
        auto i = static_cast<std::size_t>(role);
        if (i >= m_dependencies.size())
            LO6RS_FAIL(
                ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION, "invalid stream string role"));
        return &m_dependencies[i];
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    const auto& dependencies(StreamStringRole role) const {
        CCallStackDebugContext ctx;
        return *detail::legacy_result_value(dependenciesImpl(role, ctx));
    }
#endif
};
/// Document-local dispatch over a borrowed compiled plan and borrowed services.
/// The plan and service owners must outlive this session.
class CStreamValueSession : public CStreamValueAccess {
    const CCompiledStreamValues& m_values;
    CStreamStringServices m_services;
    StreamOpaquePolicy m_opaque;

    struct CValidated {};
    CStreamValueSession(CValidated, const CCompiledStreamValues& values,
                        CStreamStringServices services, StreamOpaquePolicy opaque)
        : m_values(values), m_services(services), m_opaque(opaque) {}
    static CResult<std::monostate> validateImpl(const CCompiledStreamValues& values,
                                                const CStreamStringServices& services,
                                                CCallStackDebugContext& ctx) {
        if (values.needsPool() && (!services.m_pPool || !services.m_pIndices))
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                   "missing stream session dictionary services"));
        return std::monostate{};
    }

public:
    static CResult<CStreamValueSession> createImpl(const CCompiledStreamValues& values,
                                                   CStreamStringServices services,
                                                   StreamOpaquePolicy opaque,
                                                   CCallStackDebugContext& ctx) {
        const auto valid = validateImpl(values, services, ctx);
        if (valid.encounteredError())
            return CResult<CStreamValueSession>::propagateFailure(valid);
        return CStreamValueSession(CValidated{}, values, services, opaque);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CStreamValueSession(const CCompiledStreamValues& values, CStreamStringServices services = {},
                        StreamOpaquePolicy opaque = StreamOpaquePolicy::REJECT)
        : CStreamValueSession(CValidated{}, values, services, opaque) {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(validateImpl(values, services, ctx));
    }
#endif
    const CStreamStringServices& services() const noexcept {
        return m_services;
    }
    bool preservesOpaqueValues() const noexcept override {
        return m_opaque == StreamOpaquePolicy::PRESERVE_COMPATIBLE;
    }
    CResult<std::monostate> writeIntegerImpl(std::ostream& out, std::uint64_t bits,
                                             CStreamIntegerShape shape,
                                             CCallStackDebugContext& context) const override {
        CCallStackDebugContext::CFrame frame(context, {"configured integer output"});
        const auto max = stream_detail::integer_max_impl(shape, context);
        if (max.encounteredError())
            return CResult<std::monostate>::propagateFailure(max);
        if (bits > max.value())
            LO6RS_FAIL(context,
                       CError(ErrorCode::INTEGER_WIDTH_EXCEEDED, "stream integer width exceeded"));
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
            LO6RS_FAIL(context,
                       CError(ErrorCode::INVALID_INTEGER_SHAPE, "invalid floating storage width"));
        const CStreamIntegerShape shape{bytes, StreamSignedness::UNSIGNED_VALUE};
        const auto max = stream_detail::integer_max_impl(shape, context);
        if (max.encounteredError())
            return CResult<bool>::propagateFailure(max);
        if (bits > max.value())
            LO6RS_FAIL(context, CError(ErrorCode::INTEGER_WIDTH_EXCEEDED,
                                       "stream floating bit width exceeded"));
        const auto status = codec_ptr->writeImpl(out, bits, shape, context);
        if (status.encounteredError())
            return CResult<bool>::propagateFailure(status);
        if (!out)
            LO6RS_FAIL(context, CError(ErrorCode::OUTPUT_FAILURE, "stream floating write failed"));
        return true;
    }
    CResult<std::optional<std::uint64_t>>
    readFloatingBitsImpl(std::istream& in, unsigned bytes,
                         CCallStackDebugContext& context) const override {
        const auto* codec_ptr = m_values.floatingBits();
        if (!codec_ptr)
            return std::optional<std::uint64_t>{};
        CCallStackDebugContext::CFrame frame(context, {"configured floating bits"});
        if (bytes != 4 && bytes != 8)
            LO6RS_FAIL(context,
                       CError(ErrorCode::INVALID_INTEGER_SHAPE, "invalid floating storage width"));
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
    CResult<std::monostate>
    writeStringImpl(std::ostream& out, std::string_view value, const CContext& c,
                    CCallStackDebugContext& context,
                    StreamStringRole role = StreamStringRole::VALUE) const override {
        CCallStackDebugContext::CFrame frame(
            context, {"configured string output", {}, std::string(c.field().m_name)});
        if (value.size() > c.limits().m_maxString)
            LO6RS_FAIL(context,
                       CError(ErrorCode::STRING_LIMIT_EXCEEDED, "stream string limit exceeded"));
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
    CResult<std::string>
    readStringImpl(std::istream& in, const CContext& c, CCallStackDebugContext& context,
                   StreamStringRole role = StreamStringRole::VALUE) const override {
        CCallStackDebugContext::CFrame frame(
            context, {"configured string", {}, std::string(c.field().m_name)});
        const auto codec = m_values.stringImpl(role, context);
        if (codec.encounteredError())
            return CResult<std::string>::propagateFailure(codec);
        auto value = codec.value()->readImpl(in, c, m_services, context);
        if (value.encounteredError())
            return value;
        if (value.value().size() > c.limits().m_maxString)
            LO6RS_FAIL(context,
                       CError(ErrorCode::STRING_LIMIT_EXCEEDED, "stream string limit exceeded"));
        if (in.bad() || in.fail())
            LO6RS_FAIL(context, CError(ErrorCode::INPUT_FAILURE, "invalid stream string"));
        return value;
    }
};
} // namespace lo6rs::serialization
