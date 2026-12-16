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
    using Status = stream_detail::RecordStatus;
    struct CField {
        std::string m_name;
        std::function<Status(stream_detail::CRecordInput&, Record&, const CContext&,
                             stream_detail::CRecordLocals&, CCallStackDebugContext&)>
            m_read;
        std::function<Status(stream_detail::CRecordOutput&, const Record&, const CContext&,
                             stream_detail::CRecordLocals&, CCallStackDebugContext&)>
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
    Status (*m_pReadSequence)(const CStreamRecordLayout&, stream_detail::CRecordInput&, Record&,
                              const CContext&, stream_detail::CRecordLocals&,
                              CCallStackDebugContext&) = nullptr;
    Status (*m_pWriteSequence)(const CStreamRecordLayout&, stream_detail::CRecordOutput&,
                               const Record&, const CContext&, stream_detail::CRecordLocals&,
                               CCallStackDebugContext&) = nullptr;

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
    static Status requireDepth(const CContext& c, CCallStackDebugContext& ctx) {
        if (!c.limits().m_maxDepth)
            LO6RS_FAIL(ctx, CError("serialization depth limit exceeded"));
        return std::monostate{};
    }
    static Status readField(const CField& field, stream_detail::CRecordInput& in, Record& record,
                            const CContext& c, stream_detail::CRecordLocals& locals,
                            CCallStackDebugContext& ctx) {
        const auto status = stream_detail::record_callback_impl(ctx, [&]() -> Status {
            auto result = field.m_read(in, record, c, locals, ctx);
            if (result.encounteredError())
                return result;
            if (!in.m_stream)
                LO6RS_FAIL(ctx, CError(ErrorCode::INPUT_FAILURE, "record read failed"));
            return std::monostate{};
        });
        if (status.encounteredError())
            return Status::propagateFailure(status, {"read record field", {}, field.m_name});
        return status;
    }
    static Status writeField(const CField& field, stream_detail::CRecordOutput& out,
                             const Record& record, const CContext& c,
                             stream_detail::CRecordLocals& locals, CCallStackDebugContext& ctx) {
        const auto status = stream_detail::record_callback_impl(ctx, [&]() -> Status {
            auto result = field.m_write(out, record, c, locals, ctx);
            if (result.encounteredError())
                return result;
            if (!out.m_stream)
                LO6RS_FAIL(ctx, CError(ErrorCode::OUTPUT_FAILURE, "record write failed"));
            return std::monostate{};
        });
        if (status.encounteredError())
            return Status::propagateFailure(status, {"write record field", {}, field.m_name});
        return status;
    }
    std::size_t physicalFieldCount() const {
        return static_cast<std::size_t>(std::count_if(
            m_fields.begin(), m_fields.end(), [](const auto& field) { return field.m_bPhysical; }));
    }
    template <class F>
    static Status readSequence(const CStreamRecordLayout& layout, stream_detail::CRecordInput& in,
                               Record& record, const CContext& c,
                               stream_detail::CRecordLocals& locals, CCallStackDebugContext& ctx) {
        return stream_detail::record_callback_impl(ctx, [&]() -> Status {
            const auto count = layout.physicalFieldCount();
            if (count > c.limits().m_maxCollection)
                LO6RS_FAIL(ctx, CError("record sequence exceeds collection limit"));
            const auto child = c.sequenceElementImpl(ctx);
            if (child.encounteredError())
                return Status::propagateFailure(child);
            auto opened = [&]() -> CResult<detail::CSequenceReader> {
                if constexpr (detail::NativeSequence<F>)
                    return detail::sequence_reader_impl<F>(in.m_stream, count, c, ctx);
#if LO6RS_HAS_EXCEPTIONS
                else
                    return detail::sequence_reader<F>(in.m_stream, count, c);
#endif
            }();
            if (opened.encounteredError())
                return Status::propagateFailure(opened);
            auto sequence = ::lo6rs::detail::take_fresh_success(std::move(opened));
            for (const auto& field : layout.m_fields) {
                if (field.m_bPhysical) {
                    const auto next = sequence.nextImpl(ctx);
                    if (next.encounteredError())
                        return Status::propagateFailure(next);
                    if (!next.value())
                        LO6RS_FAIL(ctx, CError("missing record sequence item"));
                    const auto begin = sequence.beginItemImpl(ctx);
                    if (begin.encounteredError())
                        return begin;
                }
                const auto status = readField(field, in, record, child.value(), locals, ctx);
                if (status.encounteredError())
                    return status;
                if (field.m_bPhysical) {
                    const auto end = sequence.itemImpl(ctx);
                    if (end.encounteredError())
                        return end;
                }
            }
            return sequence.finishImpl(ctx);
        });
    }
    template <class F>
    static Status writeSequence(const CStreamRecordLayout& layout,
                                stream_detail::CRecordOutput& out, const Record& record,
                                const CContext& c, stream_detail::CRecordLocals& locals,
                                CCallStackDebugContext& ctx) {
        return stream_detail::record_callback_impl(ctx, [&]() -> Status {
            const auto count = layout.physicalFieldCount();
            if (count > c.limits().m_maxCollection)
                LO6RS_FAIL(ctx, CError("record sequence exceeds collection limit"));
            const auto child = c.sequenceElementImpl(ctx);
            if (child.encounteredError())
                return Status::propagateFailure(child);
            if constexpr (detail::NativeSequence<F>) {
                const auto begin = detail::sequence_begin_impl<F>(out.m_stream, count, c, ctx);
                if (begin.encounteredError())
                    return begin;
            }
#if LO6RS_HAS_EXCEPTIONS
            else
                detail::sequence_begin<F>(out.m_stream, count, c);
#endif
            std::size_t index = 0;
            for (const auto& field : layout.m_fields) {
                if (field.m_bPhysical) {
                    if constexpr (detail::NativeSequence<F>) {
                        const auto begin =
                            detail::sequence_item_begin_impl<F>(out.m_stream, c, index++, ctx);
                        if (begin.encounteredError())
                            return begin;
                    }
#if LO6RS_HAS_EXCEPTIONS
                    else
                        detail::sequence_item_begin<F>(out.m_stream, c, index++);
#endif
                }
                const auto status = writeField(field, out, record, child.value(), locals, ctx);
                if (status.encounteredError())
                    return status;
                if (field.m_bPhysical) {
                    if constexpr (detail::NativeSequence<F>) {
                        const auto end = detail::sequence_item_end_impl<F>(out.m_stream, c, ctx);
                        if (end.encounteredError())
                            return end;
                    }
#if LO6RS_HAS_EXCEPTIONS
                    else
                        detail::sequence_item_end<F>(out.m_stream, c);
#endif
                }
            }
            if constexpr (detail::NativeSequence<F>)
                return detail::sequence_end_impl<F>(out.m_stream, c, ctx);
#if LO6RS_HAS_EXCEPTIONS
            else {
                detail::sequence_end<F>(out.m_stream, c);
                return std::monostate{};
            }
#endif
        });
    }
    Status readDelimited(stream_detail::CRecordInput& in, Record& record, const CContext& c,
                         stream_detail::CRecordLocals& locals, CCallStackDebugContext& ctx) const {
        if (c.hasRepresentationServices())
            LO6RS_FAIL(ctx, CError("delimited record requires native Text grammar"));
        if (physicalFieldCount() > c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("record exceeds collection limit"));
        const auto syntax = *m_textDelimiters;
        const auto child = c.sequenceElementImpl(ctx);
        if (child.encounteredError())
            return Status::propagateFailure(child);
        detail::CTextTokenBoundary boundary(in.m_stream, syntax.m_close,
                                            syntax.m_separator == '-' ? 0 : syntax.m_separator);
        const auto open = detail::expect_delimiter_impl(in.m_stream, syntax.m_open, ctx);
        if (open.encounteredError())
            return open;
        bool first_bool = true;
        for (const auto& field : m_fields) {
            if (field.m_bPhysical && !std::exchange(first_bool, false)) {
                const auto separator =
                    detail::expect_delimiter_impl(in.m_stream, syntax.m_separator, ctx);
                if (separator.encounteredError())
                    return separator;
            }
            const auto status = readField(field, in, record, child.value(), locals, ctx);
            if (status.encounteredError())
                return status;
        }
        return detail::expect_delimiter_impl(in.m_stream, syntax.m_close, ctx);
    }
    Status writeDelimited(stream_detail::CRecordOutput& out, const Record& record,
                          const CContext& c, stream_detail::CRecordLocals& locals,
                          CCallStackDebugContext& ctx) const {
        if (c.hasRepresentationServices())
            LO6RS_FAIL(ctx, CError("delimited record requires native Text grammar"));
        if (physicalFieldCount() > c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("record exceeds collection limit"));
        const auto syntax = *m_textDelimiters;
        const auto child = c.sequenceElementImpl(ctx);
        if (child.encounteredError())
            return Status::propagateFailure(child);
        const auto open = detail::write_byte_impl(out.m_stream, syntax.m_open, ctx);
        if (open.encounteredError())
            return open;
        bool first_bool = true;
        for (const auto& field : m_fields) {
            if (field.m_bPhysical && !std::exchange(first_bool, false)) {
                if (syntax.m_separator != ',' && syntax.m_separator != ';') {
                    const auto space = detail::write_byte_impl(out.m_stream, ' ', ctx);
                    if (space.encounteredError())
                        return space;
                }
                const auto separator =
                    detail::write_byte_impl(out.m_stream, syntax.m_separator, ctx);
                if (separator.encounteredError())
                    return separator;
                const auto space = detail::write_byte_impl(out.m_stream, ' ', ctx);
                if (space.encounteredError())
                    return space;
            }
            const auto status = writeField(field, out, record, child.value(), locals, ctx);
            if (status.encounteredError())
                return status;
        }
        return detail::write_byte_impl(out.m_stream, syntax.m_close, ctx);
    }
    Status readFields(stream_detail::CRecordInput& in, Record& record, const CContext& c,
                      CCallStackDebugContext& ctx) const {
        const auto depth = requireDepth(c, ctx);
        if (depth.encounteredError())
            return depth;
        stream_detail::CRecordLocals locals;
        const auto main = [&]() -> Status {
            if (m_textDelimiters)
                return readDelimited(in, record, c, locals, ctx);
            if (m_pReadSequence)
                return m_pReadSequence(*this, in, record, c, locals, ctx);
            for (const auto& field : m_fields) {
                const auto status = readField(field, in, record, c, locals, ctx);
                if (status.encounteredError())
                    return status;
            }
            return std::monostate{};
        }();
        if (main.encounteredError())
            return main;
        for (const auto& suffix : m_suffixes) {
            const auto status = readField(suffix, in, record, c, locals, ctx);
            if (status.encounteredError())
                return status;
        }
        return std::monostate{};
    }
    Status writeFields(stream_detail::CRecordOutput& out, const Record& record, const CContext& c,
                       CCallStackDebugContext& ctx) const {
        const auto depth = requireDepth(c, ctx);
        if (depth.encounteredError())
            return depth;
        stream_detail::CRecordLocals locals;
        const auto main = [&]() -> Status {
            if (m_textDelimiters)
                return writeDelimited(out, record, c, locals, ctx);
            if (m_pWriteSequence)
                return m_pWriteSequence(*this, out, record, c, locals, ctx);
            for (const auto& field : m_fields) {
                const auto status = writeField(field, out, record, c, locals, ctx);
                if (status.encounteredError())
                    return status;
            }
            return std::monostate{};
        }();
        if (main.encounteredError())
            return main;
        for (const auto& suffix : m_suffixes) {
            const auto status = writeField(suffix, out, record, c, locals, ctx);
            if (status.encounteredError())
                return status;
        }
        return std::monostate{};
    }
    CResult<Record> readBounded(std::istream& in, std::size_t limit, const CContext& c,
                                CCallStackDebugContext& ctx) const {
        const auto depth = requireDepth(c, ctx);
        if (depth.encounteredError())
            return CResult<Record>::propagateFailure(depth);
        if (!in)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::INPUT_FAILURE, "record source stream is not readable"));
        detail::CLimitedInput bounded(in.rdbuf(), limit);
        std::istream source(&bounded);
        stream_detail::CRecordInput operation{source, bounded};
        Record record{};
        const auto status = readFields(operation, record, c, ctx);
        if (status.encounteredError())
            return CResult<Record>::propagateFailure(status);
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
    template <class F>
        requires(detail::NativeSequence<F> || bool(LO6RS_HAS_EXCEPTIONS))
    CStreamRecordLayout& sequenceFields() {
        m_textDelimiters.reset();
        m_pReadSequence = &readSequence<F>;
        m_pWriteSequence = &writeSequence<F>;
        return *this;
    }
    /// Fixed-cardinality native Text punctuation framing. Whitespace is ignored
    /// around punctuation. A hyphen separator after a scalar requires whitespace
    /// before the hyphen. '+' is reserved for optional metadata suffixes.
    /// Value codecs must respect the selected lexical boundaries.
    [[nodiscard]] Status tryTextDelimitedFields(char open, char close, char separator) {
        CCallStackDebugContext context;
        if (!((open == '(' && close == ')') || (open == '[' && close == ']') ||
              (open == '{' && close == '}')) ||
            std::string_view(",;:-|").find(separator) == std::string_view::npos)
            LO6RS_FAIL(context, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                       "unsupported Text record delimiters"));
        m_textDelimiters = CTextDelimiters{open, close, separator};
        m_pReadSequence = nullptr;
        m_pWriteSequence = nullptr;
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CStreamRecordLayout& textDelimitedFields(char open, char close, char separator) {
        (void)detail::legacy_result_value(tryTextDelimitedFields(open, close, separator));
        return *this;
    }
