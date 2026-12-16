/** @file
 * @brief Legacy counted Text grammar, preserved field spelling and scalar encoding.
 */
#pragma once
#include <lo6rs/formats/text_fields.hpp>
#include <lo6rs/formats/text_sequence.hpp>
#include <locale>

namespace lo6rs::serialization {
// Explicit old counted grammar for consumers that need to import legacy data.
struct CLegacyText {
    static constexpr std::string_view ID = "legacy-text", LABEL = "Legacy counted text";
    static constexpr bool HUMAN_READABLE = true;
    // Generic values can be read at both named-field and sequence-item boundaries.
    static constexpr bool GENERIC_REFERENCE_SCAN = true;
    static CResult<CGenericValue> readGenericImpl(std::istream& in, const CContext& c,
                                                  CCallStackDebugContext& ctx) {
        return detail::CGenericParser(in, c).parseImpl(ctx);
    }
    static CResult<std::monostate> writeGenericImpl(std::ostream& out, const CGenericValue& value,
                                                    const CContext& c,
                                                    CCallStackDebugContext& ctx) {
        using Status = CResult<std::monostate>;
        CCallStackDebugContext::CFrame frame(ctx, {"write opaque Text value"});
        auto text = value.render();
        if (text.size() > c.limits().m_maxString)
            LO6RS_FAIL(ctx, CError("opaque value byte limit exceeded"));
        std::istringstream check(text + ";");
        auto parsed = readGenericImpl(check, c, ctx);
        if (parsed.encounteredError())
            return Status::propagateFailure(parsed);
        auto end = detail::CNativeTextFields<true>::fieldEndRead(check, CContext{}, ctx);
        if (end.encounteredError())
            return end;
        if (check.rdbuf()->sgetc() != EOF)
            LO6RS_FAIL(ctx, CError("invalid opaque value"));
        return detail::write_bytes_impl(out, text, ctx);
    }
    static CResult<bool> completeGenericValueImpl(std::istream& in, CCallStackDebugContext& ctx) {
        if (!detail::input_configuration_supported(in))
            LO6RS_FAIL(ctx, detail::byte_read_error(in));
        if (in.fail())
            return false;
        if (!in.eof() && !detail::skip_text_whitespace(in))
            return false;
        return !in.bad() && in.rdbuf()->sgetc() == EOF;
    }
#if LO6RS_HAS_EXCEPTIONS
    // Temporary exception-only static facade. Native field/sequence tables and
    // native payload operations remain available without compiler exceptions.
    /// @exceptionsonly
    static void beginWrite(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextFields<true>::beginWrite(s, CContext{}, context));
    }
    /// @exceptionsonly
    static void endWrite(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextFields<true>::endWrite(s, CContext{}, context));
    }
    /// @exceptionsonly
    static void fieldWrite(std::ostream& s, std::string_view n) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextFields<true>::fieldWrite(s, n, CContext{}, context));
    }
    /// @exceptionsonly
    static void fieldEndWrite(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextFields<true>::fieldEndWrite(s, CContext{}, context));
    }
    /// @exceptionsonly
    static void beginRead(std::istream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextFields<true>::beginRead(s, CContext{}, context));
    }
    /// @exceptionsonly
    static void endRead(std::istream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextFields<true>::endRead(s, CContext{}, context));
    }
    /// @exceptionsonly
    static void fieldRead(std::istream& s, std::string_view n) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextFields<true>::fieldRead(s, n, CContext{}, context));
    }
    /// @exceptionsonly
    static void fieldEndRead(std::istream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextFields<true>::fieldEndRead(s, CContext{}, context));
    }
    /// @exceptionsonly
    static std::optional<std::string> nextField(std::istream& s, const CContext& c) {
        CCallStackDebugContext context;
        return detail::legacy_result_value(
            detail::CNativeTextFields<true>::nextField(s, c, context));
    }
    /// @exceptionsonly
    static std::optional<CFieldHeader> nextFieldHeader(std::istream& s, const CContext& c) {
        CCallStackDebugContext context;
        return detail::legacy_result_value(
            detail::CNativeTextFields<true>::nextHeader(s, c, context));
    }
    /// @exceptionsonly
    static void validatePreservedHeader(std::string_view key, std::string_view spelling,
                                        const CContext& c) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextFields<true>::validateHeader(key, spelling, c, context));
    }
    /// @exceptionsonly
    static void writePreservedHeader(std::ostream& s, std::string_view key,
                                     std::string_view spelling, const CContext& c) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextFields<true>::writeHeader(s, key, spelling, c, context));
    }
    /// @exceptionsonly
    static std::string readLayoutSpace(std::istream& s, std::size_t budget) {
        CCallStackDebugContext context;
        return detail::legacy_result_value(
            detail::CNativeTextFields<true>::readSpace(s, budget, context));
    }
    /// @exceptionsonly
    static void writeLayoutSpace(std::ostream& s, std::string_view space, const CContext& c) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextFields<true>::writeSpace(s, space, c, context));
    }
    /// @exceptionsonly
    static const CNamedFieldLayoutCodec& layoutCodec() {
        using Grammar = detail::CNativeTextFields<true>;
        static const CNamedFieldLayoutCodec codec{
            &readLayoutSpace,
            [](std::ostream& s) {
                CCallStackDebugContext context;
                (void)detail::legacy_result_value(Grammar::layoutBegin(s, context));
            },
            [](std::ostream& s, std::string_view key, std::string_view prefix,
               std::string_view spelling, const CContext& c) {
                CCallStackDebugContext context;
                (void)detail::legacy_result_value(
                    Grammar::layoutField(s, key, prefix, spelling, c, context));
            },
            [](std::ostream& s) {
                CCallStackDebugContext context;
                (void)detail::legacy_result_value(Grammar::layoutFieldEnd(s, context));
            },
            [](std::ostream& s, std::string_view closing, const CContext& c) {
                CCallStackDebugContext context;
                (void)detail::legacy_result_value(Grammar::layoutEnd(s, closing, c, context));
            }};
        return codec;
    }
    /// @exceptionsonly
    static CGenericValue readGeneric(std::istream& s, const CContext& c) {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(readGenericImpl(s, c, ctx));
    }
    /// @exceptionsonly
    static bool completeGenericValue(std::istream& s) {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(completeGenericValueImpl(s, ctx));
    }
    /// @exceptionsonly
    static void writeGeneric(std::ostream& s, const CGenericValue& value, const CContext& c) {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(writeGenericImpl(s, value, c, ctx));
    }
    /// @exceptionsonly
    template <class T> static void scalarWrite(std::ostream& s, T v) {
        if constexpr (std::same_as<T, bool>)
            detail::legacy_result_value(tryWriteTextBoolean(s, v));
        else
            detail::number_write(s, v);
    }
    /// @exceptionsonly
    template <class T> static T scalarRead(std::istream& s) {
        if constexpr (std::same_as<T, bool>)
            return detail::legacy_result_value(tryReadTextBoolean(s));
        else
            return detail::number_read<T>(s);
    }
    /// @exceptionsonly
    static void stringWrite(std::ostream& s, std::string_view v) {
        detail::quoted_write(s, v);
    }
    /// @exceptionsonly
    template <class S> static S stringReadInto(std::istream& s, std::size_t max, S v) {
        return detail::quoted_read_into(s, max, std::move(v));
    }
    /// @exceptionsonly
    static std::string stringRead(std::istream& s, std::size_t max) {
        return stringReadInto(s, max, std::string{});
    }
    /// @exceptionsonly
    static void sequenceBeginWrite(std::ostream& s, std::size_t n) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextSequence<true>::instance().beginWriteImpl(s, n, CContext{},
                                                                         context));
    }
    /// @exceptionsonly
    static void sequenceItemWrite(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextSequence<true>::instance().itemEndWriteImpl(s, CContext{}, context));
    }
    /// @exceptionsonly
    static void sequenceEndWrite(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextSequence<true>::instance().endWriteImpl(s, CContext{}, context));
    }
    /// @exceptionsonly
    static std::size_t sequenceBeginRead(std::istream& s) {
        CCallStackDebugContext context;
        return detail::legacy_result_value(
                   detail::CNativeTextSequence<true>::instance().beginReadImpl(s, CContext{},
                                                                               context))
            .value_or(0);
    }
    /// @exceptionsonly
    static void sequenceItemRead(std::istream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextSequence<true>::instance().itemEndReadImpl(s, CContext{}, context));
    }
    /// @exceptionsonly
    static void sequenceEndRead(std::istream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextSequence<true>::instance().endReadImpl(s, CContext{}, context));
    }
#endif
};
} // namespace lo6rs::serialization
