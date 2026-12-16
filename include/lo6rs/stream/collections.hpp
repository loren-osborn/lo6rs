/** @file
 * @brief Property collection cardinality and item boundary codecs.
 */
#pragma once
#include <lo6rs/formats/text_layout.hpp>
#include <lo6rs/stream/indices.hpp>
#include <limits>

namespace lo6rs::serialization {
// Collections describe cardinality, not the byte length of their payload.
/// Physical boundaries of a property collection; cardinality is not a byte extent.
/// Implementations must honor Context collection limits and probe only between items.
class CStreamCollectionCodec : public CStreamCollectionAccess {
public:
    /// Non-null only for a plain count prefix with no additional item framing.
    virtual std::shared_ptr<const CStreamIndexCodec> countCodec() const noexcept {
        return {};
    }
    virtual StreamRepresentation representation() const noexcept = 0;
    virtual CStreamBoundary boundaryContract() const noexcept = 0;
};
namespace stream_detail {
using CollectionStatus = CResult<std::monostate>;
using CollectionCount = CResult<std::optional<std::size_t>>;
using CollectionCodecResult = CResult<std::shared_ptr<const CStreamCollectionCodec>>;
class CCountedCollection final : public CStreamCollectionCodec {
    struct Validated {};
    std::shared_ptr<const CStreamIndexCodec> m_pCount;

public:
    CCountedCollection(Validated, std::shared_ptr<const CStreamIndexCodec> count_ptr)
        : m_pCount(std::move(count_ptr)) {}
    static CollectionCodecResult createImpl(std::shared_ptr<const CStreamIndexCodec> count_ptr,
                                            CCallStackDebugContext& context) {
        if (!count_ptr)
            LO6RS_FAIL(context, CError("missing collection count codec"));
        auto status = require_index_boundary_impl(count_ptr->boundaryContract(), context);
        if (status.encounteredError())
            return CollectionCodecResult::propagateFailure(status);
        return std::shared_ptr<const CStreamCollectionCodec>(
            std::make_shared<CCountedCollection>(Validated{}, std::move(count_ptr)));
    }
    std::shared_ptr<const CStreamIndexCodec> countCodec() const noexcept override {
        return m_pCount;
    }
    StreamRepresentation representation() const noexcept override {
        return m_pCount->representation();
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::ELEMENT_COUNT};
    }
    CollectionStatus beginWriteImpl(std::ostream& out, std::size_t n, const CContext& c,
                                    CCallStackDebugContext& context) const override {
        if (n > c.limits().m_maxCollection)
            LO6RS_FAIL(context, CError("collection limit exceeded"));
        return m_pCount->writeImpl(out, n, context);
    }
    CollectionStatus itemBeginWriteImpl(std::ostream&, const CContext&, std::size_t,
                                        CCallStackDebugContext&) const override {
        return std::monostate{};
    }
    CollectionStatus itemEndWriteImpl(std::ostream&, const CContext&,
                                      CCallStackDebugContext&) const override {
        return std::monostate{};
    }
    CollectionStatus endWriteImpl(std::ostream&, const CContext&,
                                  CCallStackDebugContext&) const override {
        return std::monostate{};
    }
    CollectionCount beginReadImpl(std::istream& in, const CContext& c,
                                  CCallStackDebugContext& context) const override {
        auto count = m_pCount->readImpl(in, context);
        if (count.encounteredError())
            return CollectionCount::propagateFailure(count);
        if (count.value() > c.limits().m_maxCollection)
            LO6RS_FAIL(context, CError("collection limit exceeded"));
        return std::optional<std::size_t>{count.value()};
    }
    CResult<bool> hasItemImpl(std::istream&, const CContext&,
                              CCallStackDebugContext& context) const override {
        LO6RS_FAIL(context, CError("counted collection does not probe markers"));
    }
    CollectionStatus itemBeginReadImpl(std::istream&, const CContext&, std::size_t,
                                       CCallStackDebugContext&) const override {
        return std::monostate{};
    }
    CollectionStatus itemEndReadImpl(std::istream&, const CContext&,
                                     CCallStackDebugContext&) const override {
        return std::monostate{};
    }
    CollectionStatus endReadImpl(std::istream&, const CContext&,
                                 CCallStackDebugContext&) const override {
        return std::monostate{};
    }
};
// An explicit item marker makes the closing marker unambiguous even when a
// self-delimiting binary element starts with the closing byte. Only probe
// between elements; never scan payload bytes for markers.
class CMarkedCollection final : public CStreamCollectionCodec {
    struct Validated {};
    char m_begin, m_item, m_end;
    static CollectionStatus expectByte(std::istream& in, char expected,
                                       CCallStackDebugContext& context) {
        auto value = detail::read_byte_impl(in, context);
        if (value.encounteredError())
            return CollectionStatus::propagateFailure(value);
        if (value.value() != expected)
            LO6RS_FAIL(context, CError("invalid collection marker"));
        return std::monostate{};
    }

public:
    CMarkedCollection(Validated, char begin, char item, char end)
        : m_begin(begin), m_item(item), m_end(end) {}
    static CollectionCodecResult createImpl(char begin, char item, char end,
                                            CCallStackDebugContext& context) {
        if (item == end)
            LO6RS_FAIL(context, CError("ambiguous collection item and end markers"));
        return std::shared_ptr<const CStreamCollectionCodec>(
            std::make_shared<CMarkedCollection>(Validated{}, begin, item, end));
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::ENCLOSURE};
    }
    CollectionStatus beginWriteImpl(std::ostream& out, std::size_t n, const CContext& c,
                                    CCallStackDebugContext& context) const override {
        if (n > c.limits().m_maxCollection)
            LO6RS_FAIL(context, CError("collection limit exceeded"));
        return detail::write_byte_impl(out, m_begin, context);
    }
    CollectionStatus itemBeginWriteImpl(std::ostream& out, const CContext&, std::size_t,
                                        CCallStackDebugContext& context) const override {
        return detail::write_byte_impl(out, m_item, context);
    }
    CollectionStatus itemEndWriteImpl(std::ostream&, const CContext&,
                                      CCallStackDebugContext&) const override {
        return std::monostate{};
    }
    CollectionStatus endWriteImpl(std::ostream& out, const CContext&,
                                  CCallStackDebugContext& context) const override {
        return detail::write_byte_impl(out, m_end, context);
    }
    CollectionCount beginReadImpl(std::istream& in, const CContext&,
                                  CCallStackDebugContext& context) const override {
        auto status = expectByte(in, m_begin, context);
        if (status.encounteredError())
            return CollectionCount::propagateFailure(status);
        return std::optional<std::size_t>{};
    }
    CResult<bool> hasItemImpl(std::istream& in, const CContext&,
                              CCallStackDebugContext& context) const override {
        int byte{};
        if (!detail::input_configuration_supported(in) || !detail::peek_text_token(in, byte))
            LO6RS_FAIL(context, detail::byte_read_error(in));
        if (byte == std::char_traits<char>::to_int_type(m_item))
            return true;
        if (byte == std::char_traits<char>::to_int_type(m_end))
            return false;
        LO6RS_FAIL(context, CError("invalid or truncated collection marker"));
    }
    CollectionStatus itemBeginReadImpl(std::istream& in, const CContext&, std::size_t,
                                       CCallStackDebugContext& context) const override {
        return expectByte(in, m_item, context);
    }
    CollectionStatus itemEndReadImpl(std::istream&, const CContext&,
                                     CCallStackDebugContext&) const override {
        return std::monostate{};
    }
    CollectionStatus endReadImpl(std::istream& in, const CContext&,
                                 CCallStackDebugContext& context) const override {
        return expectByte(in, m_end, context);
    }
};
} // namespace stream_detail