#endif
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
        return {[layout_ptr](auto& in, Record& record, const CContext& c,
                             CCallStackDebugContext& ctx) -> Status {
                    const auto child = c.nestedImpl(ctx);
                    if (child.encounteredError())
                        return Status::propagateFailure(child);
                    return layout_ptr->readFields(in, record, child.value(), ctx);
                },
                [layout_ptr](auto& out, const Record& record, const CContext& c,
                             CCallStackDebugContext& ctx) -> Status {
                    const auto child = c.nestedImpl(ctx);
                    if (child.encounteredError())
                        return Status::propagateFailure(child);
                    return layout_ptr->writeFields(out, record, child.value(), ctx);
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
                              [access, codec](auto& in, auto& record, const auto& c, auto&,
                                              CCallStackDebugContext& ctx) -> Status {
                                  return codec.readImpl(in, std::invoke(access, record), c, ctx);
                              },
                              [access, codec](auto& out, const auto& record, const auto& c, auto&,
                                              CCallStackDebugContext& ctx) -> Status {
                                  return codec.writeImpl(out, std::invoke(access, record), c, ctx);
                              }});
        return *this;
    }
    /// Bind any prepared value representation to native member or accessor storage.
    template <class Access, class T>
    CStreamRecordLayout& value(std::string name, Access access, CStreamRecordValue<T> codec) {
        requireAccess<Access>();
        static_assert(std::same_as<Value<Access>, T>);
        m_fields.push_back({std::move(name),
                            [access, codec](auto& in, auto& record, const auto& c, auto&,
                                            CCallStackDebugContext& ctx) -> Status {
                                return codec.readImpl(in, std::invoke(access, record), c, ctx);
                            },
                            [access, codec](auto& out, const auto& record, const auto& c, auto&,
                                            CCallStackDebugContext& ctx) -> Status {
                                return codec.writeImpl(out, std::invoke(access, record), c, ctx);
                            },
                            nullptr, true, codec.binaryDescription()});
        return *this;
    }
    /// Read physical metadata into a private slot; derive it from the source record on write.
    /// Each key may be declared only once in a layout. The derivation must return T exactly.
    template <class T, class Derive>
    [[nodiscard]] Status tryLocal(std::string name, CStreamRecordLocal<T> key,
                                  CStreamRecordValue<T> codec, Derive derive) {
        CCallStackDebugContext context;
        static_assert(std::same_as<std::invoke_result_t<const Derive&, const Record&>, T>);
        if (!key.m_identity_ptr || hasLocal(key.m_identity_ptr.get()))
            LO6RS_FAIL(context, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                       "invalid or duplicate record local declaration"));
        m_fields.push_back(
            {std::move(name),
             [key, codec](auto& in, auto&, const auto& c, auto& locals,
                          CCallStackDebugContext& ctx) -> Status {
                 T value{};
                 const auto status = codec.readImpl(in, value, c, ctx);
                 if (status.encounteredError())
                     return status;
                 return locals.setImpl(key, std::move(value), ctx);
             },
             [key, codec, derive](auto& out, const auto& record, const auto& c, auto& locals,
                                  CCallStackDebugContext& ctx) -> Status {
                 T value = std::invoke(derive, record);
                 const auto status = codec.writeImpl(out, value, c, ctx);
                 if (status.encounteredError())
                     return status;
                 return locals.setImpl(key, std::move(value), ctx);
             },
             key.m_identity_ptr.get()});
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    template <class T, class Derive>
    CStreamRecordLayout& local(std::string name, CStreamRecordLocal<T> key,
                               CStreamRecordValue<T> codec, Derive derive) {
        (void)detail::legacy_result_value(
            tryLocal(std::move(name), key, std::move(codec), std::move(derive)));
        return *this;
    }
