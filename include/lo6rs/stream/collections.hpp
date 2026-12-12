/** @file
 * @brief Property collection cardinality and item boundary codecs.
 */
#pragma once
#include <lo6rs/formats/text.hpp>
#include <lo6rs/stream/indices.hpp>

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
class CCountedCollection final : public CStreamCollectionCodec {
    std::shared_ptr<const CStreamIndexCodec> m_pCount;

public:
    explicit CCountedCollection(std::shared_ptr<const CStreamIndexCodec> count_ptr)
        : m_pCount(std::move(count_ptr)) {
        if (!m_pCount)
            throw CError("missing collection count codec");
        require_stream_index_boundary(m_pCount->boundaryContract());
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
    void beginWrite(std::ostream& out, std::size_t n, const CContext& c) const override {
        if (n > c.limits().m_maxCollection)
            throw CError("collection limit exceeded");
        m_pCount->write(out, n);
    }
    void itemBeginWrite(std::ostream&, const CContext&, std::size_t) const override {}
    void itemEndWrite(std::ostream&, const CContext&) const override {}
    void endWrite(std::ostream&, const CContext&) const override {}
    std::optional<std::size_t> beginRead(std::istream& in, const CContext&) const override {
        return m_pCount->read(in);
    }
    bool hasItem(std::istream&, const CContext&) const override {
        throw CError("counted collection does not probe markers");
    }
    void itemBeginRead(std::istream&, const CContext&, std::size_t) const override {}
    void itemEndRead(std::istream&, const CContext&) const override {}
    void endRead(std::istream&, const CContext&) const override {}
};
// An explicit item marker makes the closing marker unambiguous even when a
// self-delimiting binary element starts with the closing byte. Only probe
// between elements; never scan payload bytes for markers.
class CMarkedCollection final : public CStreamCollectionCodec {
    char m_begin, m_item, m_end;
    static void expectByte(std::istream& in, char expected) {
        if (detail::get(in) != expected)
            throw CError("invalid collection marker");
    }

public:
    CMarkedCollection(char begin, char item, char end) : m_begin(begin), m_item(item), m_end(end) {
        if (m_item == m_end)
            throw CError("ambiguous collection item and end markers");
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::ENCLOSURE};
    }
    void beginWrite(std::ostream& out, std::size_t n, const CContext& c) const override {
        if (n > c.limits().m_maxCollection)
            throw CError("collection limit exceeded");
        detail::put(out, m_begin);
    }
    void itemBeginWrite(std::ostream& out, const CContext&, std::size_t) const override {
        detail::put(out, m_item);
    }
    void itemEndWrite(std::ostream&, const CContext&) const override {}
    void endWrite(std::ostream& out, const CContext&) const override {
        detail::put(out, m_end);
    }
    std::optional<std::size_t> beginRead(std::istream& in, const CContext&) const override {
        expectByte(in, m_begin);
        return std::nullopt;
    }
    bool hasItem(std::istream& in, const CContext&) const override {
        auto b = in.rdbuf()->sgetc();
        if (b == std::char_traits<char>::to_int_type(m_item))
            return true;
        if (b == std::char_traits<char>::to_int_type(m_end))
            return false;
        throw CError("invalid or truncated collection marker");
    }
    void itemBeginRead(std::istream& in, const CContext&, std::size_t) const override {
        expectByte(in, m_item);
    }
    void itemEndRead(std::istream&, const CContext&) const override {}
    void endRead(std::istream& in, const CContext&) const override {
        expectByte(in, m_end);
    }
};
} // namespace stream_detail
inline std::shared_ptr<const CStreamCollectionCodec>
counted_collection(std::shared_ptr<const CStreamIndexCodec> count_ptr) {
    return std::make_shared<stream_detail::CCountedCollection>(std::move(count_ptr));
}
inline std::shared_ptr<const CStreamCollectionCodec> marked_collection(char begin, char item,
                                                                       char end) {
    return std::make_shared<stream_detail::CMarkedCollection>(begin, item, end);
}
// These two layouts share the native Text lexical grammar. Only whitespace
// changes; the existing discovery and opaque-value scanners remain valid.
enum class TextCollectionLayout { INDENTED, COMPACT };
namespace stream_detail {
class CTextCollection final : public CStreamCollectionCodec {
    TextCollectionLayout m_layout;

public:
    explicit CTextCollection(TextCollectionLayout layout) : m_layout(layout) {
        if (layout != TextCollectionLayout::INDENTED && layout != TextCollectionLayout::COMPACT)
            throw CError("invalid text collection layout");
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::TEXT_COMPATIBLE;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::ENCLOSURE};
    }
    void beginWrite(std::ostream& out, std::size_t n, const CContext& c) const override {
        if (n > c.limits().m_maxCollection)
            throw CError("collection limit exceeded");
        detail::put(out, detail::text_syntax(c).m_collectionOpen);
        ++out.iword(CText::depthSlot());
        out.iword(CText::emptySlot()) = 1;
    }
    void itemBeginWrite(std::ostream& out, const CContext& c, std::size_t) const override {
        out.iword(CText::emptySlot()) = 0;
        if (m_layout == TextCollectionLayout::INDENTED)
            detail::text_line(out, c);
    }
    void itemEndWrite(std::ostream& out, const CContext& c) const override {
        out.iword(CText::emptySlot()) = 0;
        detail::put(out, detail::text_syntax(c).m_separator);
    }
    void endWrite(std::ostream& out, const CContext& c) const override {
        --out.iword(CText::depthSlot());
        if (m_layout == TextCollectionLayout::INDENTED && !out.iword(CText::emptySlot()))
            detail::text_line(out, c);
        detail::put(out, detail::text_syntax(c).m_collectionClose);
        out.iword(CText::emptySlot()) = 0;
    }
    std::optional<std::size_t> beginRead(std::istream& in, const CContext& c) const override {
        detail::expect(in, detail::text_syntax(c).m_collectionOpen);
        return std::nullopt;
    }
    bool hasItem(std::istream& in, const CContext& c) const override {
        in >> std::ws;
        if (in.peek() == EOF)
            throw CError("truncated sequence");
        return in.peek() != detail::text_syntax(c).m_collectionClose;
    }
    void itemBeginRead(std::istream&, const CContext&, std::size_t) const override {}
    void itemEndRead(std::istream& in, const CContext& c) const override {
        detail::expect(in, detail::text_syntax(c).m_separator);
    }
    void endRead(std::istream& in, const CContext& c) const override {
        detail::expect(in, detail::text_syntax(c).m_collectionClose);
    }
};
} // namespace stream_detail
inline std::shared_ptr<const CStreamCollectionCodec>
text_collection(TextCollectionLayout layout = TextCollectionLayout::INDENTED) {
    static const auto indented_ptr =
        std::make_shared<stream_detail::CTextCollection>(TextCollectionLayout::INDENTED);
    static const auto compact_ptr =
        std::make_shared<stream_detail::CTextCollection>(TextCollectionLayout::COMPACT);
    switch (layout) {
    case TextCollectionLayout::INDENTED:
        return indented_ptr;
    case TextCollectionLayout::COMPACT:
        return compact_ptr;
    }
    throw CError("invalid text collection layout");
}
} // namespace lo6rs::serialization
