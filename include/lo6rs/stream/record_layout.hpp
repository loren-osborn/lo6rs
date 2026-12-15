/** @file
 * @brief Ordered typed record layouts with extents derived from preceding fields.
 */
#pragma once
#include <lo6rs/formats/sequence.hpp>
#include <lo6rs/formats/byte_io.hpp>
#include <lo6rs/formats/text_scalar_read.hpp>
#include <lo6rs/stream/record_locals.hpp>
#include <lo6rs/stream/record_values.hpp>
#include <sstream>
#include <tuple>

namespace lo6rs::serialization {
/// A positional record builder, independent of native object envelopes.
/// Accessors select private read storage and const write storage. Extent expressions
/// and checks must depend only on fields available at that point in the read order.
/// Extent/count arithmetic must be checked by the caller. Callbacks are trusted.
/// prepare() and asValue() capture the current field list, not a mutable builder alias.
template <class Record> class CStreamRecordLayout {
    struct CField {
        std::string m_name;
        std::function<void(stream_detail::CRecordInput&, Record&, const CContext&,
                           stream_detail::CRecordLocals&)>
            m_read;
        std::function<void(stream_detail::CRecordOutput&, const Record&, const CContext&,
                           stream_detail::CRecordLocals&)>
            m_write;
        const void* m_local_ptr = nullptr;
        bool m_bPhysical = true;
        std::optional<CBinaryTypeLayout> m_description{};
    };
    memory::Vector<CField> m_fields;
    memory::Vector<CField> m_suffixes;
    struct CTextDelimiters {
        char m_open, m_close, m_separator;
    };
    std::optional<CTextDelimiters> m_textDelimiters;
    // Optional framing of the complete ordered list of physical steps.
    void (*m_pReadSequence)(const CStreamRecordLayout&, stream_detail::CRecordInput&, Record&,
                            const CContext&, stream_detail::CRecordLocals&) = nullptr;
    void (*m_pWriteSequence)(const CStreamRecordLayout&, stream_detail::CRecordOutput&,
                             const Record&, const CContext&,
                             stream_detail::CRecordLocals&) = nullptr;

    bool hasLocal(const void* identity_ptr) const {
        return identity_ptr &&
               std::any_of(m_fields.begin(), m_fields.end(),
                           [&](const auto& field) { return field.m_local_ptr == identity_ptr; });
    }

    template <class Access>
    using Value = std::remove_cvref_t<std::invoke_result_t<const Access&, Record&>>;

    template <class Access> static constexpr void requireAccess() {
        using T = Value<Access>;
        static_assert(std::same_as<std::invoke_result_t<const Access&, Record&>, T&>,
                      "record read accessor must return mutable storage");
        using ConstResult = std::invoke_result_t<const Access&, const Record&>;
        static_assert(std::same_as<ConstResult, const T&> || std::same_as<ConstResult, T>,
                      "record write accessor must expose the same value without mutable storage");
    }
    static void requireDepth(const CContext& c) {
        if (!c.limits().m_maxDepth)
            throw CLegacyException("serialization depth limit exceeded");
    }
    static void readField(const CField& field, stream_detail::CRecordInput& in, Record& record,
                          const CContext& c, stream_detail::CRecordLocals& locals) {
        try {
            field.m_read(in, record, c, locals);
            if (!in.m_stream)
                throw CLegacyException("record read failed");
        } catch (const CLegacyException& e) {
            throw CLegacyException(field.m_name + ": " + e.what());
        }
    }
    static void writeField(const CField& field, stream_detail::CRecordOutput& out,
                           const Record& record, const CContext& c,
                           stream_detail::CRecordLocals& locals) {
        try {
            field.m_write(out, record, c, locals);
            if (!out.m_stream)
                throw CLegacyException("record write failed");
        } catch (const CLegacyException& e) {
            throw CLegacyException(field.m_name + ": " + e.what());
        }
    }
    std::size_t physicalFieldCount() const {
        return static_cast<std::size_t>(std::count_if(
            m_fields.begin(), m_fields.end(), [](const auto& field) { return field.m_bPhysical; }));
    }
    template <class F>
    static void readSequence(const CStreamRecordLayout& layout, stream_detail::CRecordInput& in,
                             Record& record, const CContext& c,
                             stream_detail::CRecordLocals& locals) {
        const auto count = layout.physicalFieldCount();
        if (count > c.limits().m_maxCollection)
            throw CLegacyException("record sequence exceeds collection limit");
        const auto child = c.sequenceElement();
        auto sequence = detail::sequence_reader<F>(in.m_stream, count, c);
        for (const auto& field : layout.m_fields) {
            if (!field.m_bPhysical) {
                readField(field, in, record, child, locals);
                continue;
            }
            if (!sequence.next())
                throw CLegacyException("missing record sequence item");
            sequence.beginItem();
            readField(field, in, record, child, locals);
            sequence.item();
        }
        sequence.finish();
    }
    template <class F>
    static void writeSequence(const CStreamRecordLayout& layout, stream_detail::CRecordOutput& out,
                              const Record& record, const CContext& c,
                              stream_detail::CRecordLocals& locals) {
        const auto count = layout.physicalFieldCount();
        if (count > c.limits().m_maxCollection)
            throw CLegacyException("record sequence exceeds collection limit");
        const auto child = c.sequenceElement();
        detail::sequence_begin<F>(out.m_stream, count, c);
        std::size_t index = 0;
        for (const auto& field : layout.m_fields) {
            if (!field.m_bPhysical) {
                writeField(field, out, record, child, locals);
                continue;
            }
            detail::sequence_item_begin<F>(out.m_stream, c, index++);
            writeField(field, out, record, child, locals);
            detail::sequence_item_end<F>(out.m_stream, c);
        }
        detail::sequence_end<F>(out.m_stream, c);
    }
    void readDelimited(stream_detail::CRecordInput& in, Record& record, const CContext& c,
                       stream_detail::CRecordLocals& locals) const {
        if (c.hasRepresentationServices())
            throw CLegacyException("delimited record requires native Text grammar");
        if (physicalFieldCount() > c.limits().m_maxCollection)
            throw CLegacyException("record exceeds collection limit");
        const auto syntax = *m_textDelimiters;
        const auto child = c.sequenceElement();
        detail::CTextTokenBoundary boundary(in.m_stream, syntax.m_close,
                                            syntax.m_separator == '-' ? 0 : syntax.m_separator);
        detail::expect(in.m_stream, syntax.m_open);
        bool first_bool = true;
        for (const auto& field : m_fields) {
            if (field.m_bPhysical && !std::exchange(first_bool, false))
                detail::expect(in.m_stream, syntax.m_separator);
            readField(field, in, record, child, locals);
        }
        detail::expect(in.m_stream, syntax.m_close);
    }
    void writeDelimited(stream_detail::CRecordOutput& out, const Record& record, const CContext& c,
                        stream_detail::CRecordLocals& locals) const {
        if (c.hasRepresentationServices())
            throw CLegacyException("delimited record requires native Text grammar");
        if (physicalFieldCount() > c.limits().m_maxCollection)
            throw CLegacyException("record exceeds collection limit");
        const auto syntax = *m_textDelimiters;
        const auto child = c.sequenceElement();
        detail::put(out.m_stream, syntax.m_open);
        bool first_bool = true;
        for (const auto& field : m_fields) {
            if (field.m_bPhysical && !std::exchange(first_bool, false)) {
                if (syntax.m_separator != ',' && syntax.m_separator != ';')
                    detail::put(out.m_stream, ' ');
                detail::put(out.m_stream, syntax.m_separator);
                detail::put(out.m_stream, ' ');
            }
            writeField(field, out, record, child, locals);
        }
        detail::put(out.m_stream, syntax.m_close);
    }
    void readFields(stream_detail::CRecordInput& in, Record& record, const CContext& c) const {
        requireDepth(c);
        stream_detail::CRecordLocals locals;
        if (m_textDelimiters)
            readDelimited(in, record, c, locals);
        else if (m_pReadSequence)
            m_pReadSequence(*this, in, record, c, locals);
        else
            for (const auto& field : m_fields)
                readField(field, in, record, c, locals);
        for (const auto& suffix : m_suffixes)
            readField(suffix, in, record, c, locals);
    }
    void writeFields(stream_detail::CRecordOutput& out, const Record& record,
                     const CContext& c) const {
        requireDepth(c);
        stream_detail::CRecordLocals locals;
        if (m_textDelimiters)
            writeDelimited(out, record, c, locals);
        else if (m_pWriteSequence)
            m_pWriteSequence(*this, out, record, c, locals);
        else
            for (const auto& field : m_fields)
                writeField(field, out, record, c, locals);
        for (const auto& suffix : m_suffixes)
            writeField(suffix, out, record, c, locals);
    }
    Record readBounded(std::istream& in, std::size_t limit, const CContext& c) const {
        requireDepth(c);
        if (!in)
            throw CLegacyException("record source stream is not readable");
        detail::CLimitedInput bounded(in.rdbuf(), limit);
        std::istream source(&bounded);
        stream_detail::CRecordInput operation{source, bounded};
        Record record{};
        readFields(operation, record, c);
        return record;
    }

public:
    /// True before any framing, field, validation step or suffix is installed.
    bool emptyUnframed() const noexcept {
        return m_fields.empty() && m_suffixes.empty() && !m_textDelimiters && !m_pReadSequence;
    }
    /// Frame the ordered physical steps as a fixed-cardinality sequence in F.
    /// Each serialized step is one item; checks consume no items or bytes.
    /// Use value codecs appropriate to that grammar.
    template <class F> CStreamRecordLayout& sequenceFields() {
        m_textDelimiters.reset();
        m_pReadSequence = &readSequence<F>;
        m_pWriteSequence = &writeSequence<F>;
        return *this;
    }
    /// Fixed-cardinality native Text punctuation framing. Whitespace is ignored
    /// around punctuation. A hyphen separator after a scalar requires whitespace
    /// before the hyphen. '+' is reserved for optional metadata suffixes.
    /// Value codecs must respect the selected lexical boundaries.
    CStreamRecordLayout& textDelimitedFields(char open, char close, char separator) {
        if (!((open == '(' && close == ')') || (open == '[' && close == ']') ||
              (open == '{' && close == '}')) ||
            std::string_view(",;:-|").find(separator) == std::string_view::npos)
            throw CLegacyException("unsupported Text record delimiters");
        m_textDelimiters = CTextDelimiters{open, close, separator};
        m_pReadSequence = nullptr;
        m_pWriteSequence = nullptr;
        return *this;
    }
    /// Describe exactly the supported standalone physical steps, in wire order.
    /// Unknown callbacks, Text framing, suffixes and derived layouts remain
    /// executable but cannot be advertised as a qualified Binary schema.
    std::optional<CBinaryTypeLayout> binaryDescription() const {
        if (m_textDelimiters || !m_suffixes.empty())
            return {};
        const char* framing = !m_pReadSequence                            ? "positional"
                              : m_pReadSequence == &readSequence<CBinary> ? "uint32-le-count"
                              : m_pReadSequence == &readSequence<CWire>   ? "uint32-varuint-count"
                                                                          : nullptr;
        if (!framing)
            return {};
        CBinaryTypeLayout result{"record", {framing}, {}};
        for (const auto& field : m_fields) {
            if (!field.m_bPhysical)
                continue;
            if (!field.m_description)
                return {};
            result.m_children.push_back({"record-field", {field.m_name}, {*field.m_description}});
        }
        return result;
    }
    /// Copy the field plan into a snapshot with no mutable builder alias.
    std::shared_ptr<const CStreamRecordLayout> prepare() const {
        return memory::make_shared<CStreamRecordLayout>(*this);
    }
    /// Embed a snapshot as a nested record value. Nested records consume depth.
    CStreamRecordValue<Record> asValue() const {
        auto layout_ptr = prepare();
        return {[layout_ptr](auto& in, Record& record, const CContext& c) {
                    layout_ptr->readFields(in, record, c.nested());
                },
                [layout_ptr](auto& out, const Record& record, const CContext& c) {
                    layout_ptr->writeFields(out, record, c.nested());
                }};
    }
    /// Append a value after the complete primary record, outside its sequence
    /// framing. Suffixes share the byte/depth budget and are part of snapshots.
    /// The caller must select a grammar with an unambiguous boundary.
    template <class Access, class T>
    CStreamRecordLayout& suffix(std::string name, Access access, CStreamRecordValue<T> codec) {
        requireAccess<Access>();
        static_assert(std::same_as<Value<Access>, T>);
        m_suffixes.push_back({std::move(name),
                              [access, codec](auto& in, auto& record, const auto& c, auto&) {
                                  codec.read(in, std::invoke(access, record), c);
                              },
                              [access, codec](auto& out, const auto& record, const auto& c, auto&) {
                                  codec.write(out, std::invoke(access, record), c);
                              }});
        return *this;
    }
    /// Bind any prepared value representation to native member or accessor storage.
    template <class Access, class T>
    CStreamRecordLayout& value(std::string name, Access access, CStreamRecordValue<T> codec) {
        requireAccess<Access>();
        static_assert(std::same_as<Value<Access>, T>);
        m_fields.push_back({std::move(name),
                            [access, codec](auto& in, auto& record, const auto& c, auto&) {
                                codec.read(in, std::invoke(access, record), c);
                            },
                            [access, codec](auto& out, const auto& record, const auto& c, auto&) {
                                codec.write(out, std::invoke(access, record), c);
                            },
                            nullptr, true, codec.binaryDescription()});
        return *this;
    }
    /// Read physical metadata into a private slot; derive it from the source record on write.
    /// Each key may be declared only once in a layout. The derivation must return T exactly.
    template <class T, class Derive>
    CStreamRecordLayout& local(std::string name, CStreamRecordLocal<T> key,
                               CStreamRecordValue<T> codec, Derive derive) {
        static_assert(std::same_as<std::invoke_result_t<const Derive&, const Record&>, T>);
        if (!key.m_identity_ptr || hasLocal(key.m_identity_ptr.get()))
            throw CLegacyException("invalid or duplicate record local declaration");
        m_fields.push_back(
            {std::move(name),
             [key, codec](auto& in, auto&, const auto& c, auto& locals) {
                 T value{};
                 codec.read(in, value, c);
                 locals.set(key, std::move(value));
             },
             [key, codec, derive](auto& out, const auto& record, const auto& c, auto& locals) {
                 T value = std::invoke(derive, record);
                 codec.write(out, value, c);
                 locals.set(key, std::move(value));
             },
             key.m_identity_ptr.get()});
        return *this;
    }
    /// Encode a semantic field once and expose its value as a typed local for
    /// later physical steps. The local is a copy, not a view of mutable storage.
    template <class Access, class T>
        requires std::copy_constructible<T>
    CStreamRecordLayout& valueAsLocal(std::string name, Access access, CStreamRecordLocal<T> key,
                                      CStreamRecordValue<T> codec) {
        requireAccess<Access>();
        static_assert(std::same_as<Value<Access>, T>);
        if (!key.m_identity_ptr || hasLocal(key.m_identity_ptr.get()))
            throw CLegacyException("invalid or duplicate record local declaration");
        m_fields.push_back(
            {std::move(name),
             [access, key, codec](auto& in, auto& record, const auto& c, auto& locals) {
                 auto& value = std::invoke(access, record);
                 codec.read(in, value, c);
                 locals.set(key, value);
             },
             [access, key, codec](auto& out, const auto& record, const auto& c, auto& locals) {
                 const auto& value = std::invoke(access, record);
                 codec.write(out, value, c);
                 locals.set(key, value);
             },
             key.m_identity_ptr.get(), true, codec.binaryDescription()});
        return *this;
    }
    /// Bind a value representation selected using an explicitly declared earlier local.
    template <class Access, class T, class Factory>
    CStreamRecordLayout& valueFrom(std::string name, Access access, CStreamRecordLocal<T> key,
                                   Factory factory) {
        return valueFrom(std::move(name), std::move(access), std::tuple{std::move(key)},
                         std::move(factory));
    }
    /// Select a representation from multiple typed locals, all declared earlier.
    /// The factory receives the locals in tuple order, not the partially read record.
    /// Instance-dependent codecs have no automatic stable Binary description.
    template <class Access, class... T, class Factory>
        requires(sizeof...(T) > 0)
    CStreamRecordLayout& valueFrom(std::string name, Access access,
                                   std::tuple<CStreamRecordLocal<T>...> keys, Factory factory) {
        requireAccess<Access>();
        static_assert(std::same_as<std::invoke_result_t<const Factory&, const T&...>,
                                   CStreamRecordValue<Value<Access>>>);
        if (!std::apply(
                [&](const auto&... key) { return (hasLocal(key.m_identity_ptr.get()) && ...); },
                keys))
            throw CLegacyException("record local dependency must be declared first");
        auto select = [keys = std::move(keys), factory = std::move(factory)](const auto& locals) {
            return std::apply(
                [&](const auto&... key) { return std::invoke(factory, locals.get(key)...); }, keys);
        };
        m_fields.push_back(
            {std::move(name),
             [access, select](auto& in, auto& record, const auto& c, auto& locals) {
                 select(locals).read(in, std::invoke(access, record), c);
             },
             [access, select](auto& out, const auto& record, const auto& c, auto& locals) {
                 select(locals).write(out, std::invoke(access, record), c);
             }});
        return *this;
    }
    /// Bind a native integral field to an existing physical integer codec.
    template <class Access>
    CStreamRecordLayout& integer(std::string name, Access access,
                                 std::shared_ptr<const CStreamIntegerCodec> codec_ptr) {
        return value(std::move(name), access, record_integer<Value<Access>>(std::move(codec_ptr)));
    }
    /// Emit and verify a format marker without adding semantic storage.
    template <std::integral T>
    CStreamRecordLayout& constant(std::string name, T expected,
                                  std::shared_ptr<const CStreamIntegerCodec> codec_ptr) {
        auto codec = record_integer<T>(std::move(codec_ptr));
        m_fields.push_back({std::move(name),
                            [expected, codec](auto& in, auto&, const auto& c, auto&) {
                                T actual{};
                                codec.read(in, actual, c);
                                if (actual != expected)
                                    throw CLegacyException("record constant mismatch");
                            },
                            [expected, codec](auto& out, const auto&, const auto& c, auto&) {
                                codec.write(out, expected, c);
                            }});
        return *this;
    }
    /// Unprefixed bytes whose extent is supplied by prior fields (possibly zero).
    template <class Access, class Extent>
    CStreamRecordLayout& bytes(std::string name, Access access, Extent extent) {
        requireAccess<Access>();
        static_assert(
            std::same_as<std::invoke_result_t<const Extent&, const Record&>, std::size_t>);
        m_fields.push_back(
            {std::move(name),
             [access, extent](auto& in, auto& record, const auto& c, auto&) {
                 const auto size = std::invoke(extent, std::as_const(record));
                 stream_detail::read_record_bytes(in, std::invoke(access, record), size, c);
             },
             [access, extent](auto& out, const auto& record, const auto& c, auto&) {
                 const auto size = std::invoke(extent, record);
                 stream_detail::write_record_bytes(out, std::invoke(access, record), size, c);
             }});
        return *this;
    }
    /// Bind a string using a self-delimiting, context-independent string codec.
    template <class Access>
    CStreamRecordLayout& string(std::string name, Access access,
                                std::shared_ptr<const CStreamStringCodec> codec_ptr) {
        return value(std::move(name), access, record_string<Value<Access>>(std::move(codec_ptr)));
    }
    /// A sequence whose count comes from preceding fields; any value representation may be used.
    template <class Access, class Count, class T>
    CStreamRecordLayout& collection(std::string name, Access access, Count count,
                                    CStreamRecordValue<T> element) {
        requireAccess<Access>();
        static_assert(std::same_as<std::invoke_result_t<const Count&, const Record&>, std::size_t>);
        m_fields.push_back(
            {std::move(name),
             [access, count, element](auto& in, auto& record, const auto& c, auto&) {
                 const auto size = std::invoke(count, std::as_const(record));
                 stream_detail::read_record_sequence(in, std::invoke(access, record), size, element,
                                                     c);
             },
             [access, count, element](auto& out, const auto& record, const auto& c, auto&) {
                 const auto size = std::invoke(count, record);
                 stream_detail::write_record_sequence(out, std::invoke(access, record), size,
                                                      element, c);
             }});
        return *this;
    }
    /// Convenience composition: a dependent sequence of optional nested records.
    /// The supplied nested builder is snapshotted when this field is added.
    template <class Access, class Count, class Item>
    CStreamRecordLayout& nullableRecords(std::string name, Access access, Count count,
                                         std::shared_ptr<const CStreamRecordLayout<Item>> item_ptr,
                                         std::shared_ptr<const CStreamBooleanCodec> presence_ptr) {
        if (!item_ptr)
            throw CLegacyException("missing nested record");
        return collection(
            std::move(name), access, count,
            record_optional(item_ptr->asValue(), record_boolean(std::move(presence_ptr))));
    }
    /// Validate a record at an explicit point in the layout, without consuming bytes.
    template <class Predicate> CStreamRecordLayout& check(std::string name, Predicate predicate) {
        m_fields.push_back({std::move(name),
                            [predicate](auto&, auto& record, const auto&, auto&) {
                                if (!std::invoke(predicate, std::as_const(record)))
                                    throw CLegacyException("record constraint failed");
                            },
                            [predicate](auto&, const auto& record, const auto&, auto&) {
                                if (!std::invoke(predicate, record))
                                    throw CLegacyException("record constraint failed");
                            },
                            nullptr, false});
        return *this;
    }
    /// Read a single record from a consecutive stream; leave the next record untouched.
    /// A failed read consumes an unspecified prefix but does not publish partial storage.
    Record readPrefix(std::istream& in, const CContext& c = {}) const {
        return readBounded(in, c.limits().m_maxGraphBytes, c);
    }
    /// Read exactly one record from a complete byte buffer; reject trailing bytes.
    Record decode(std::string_view data, const CContext& c = {}) const {
        if (data.size() > c.limits().m_maxGraphBytes)
            throw CLegacyException("record input exceeds byte budget");
        std::istringstream in{std::string(data)};
        auto record = readBounded(in, data.size(), c);
        if (in.rdbuf()->sgetc() != std::char_traits<char>::eof())
            throw CLegacyException("trailing record bytes");
        return record;
    }
    /// Encode into private bounded storage. No partial result is returned on failure.
    std::string encode(const Record& record, const CContext& c = {}) const {
        return encodeTextIndented(record, c, 0);
    }
    /// A native Text caller may inherit presentation indentation without sharing
    /// mutable stream-formatting state with the staged body.
    std::string encodeTextIndented(const Record& record, const CContext& c, long text_depth) const {
        requireDepth(c);
        std::stringbuf buffer;
        auto remaining = c.limits().m_maxGraphBytes;
        detail::CLimitedOutput bounded(&buffer, remaining);
        std::ostream out(&bounded);
        out.iword(CText::depthSlot()) = text_depth;
        stream_detail::CRecordOutput operation{out, remaining};
        stream_detail::CRecordTreeWriteScope scope(c);
        writeFields(operation, record, scope.options());
        return std::move(buffer).str();
    }
};
} // namespace lo6rs::serialization