#endif
    /// Encode a semantic field once and expose its value as a typed local for
    /// later physical steps. The local is a copy, not a view of mutable storage.
    template <class Access, class T>
        requires std::copy_constructible<T>
    [[nodiscard]] Status tryValueAsLocal(std::string name, Access access, CStreamRecordLocal<T> key,
                                         CStreamRecordValue<T> codec) {
        CCallStackDebugContext context;
        requireAccess<Access>();
        static_assert(std::same_as<Value<Access>, T>);
        if (!key.m_identity_ptr || hasLocal(key.m_identity_ptr.get()))
            LO6RS_FAIL(context, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                       "invalid or duplicate record local declaration"));
        m_fields.push_back(
            {std::move(name),
             [access, key, codec](auto& in, auto& record, const auto& c, auto& locals,
                                  CCallStackDebugContext& ctx) -> Status {
                 auto& value = std::invoke(access, record);
                 const auto status = codec.readImpl(in, value, c, ctx);
                 if (status.encounteredError())
                     return status;
                 return locals.setImpl(key, value, ctx);
             },
             [access, key, codec](auto& out, const auto& record, const auto& c, auto& locals,
                                  CCallStackDebugContext& ctx) -> Status {
                 const auto& value = std::invoke(access, record);
                 const auto status = codec.writeImpl(out, value, c, ctx);
                 if (status.encounteredError())
                     return status;
                 return locals.setImpl(key, value, ctx);
             },
             key.m_identity_ptr.get(), true, codec.binaryDescription()});
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    template <class Access, class T>
        requires std::copy_constructible<T>
    CStreamRecordLayout& valueAsLocal(std::string name, Access access, CStreamRecordLocal<T> key,
                                      CStreamRecordValue<T> codec) {
        (void)detail::legacy_result_value(
            tryValueAsLocal(std::move(name), access, key, std::move(codec)));
        return *this;
    }
