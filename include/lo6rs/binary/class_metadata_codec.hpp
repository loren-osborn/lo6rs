/** @file
 * @brief Physical encoding of Binary class metadata strings, counts and type shapes.
 */
#pragma once
#include <lo6rs/binary/type_layout_codec.hpp>
#include <lo6rs/formats/sessions.hpp>
#include <lo6rs/stream/strings.hpp>
#include <limits>

namespace lo6rs::serialization::binary_detail {
/// Borrows one document's prepared codecs and value session. Does not register
/// classes, interpret native definitions or own dictionary state.
class CClassMetadataCodec {
    const CStreamIndexCodec& m_index;
    const CStreamValueAccess& m_values;
    const CStreamStringCodec* m_pStringOverride;
    using Status = CResult<std::monostate>;

public:
    CClassMetadataCodec(const CStreamIndexCodec& index, const CStreamValueAccess& values,
                        const CStreamIndexCodec* index_override_ptr = nullptr,
                        const CStreamStringCodec* string_override_ptr = nullptr)
        : m_index(index_override_ptr ? *index_override_ptr : index), m_values(values),
          m_pStringOverride(string_override_ptr) {}
    const CStreamIndexCodec& index() const noexcept {
        return m_index;
    }
    Status writeStringImpl(std::ostream& out, std::string_view value, const CContext& c,
                           StreamStringRole role, CCallStackDebugContext& ctx) const {
        if (!m_pStringOverride)
            return m_values.writeStringImpl(out, value, c, ctx, role);
        if (value.size() > c.limits().m_maxString)
            LO6RS_FAIL(ctx, CError(ErrorCode::STRING_LIMIT_EXCEEDED,
                                   "class dictionary string limit exceeded"));
        const auto status = m_pStringOverride->writeImpl(out, value, c, {}, ctx);
        if (status.encounteredError())
            return status;
        if (!out)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::OUTPUT_FAILURE, "class dictionary string write failed"));
        return std::monostate{};
    }
    CResult<std::string> readStringImpl(std::istream& in, const CContext& c, StreamStringRole role,
                                        CCallStackDebugContext& ctx) const {
        if (!m_pStringOverride)
            return m_values.readStringImpl(in, c, ctx, role);
        auto result = m_pStringOverride->readImpl(in, c, {}, ctx);
        if (result.encounteredError())
            return result;
        if (!in || result.value().size() > c.limits().m_maxString)
            LO6RS_FAIL(ctx, CError("class dictionary string limit exceeded"));
        return result;
    }
    Status writeTypeImpl(std::ostream& out, const CBinaryTypeLayout& type, const CContext& c,
                         std::size_t depth, CCallStackDebugContext& ctx) const {
        return write_type_layout_impl(
            out, type, index(), c, depth,
            [&](std::ostream& stream, std::string_view text) {
                return writeStringImpl(stream, text, c, StreamStringRole::SCHEMA, ctx);
            },
            ctx);
    }
    CResult<CBinaryTypeLayout> readTypeImpl(std::istream& in, const CContext& c, std::size_t depth,
                                            CCallStackDebugContext& ctx) const {
        return read_type_layout_impl(
            in, index(), c, depth,
            [&](std::istream& stream) {
                return readStringImpl(stream, c, StreamStringRole::SCHEMA, ctx);
            },
            ctx);
    }
    /// Encode one already selected local class description. The enclosing section
    /// owns the stream and any staged dictionary session. No native registration.
    Status writeClassImpl(std::ostream& out, const CBinaryClassLayout& entry, const CContext& c,
                          CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(
            ctx, {"encode Binary class metadata", {}, {}, entry.m_name});
        if (entry.m_name.empty() || entry.m_properties.size() > c.limits().m_maxCollection ||
            (entry.m_parent && *entry.m_parent == std::numeric_limits<std::size_t>::max()))
            LO6RS_FAIL(ctx, CError("invalid binary class definition"));
        if (const auto status =
                writeStringImpl(out, entry.m_name, c, StreamStringRole::CLASS_NAME, ctx);
            status.encounteredError())
            return status;
        if (const auto status =
                index().writeImpl(out, entry.m_parent ? *entry.m_parent + 1 : 0, ctx);
            status.encounteredError())
            return status;
        if (const auto status = index().writeImpl(out, entry.m_properties.size(), ctx);
            status.encounteredError())
            return status;
        for (const auto& property : entry.m_properties) {
            if (const auto status =
                    writeStringImpl(out, property.m_name, c, StreamStringRole::SCHEMA, ctx);
                status.encounteredError())
                return status;
            if (const auto status =
                    writeTypeImpl(out, property.m_type, c, c.limits().m_maxDepth, ctx);
                status.encounteredError())
                return status;
        }
        if (!out)
            LO6RS_FAIL(ctx, CError(ErrorCode::OUTPUT_FAILURE,
                                   "binary class dictionary byte limit exceeded"));
        return std::monostate{};
    }
    /// Stage one complete class record. Only preceding class indices may be parents.
    CResult<CBinaryClassLayout> readClassImpl(std::istream& in, std::size_t slot, const CContext& c,
                                              std::string_view reserved_field,
                                              CCallStackDebugContext& ctx) const {
        using Result = CResult<CBinaryClassLayout>;
        CCallStackDebugContext::CFrame frame(ctx, {"decode Binary class metadata"});
        auto name = readStringImpl(in, c, StreamStringRole::CLASS_NAME, ctx);
        if (name.encounteredError())
            return Result::propagateFailure(name);
        const auto parent = index().readImpl(in, ctx);
        if (parent.encounteredError())
            return Result::propagateFailure(parent);
        if (name.value().empty() || parent.value() > slot)
            LO6RS_FAIL(ctx, CError("invalid binary class definition"));
        CBinaryClassLayout entry{::lo6rs::detail::take_fresh_success(std::move(name)),
                                 parent.value() ? std::optional<std::size_t>(parent.value() - 1)
                                                : std::nullopt,
                                 {}};
        const auto count = read_dictionary_count_impl(in, index(), c, ctx);
        if (count.encounteredError())
            return Result::propagateFailure(count);
        for (std::size_t i = 0; i < count.value(); ++i) {
            auto field = readStringImpl(in, c, StreamStringRole::SCHEMA, ctx);
            if (field.encounteredError())
                return Result::propagateFailure(field);
            if (field.value().empty() ||
                (!reserved_field.empty() && field.value() == reserved_field))
                LO6RS_FAIL(ctx, CError("invalid binary field name"));
            auto type = readTypeImpl(in, c, c.limits().m_maxDepth, ctx);
            if (type.encounteredError())
                return Result::propagateFailure(type);
            entry.m_properties.push_back({::lo6rs::detail::take_fresh_success(std::move(field)),
                                          ::lo6rs::detail::take_fresh_success(std::move(type))});
        }
        if (!in)
            LO6RS_FAIL(ctx, CError(ErrorCode::INPUT_FAILURE, "invalid binary class definition"));
        return entry;
    }
#if LO6RS_HAS_EXCEPTIONS
    // Temporary adapters for surrounding document services.
    /// @exceptionsonly
    void writeString(std::ostream& out, std::string_view value, const CContext& c,
                     StreamStringRole role) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(writeStringImpl(out, value, c, role, ctx));
    }
    /// @exceptionsonly
    std::string readString(std::istream& in, const CContext& c, StreamStringRole role) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(readStringImpl(in, c, role, ctx));
    }
    /// @exceptionsonly
    void writeType(std::ostream& out, const CBinaryTypeLayout& type, const CContext& c,
                   std::size_t depth) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(writeTypeImpl(out, type, c, depth, ctx));
    }
    /// @exceptionsonly
    CBinaryTypeLayout readType(std::istream& in, const CContext& c, std::size_t depth) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(readTypeImpl(in, c, depth, ctx));
    }
#endif
};
} // namespace lo6rs::serialization::binary_detail