// These two layouts share the native Text lexical grammar. Only whitespace
// changes; the existing discovery and opaque-value scanners remain valid.
enum class TextCollectionLayout { INDENTED, COMPACT };
namespace stream_detail {
class CTextCollection final : public CStreamCollectionCodec {
    struct Validated {};
    TextCollectionLayout m_layout;

public:
    CTextCollection(Validated, TextCollectionLayout layout) : m_layout(layout) {}
    static CollectionCodecResult createImpl(TextCollectionLayout layout,
                                            CCallStackDebugContext& context) {
        switch (layout) {
        case TextCollectionLayout::INDENTED: {
            static const auto ptr = std::make_shared<CTextCollection>(Validated{}, layout);
            return std::shared_ptr<const CStreamCollectionCodec>(ptr);
        }
        case TextCollectionLayout::COMPACT: {
            static const auto ptr = std::make_shared<CTextCollection>(Validated{}, layout);
            return std::shared_ptr<const CStreamCollectionCodec>(ptr);
        }
        }
        LO6RS_FAIL(context, CError("invalid text collection layout"));
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::TEXT_COMPATIBLE;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::ENCLOSURE};
    }
    CollectionStatus beginWriteImpl(std::ostream& out, std::size_t n, const CContext& c,
                                    CCallStackDebugContext& context) const override {
        if (n > c.limits().m_maxCollection)
            LO6RS_FAIL(context, CError("collection limit exceeded"));
        const long depth = out.iword(detail::text_depth_slot());
        if (depth < 0 || depth == std::numeric_limits<long>::max())
            LO6RS_FAIL(context, CError("invalid Text indentation depth"));
        auto status =
            detail::write_byte_impl(out, detail::text_syntax(c).m_collectionOpen, context);
        if (status.encounteredError())
            return status;
        out.iword(detail::text_depth_slot()) = depth + 1;
        out.iword(detail::text_empty_slot()) = 1;
        return std::monostate{};
    }
    CollectionStatus itemBeginWriteImpl(std::ostream& out, const CContext& c, std::size_t,
                                        CCallStackDebugContext& context) const override {
        if (m_layout == TextCollectionLayout::INDENTED) {
            auto status = detail::text_line_impl(out, detail::text_syntax(c).m_indentation,
                                                 out.iword(detail::text_depth_slot()), context);
            if (status.encounteredError())
                return status;
        }
        out.iword(detail::text_empty_slot()) = 0;
        return std::monostate{};
    }
    CollectionStatus itemEndWriteImpl(std::ostream& out, const CContext& c,
                                      CCallStackDebugContext& context) const override {
        auto status = detail::write_byte_impl(out, detail::text_syntax(c).m_separator, context);
        if (status.hasValue())
            out.iword(detail::text_empty_slot()) = 0;
        return status;
    }
    CollectionStatus endWriteImpl(std::ostream& out, const CContext& c,
                                  CCallStackDebugContext& context) const override {
        const long depth = out.iword(detail::text_depth_slot());
        if (depth <= 0)
            LO6RS_FAIL(context, CError("invalid Text indentation depth"));
        if (m_layout == TextCollectionLayout::INDENTED && !out.iword(detail::text_empty_slot())) {
            auto status = detail::text_line_impl(out, detail::text_syntax(c).m_indentation,
                                                 depth - 1, context);
            if (status.encounteredError())
                return status;
        }
        auto status =
            detail::write_byte_impl(out, detail::text_syntax(c).m_collectionClose, context);
        if (status.encounteredError())
            return status;
        out.iword(detail::text_depth_slot()) = depth - 1;
        out.iword(detail::text_empty_slot()) = 0;
        return std::monostate{};
    }
    CollectionCount beginReadImpl(std::istream& in, const CContext& c,
                                  CCallStackDebugContext& context) const override {
        auto status =
            detail::expect_delimiter_impl(in, detail::text_syntax(c).m_collectionOpen, context);
        if (status.encounteredError())
            return CollectionCount::propagateFailure(status);
        return std::optional<std::size_t>{};
    }
    CResult<bool> hasItemImpl(std::istream& in, const CContext& c,
                              CCallStackDebugContext& context) const override {
        int byte{};
        if (!detail::skip_text_whitespace(in) || !detail::peek_text_token(in, byte))
            LO6RS_FAIL(context, detail::byte_read_error(in));
        if (byte == EOF)
            LO6RS_FAIL(context, CError("truncated sequence"));
        return byte != detail::text_syntax(c).m_collectionClose;
    }
    CollectionStatus itemBeginReadImpl(std::istream&, const CContext&, std::size_t,
                                       CCallStackDebugContext&) const override {
        return std::monostate{};
    }
    CollectionStatus itemEndReadImpl(std::istream& in, const CContext& c,
                                     CCallStackDebugContext& context) const override {
        return detail::expect_delimiter_impl(in, detail::text_syntax(c).m_separator, context);
    }
    CollectionStatus endReadImpl(std::istream& in, const CContext& c,
                                 CCallStackDebugContext& context) const override {
        return detail::expect_delimiter_impl(in, detail::text_syntax(c).m_collectionClose, context);
    }
};
} // namespace stream_detail

