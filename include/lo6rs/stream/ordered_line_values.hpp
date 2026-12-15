/** @file
 * @brief Compose ordered lexical field occurrences with typed record values.
 */
#pragma once
#include <lo6rs/stream/ordered_lines.hpp>
#include <lo6rs/stream/record_values.hpp>
#include <sstream>

namespace lo6rs::serialization {
namespace stream_detail {
inline COrderedLineRecord read_ordered_field(const COrderedLineGrammar& grammar,
                                             std::string_view name, CRecordInput& in,
                                             const CContext& c) {
    auto field = grammar.readField(in.m_stream, in.remaining(), c);
    if (field.name() != name)
        throw CLegacyException("unexpected ordered line field name");
    return field;
}
template <class T>
void decode_ordered_payload(const CStreamRecordValue<T>& codec, std::string_view payload, T& value,
                            const CContext& c) {
    auto options = c;
    options.limits().m_maxGraphBytes = payload.size();
    std::istringstream storage{std::string(payload)};
    detail::CLimitedInput bound(storage.rdbuf(), payload.size());
    std::istream input(&bound);
    CRecordInput operation{input, bound};
    codec.read(operation, value, options);
    if (bound.remaining())
        throw CLegacyException("unconsumed ordered line payload");
}
template <class T>
void encode_ordered_payload(const COrderedLineGrammar& grammar, std::string_view name,
                            const CStreamRecordValue<T>& codec, const T& value, CRecordOutput& out,
                            const CContext& c) {
    auto remaining = grammar.fieldValueBudget(name, out.remaining(), c);
    auto options = c;
    options.limits().m_maxGraphBytes = remaining;
    std::ostringstream storage;
    detail::CLimitedOutput bound(storage.rdbuf(), remaining);
    std::ostream output(&bound);
    CRecordOutput operation{output, remaining};
    codec.write(operation, value, options);
    const auto payload = storage.str();
    detail::literal(out.m_stream, grammar.encodeField(name, payload, out.remaining(), c));
}
} // namespace stream_detail

/// Raw text occupying the remainder of an independently bounded payload.
/// Do not use directly before another value in the same unframed extent.
/// No trimming, quoting, character conversion or terminator is implied.
template <class String = std::string> CStreamRecordValue<String> record_remaining_text() {
    return {[](auto& in, String& value, const CContext& c) {
                const auto size = in.remaining();
                if (size > c.limits().m_maxString ||
                    size > static_cast<std::size_t>(std::numeric_limits<std::streamsize>::max()))
                    throw CLegacyException("record text exceeds string limit");
                value.resize(size);
                if (size && !in.m_stream.read(value.data(), static_cast<std::streamsize>(size)))
                    throw CLegacyException("truncated record text");
            },
            [](auto& out, const String& value, const CContext& c) {
                if (value.size() > c.limits().m_maxString || value.size() > out.remaining())
                    throw CLegacyException("record text exceeds byte or string limit");
                detail::literal(out.m_stream, std::string_view(value));
            }};
}

/// A required direct field with a separately chosen lexical label and typed
/// payload. Repeated labels are legal across steps; order identifies them.
/// Null, unexpected labels and trailing payload bytes are rejected. The
/// caller's record plan supplies semantic validation and atomic publication.
template <class T>
CStreamRecordValue<T> record_ordered_line(COrderedLineGrammar grammar, std::string name,
                                          CStreamRecordValue<T> codec) {
    grammar.validateFieldName(name);
    return {[grammar, name, codec](auto& in, T& value, const CContext& c) {
                const auto field = stream_detail::read_ordered_field(grammar, name, in, c);
                if (field.kind() != OrderedLineKind::FIELD)
                    throw CLegacyException("unexpected null ordered line field");
                stream_detail::decode_ordered_payload(codec, field.value(), value, c);
            },
            [grammar, name, codec](auto& out, const T& value, const CContext& c) {
                stream_detail::encode_ordered_payload(grammar, name, codec, value, out, c);
            }};
}

/// A required occurrence with an explicit null token. Empty payloads remain
/// present values, and absent occurrences are not silently mapped to null.
template <class T>
CStreamRecordValue<std::optional<T>> record_ordered_optional_line(COrderedLineGrammar grammar,
                                                                  std::string name,
                                                                  CStreamRecordValue<T> codec) {
    grammar.validateFieldName(name);
    if (!grammar.hasNullToken())
        throw CLegacyException("ordered optional field requires a null token");
    return {[grammar, name, codec](auto& in, std::optional<T>& value, const CContext& c) {
                const auto field = stream_detail::read_ordered_field(grammar, name, in, c);
                if (field.kind() == OrderedLineKind::NULL_FIELD)
                    value.reset();
                else
                    stream_detail::decode_ordered_payload(codec, field.value(), value.emplace(), c);
            },
            [grammar, name, codec](auto& out, const std::optional<T>& value, const CContext& c) {
                if (value)
                    stream_detail::encode_ordered_payload(grammar, name, codec, *value, out, c);
                else
                    detail::literal(out.m_stream,
                                    grammar.encodeField(name, std::nullopt, out.remaining(), c));
            }};
}
namespace stream_detail {
template <class T>
void write_ordered_block(const COrderedLineGrammar& grammar, std::string_view name,
                         std::string_view tag, const CStreamRecordValue<T>& codec, const T& value,
                         CRecordOutput& out, const CContext& c) {
    auto remaining = std::min(out.remaining(), c.limits().m_maxGraphBytes);
    auto options = c;
    options.limits().m_maxGraphBytes = remaining;
    std::ostringstream storage;
    detail::CLimitedOutput bound(storage.rdbuf(), remaining);
    std::ostream output(&bound);
    CRecordOutput operation{output, remaining};
    codec.write(operation, value, options);
    detail::literal(out.m_stream,
                    grammar.encodeBlock(name, tag, storage.str(), out.remaining(), c));
}
} // namespace stream_detail

/// A complete non-null block with an explicit physical label and tag. The
/// child codec runs on a private, exactly bounded, rebased extent. It may be
/// another prepared record, including nested ordered blocks.
template <class T>
CStreamRecordValue<T> record_ordered_block(COrderedLineGrammar grammar, std::string name,
                                           std::string tag, CStreamRecordValue<T> codec) {
    grammar.validateFieldName(name);
    (void)grammar.encodeField(name, tag, std::numeric_limits<std::size_t>::max());
    return {[grammar, name, tag, codec](auto& in, T& value, const CContext& c) {
                const auto block = grammar.readBlock(in.m_stream, in.remaining(), c);
                const auto& header = block.records().front();
                if (header.name() != name || header.kind() != OrderedLineKind::FIELD ||
                    header.value() != tag)
                    throw CLegacyException("unexpected ordered block header");
                stream_detail::decode_ordered_payload(codec, grammar.blockBody(block, c), value, c);
            },
            [grammar, name, tag, codec](auto& out, const T& value, const CContext& c) {
                stream_detail::write_ordered_block(grammar, name, tag, codec, value, out, c);
            }};
}

/// A count-free sequence inside one explicitly named and tagged block.
/// The grammar establishes the exact child extent before decoding. Only a
/// complete block ends the sequence; an unknown or malformed child fails.
/// An empty block is a zero-element sequence, not a null occurrence.
template <class Container, class T>
CStreamRecordValue<Container>
record_ordered_block_sequence(COrderedLineGrammar grammar, std::string name, std::string tag,
                              CStreamRecordValue<T> element, std::size_t minimum = 0,
                              std::size_t maximum = std::numeric_limits<std::size_t>::max()) {
    if (minimum > maximum)
        throw CLegacyException("invalid record sequence cardinality");
    CStreamRecordValue<Container> body{
        [element, minimum, maximum](auto& in, Container& values, const CContext& c) {
            stream_detail::read_extent_elements(in, values, element, minimum, maximum, c);
        },
        [element, minimum, maximum](auto& out, const Container& values, const CContext& c) {
            stream_detail::write_extent_elements(out, values, element, minimum, maximum, c);
        }};
    return record_ordered_block(std::move(grammar), std::move(name), std::move(tag),
                                std::move(body));
}

/// A required block occurrence which may instead be an explicit null field.
/// Neither absence nor a different type tag is accepted as a null value.
template <class T>
CStreamRecordValue<std::optional<T>>
record_ordered_optional_block(COrderedLineGrammar grammar, std::string name, std::string tag,
                              CStreamRecordValue<T> codec) {
    grammar.validateFieldName(name);
    if (!grammar.hasNullToken())
        throw CLegacyException("ordered optional block requires a null token");
    (void)grammar.encodeField(name, tag, std::numeric_limits<std::size_t>::max());
    return {
        [grammar, name, tag, codec](auto& in, std::optional<T>& value, const CContext& c) {
            const auto block = grammar.readBlock(in.m_stream, in.remaining(), c);
            const auto& header = block.records().front();
            if (header.name() != name)
                throw CLegacyException("unexpected ordered block label");
            if (header.kind() == OrderedLineKind::NULL_FIELD)
                value.reset();
            else {
                if (header.value() != tag)
                    throw CLegacyException("unexpected ordered block tag");
                stream_detail::decode_ordered_payload(codec, grammar.blockBody(block, c),
                                                      value.emplace(), c);
            }
        },
        [grammar, name, tag, codec](auto& out, const std::optional<T>& value, const CContext& c) {
            if (value)
                stream_detail::write_ordered_block(grammar, name, tag, codec, *value, out, c);
            else
                detail::literal(out.m_stream,
                                grammar.encodeField(name, std::nullopt, out.remaining(), c));
        }};
}
} // namespace lo6rs::serialization