#endif
    /// Bind a value representation selected using an explicitly declared earlier local.
    template <class Access, class T, class Factory>
    [[nodiscard]] Status tryValueFrom(std::string name, Access access, CStreamRecordLocal<T> key,
                                      Factory factory) {
        return tryValueFrom(std::move(name), std::move(access), std::tuple{std::move(key)},
                            std::move(factory));
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    template <class Access, class T, class Factory>
    CStreamRecordLayout& valueFrom(std::string name, Access access, CStreamRecordLocal<T> key,
                                   Factory factory) {
        (void)detail::legacy_result_value(
            tryValueFrom(std::move(name), access, key, std::move(factory)));
        return *this;
    }
#endif
    /// Select a representation from multiple typed locals, all declared earlier.
    /// The factory receives the locals in tuple order, not the partially read record.
    /// Instance-dependent codecs have no automatic stable Binary description.
    template <class Access, class... T, class Factory>
        requires(sizeof...(T) > 0)
    [[nodiscard]] Status tryValueFrom(std::string name, Access access,
                                      std::tuple<CStreamRecordLocal<T>...> keys, Factory factory) {
        CCallStackDebugContext context;
        requireAccess<Access>();
        static_assert(std::same_as<std::invoke_result_t<const Factory&, const T&...>,
                                   CStreamRecordValue<Value<Access>>>);
        if (!std::apply(
                [&](const auto&... key) { return (hasLocal(key.m_identity_ptr.get()) && ...); },
                keys))
            LO6RS_FAIL(context, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                       "record local dependency must be declared first"));
        auto select =
            [keys = std::move(keys), factory = std::move(factory)](
                const auto& locals,
                CCallStackDebugContext& ctx) -> CResult<CStreamRecordValue<Value<Access>>> {
            const auto values = std::apply(
                [&](const auto&... key) { return std::tuple{locals.find(key)...}; }, keys);
            if (!std::apply([](auto... ptr) { return ((ptr != nullptr) && ...); }, values))
                LO6RS_FAIL(ctx, CError("record local is unavailable"));
            return std::apply([&](auto... ptr) { return std::invoke(factory, *ptr...); }, values);
        };
        m_fields.push_back(
            {std::move(name),
             [access, select](auto& in, auto& record, const auto& c, auto& locals,
                              CCallStackDebugContext& ctx) -> Status {
                 const auto selected = select(locals, ctx);
                 if (selected.encounteredError())
                     return Status::propagateFailure(selected);
                 return selected.value().readImpl(in, std::invoke(access, record), c, ctx);
             },
             [access, select](auto& out, const auto& record, const auto& c, auto& locals,
                              CCallStackDebugContext& ctx) -> Status {
                 const auto selected = select(locals, ctx);
                 if (selected.encounteredError())
                     return Status::propagateFailure(selected);
                 return selected.value().writeImpl(out, std::invoke(access, record), c, ctx);
             }});
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    template <class Access, class... T, class Factory>
        requires(sizeof...(T) > 0)
    CStreamRecordLayout& valueFrom(std::string name, Access access,
                                   std::tuple<CStreamRecordLocal<T>...> keys, Factory factory) {
        (void)detail::legacy_result_value(
            tryValueFrom(std::move(name), access, std::move(keys), std::move(factory)));
        return *this;
    }
#endif
    /// Bind a native integral field to an existing physical integer codec.
    template <class Access>
    [[nodiscard]] Status tryInteger(std::string name, Access access,
                                    std::shared_ptr<const CStreamIntegerCodec> codec_ptr) {
        const auto codec_result = tryRecordInteger<Value<Access>>(std::move(codec_ptr));
        if (codec_result.encounteredError())
            return Status::propagateFailure(codec_result);
        value(std::move(name), access, codec_result.value());
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    template <class Access>
    CStreamRecordLayout& integer(std::string name, Access access,
                                 std::shared_ptr<const CStreamIntegerCodec> codec_ptr) {
        (void)detail::legacy_result_value(
            tryInteger(std::move(name), access, std::move(codec_ptr)));
        return *this;
    }
#endif
    /// Emit and verify a format marker without adding semantic storage.
    template <std::integral T>
    [[nodiscard]] Status tryConstant(std::string name, T expected,
                                     std::shared_ptr<const CStreamIntegerCodec> codec_ptr) {
        const auto codec_result = tryRecordInteger<T>(std::move(codec_ptr));
        if (codec_result.encounteredError())
            return Status::propagateFailure(codec_result);
        auto codec = codec_result.value();
        m_fields.push_back({std::move(name),
                            [expected, codec](auto& in, auto&, const auto& c, auto&,
                                              CCallStackDebugContext& ctx) -> Status {
                                T actual{};
                                const auto status = codec.readImpl(in, actual, c, ctx);
                                if (status.encounteredError())
                                    return status;
                                if (actual != expected)
                                    LO6RS_FAIL(ctx, CError("record constant mismatch"));
                                return std::monostate{};
                            },
                            [expected, codec](auto& out, const auto&, const auto& c, auto&,
                                              CCallStackDebugContext& ctx) -> Status {
                                return codec.writeImpl(out, expected, c, ctx);
                            }});
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    template <std::integral T>
    CStreamRecordLayout& constant(std::string name, T expected,
                                  std::shared_ptr<const CStreamIntegerCodec> codec_ptr) {
        (void)detail::legacy_result_value(
            tryConstant(std::move(name), expected, std::move(codec_ptr)));
        return *this;
    }
#endif
    /// Unprefixed bytes whose extent is supplied by prior fields (possibly zero).
    template <class Access, class Extent>
    CStreamRecordLayout& bytes(std::string name, Access access, Extent extent) {
        requireAccess<Access>();
        static_assert(
            std::same_as<std::invoke_result_t<const Extent&, const Record&>, std::size_t>);
        m_fields.push_back({std::move(name),
                            [access, extent](auto& in, auto& record, const auto& c, auto&,
                                             CCallStackDebugContext& ctx) -> Status {
                                const auto size = std::invoke(extent, std::as_const(record));
                                return stream_detail::read_record_bytes_impl(
                                    in, std::invoke(access, record), size, c, ctx);
                            },
                            [access, extent](auto& out, const auto& record, const auto& c, auto&,
                                             CCallStackDebugContext& ctx) -> Status {
                                const auto size = std::invoke(extent, record);
                                return stream_detail::write_record_bytes_impl(
                                    out, std::invoke(access, record), size, c, ctx);
                            }});
        return *this;
    }
    /// Bind a string using a self-delimiting, context-independent string codec.
    template <class Access>
    [[nodiscard]] Status tryString(std::string name, Access access,
                                   std::shared_ptr<const CStreamStringCodec> codec_ptr) {
        const auto codec_result = tryRecordString<Value<Access>>(std::move(codec_ptr));
        if (codec_result.encounteredError())
            return Status::propagateFailure(codec_result);
        value(std::move(name), access, codec_result.value());
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    template <class Access>
    CStreamRecordLayout& string(std::string name, Access access,
                                std::shared_ptr<const CStreamStringCodec> codec_ptr) {
        (void)detail::legacy_result_value(tryString(std::move(name), access, std::move(codec_ptr)));
        return *this;
    }
#endif
    /// A sequence whose count comes from preceding fields; any value representation may be used.
    template <class Access, class Count, class T>
    CStreamRecordLayout& collection(std::string name, Access access, Count count,
                                    CStreamRecordValue<T> element) {
        requireAccess<Access>();
        static_assert(std::same_as<std::invoke_result_t<const Count&, const Record&>, std::size_t>);
        m_fields.push_back({std::move(name),
                            [access, count, element](auto& in, auto& record, const auto& c, auto&,
                                                     CCallStackDebugContext& ctx) -> Status {
                                const auto size = std::invoke(count, std::as_const(record));
                                return stream_detail::read_record_sequence_impl(
                                    in, std::invoke(access, record), size, element, c, ctx);
                            },
                            [access, count, element](auto& out, const auto& record, const auto& c,
                                                     auto&, CCallStackDebugContext& ctx) -> Status {
                                const auto size = std::invoke(count, record);
                                return stream_detail::write_record_sequence_impl(
                                    out, std::invoke(access, record), size, element, c, ctx);
                            }});
        return *this;
    }
    /// Convenience composition: a dependent sequence of optional nested records.
    /// The supplied nested builder is snapshotted when this field is added.
    template <class Access, class Count, class Item>
    [[nodiscard]] Status
    tryNullableRecords(std::string name, Access access, Count count,
                       std::shared_ptr<const CStreamRecordLayout<Item>> item_ptr,
                       std::shared_ptr<const CStreamBooleanCodec> presence_ptr) {
        CCallStackDebugContext context;
        if (!item_ptr)
            LO6RS_FAIL(context,
                       CError(ErrorCode::INVALID_STREAM_CONFIGURATION, "missing nested record"));
        const auto codec_result = tryRecordBoolean(std::move(presence_ptr));
        if (codec_result.encounteredError())
            return Status::propagateFailure(codec_result);
        collection(std::move(name), access, count,
                   record_optional(item_ptr->asValue(), codec_result.value()));
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    template <class Access, class Count, class Item>
    CStreamRecordLayout& nullableRecords(std::string name, Access access, Count count,
                                         std::shared_ptr<const CStreamRecordLayout<Item>> item_ptr,
                                         std::shared_ptr<const CStreamBooleanCodec> presence_ptr) {
        (void)detail::legacy_result_value(tryNullableRecords(
            std::move(name), access, count, std::move(item_ptr), std::move(presence_ptr)));
        return *this;
    }
#endif
    /// Validate a record at an explicit point in the layout, without consuming bytes.
    template <class Predicate> CStreamRecordLayout& check(std::string name, Predicate predicate) {
        m_fields.push_back({std::move(name),
                            [predicate](auto&, auto& record, const auto&, auto&,
                                        CCallStackDebugContext& ctx) -> Status {
                                if (!std::invoke(predicate, std::as_const(record)))
                                    LO6RS_FAIL(ctx, CError("record constraint failed"));
                                return std::monostate{};
                            },
                            [predicate](auto&, const auto& record, const auto&, auto&,
                                        CCallStackDebugContext& ctx) -> Status {
                                if (!std::invoke(predicate, record))
                                    LO6RS_FAIL(ctx, CError("record constraint failed"));
                                return std::monostate{};
                            },
                            nullptr, false});
        return *this;
    }
    /// Read a single record from a consecutive stream; leave the next record untouched.
    /// A failed read consumes an unspecified prefix but does not publish partial storage.
    CResult<Record> tryReadPrefix(std::istream& in, const CContext& c = {}) const {
        CCallStackDebugContext ctx;
        return readBounded(in, c.limits().m_maxGraphBytes, c, ctx);
    }
    /// Read exactly one record from a complete byte buffer; reject trailing bytes.
    CResult<Record> tryDecode(std::string_view data, const CContext& c = {}) const {
        CCallStackDebugContext ctx;
        if (data.size() > c.limits().m_maxGraphBytes)
            LO6RS_FAIL(ctx, CError("record input exceeds byte budget"));
        std::istringstream in{std::string(data)};
        auto record = readBounded(in, data.size(), c, ctx);
        if (record.encounteredError())
            return record;
        if (in.rdbuf()->sgetc() != std::char_traits<char>::eof())
            LO6RS_FAIL(ctx, CError("trailing record bytes"));
        return record;
    }
    /// Encode into private bounded storage. No partial result is returned on failure.
    CResult<std::string> tryEncode(const Record& record, const CContext& c = {}) const {
        return tryEncodeTextIndented(record, c, 0);
    }
    CResult<std::string> tryEncodeTextIndented(const Record& record, const CContext& c,
                                               long text_depth) const {
        CCallStackDebugContext ctx;
        const auto depth = requireDepth(c, ctx);
        if (depth.encounteredError())
            return CResult<std::string>::propagateFailure(depth);
        std::stringbuf buffer;
        auto remaining = c.limits().m_maxGraphBytes;
        detail::CLimitedOutput bounded(&buffer, remaining);
        std::ostream out(&bounded);
        out.iword(CText::depthSlot()) = text_depth;
        stream_detail::CRecordOutput operation{out, remaining};
        stream_detail::CRecordTreeWriteScope scope(c);
        if (!scope.valid())
            LO6RS_FAIL(ctx, CError("expired structural tree write scope"));
        const auto status = writeFields(operation, record, scope.options(), ctx);
        if (status.encounteredError())
            return CResult<std::string>::propagateFailure(status);
        return std::move(buffer).str();
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    Record readPrefix(std::istream& in, const CContext& c = {}) const {
        return stream_detail::legacy_record_value(tryReadPrefix(in, c));
    }
    /// @exceptionsonly
    Record decode(std::string_view data, const CContext& c = {}) const {
        return stream_detail::legacy_record_value(tryDecode(data, c));
    }
    /// @exceptionsonly
    std::string encode(const Record& record, const CContext& c = {}) const {
        return stream_detail::legacy_record_value(tryEncode(record, c));
    }
    /// Inherit presentation indentation without sharing mutable stream state.
    /// @exceptionsonly
    std::string encodeTextIndented(const Record& record, const CContext& c, long text_depth) const {
        return stream_detail::legacy_record_value(tryEncodeTextIndented(record, c, text_depth));
    }
#endif
};
} // namespace lo6rs::serialization