/// Construct checked physical collection policies without requiring exceptions.
[[nodiscard]] inline stream_detail::CollectionCodecResult
tryCountedCollection(std::shared_ptr<const CStreamIndexCodec> count_ptr) {
    CCallStackDebugContext context;
    return stream_detail::CCountedCollection::createImpl(std::move(count_ptr), context);
}
[[nodiscard]] inline stream_detail::CollectionCodecResult tryMarkedCollection(char begin, char item,
                                                                              char end) {
    CCallStackDebugContext context;
    return stream_detail::CMarkedCollection::createImpl(begin, item, end, context);
}
[[nodiscard]] inline stream_detail::CollectionCodecResult
tryTextCollection(TextCollectionLayout layout = TextCollectionLayout::INDENTED) {
    CCallStackDebugContext context;
    return stream_detail::CTextCollection::createImpl(layout, context);
}
#if LO6RS_HAS_EXCEPTIONS
// Temporary construction adapters for legacy format configuration consumers.
/// @exceptionsonly
inline std::shared_ptr<const CStreamCollectionCodec>
counted_collection(std::shared_ptr<const CStreamIndexCodec> count_ptr) {
    return detail::legacy_result_value(tryCountedCollection(std::move(count_ptr)));
}
/// @exceptionsonly
inline std::shared_ptr<const CStreamCollectionCodec> marked_collection(char begin, char item,
                                                                       char end) {
    return detail::legacy_result_value(tryMarkedCollection(begin, item, end));
}
/// @exceptionsonly
inline std::shared_ptr<const CStreamCollectionCodec>
text_collection(TextCollectionLayout layout = TextCollectionLayout::INDENTED) {
    return detail::legacy_result_value(tryTextCollection(layout));
}
#endif
} // namespace lo6rs::serialization
