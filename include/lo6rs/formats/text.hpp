/** @file
 * @brief Default count-free Text grammar and configurable lexical helpers.
 */
#pragma once
#include <lo6rs/formats/identity.hpp>
#include <lo6rs/formats/legacy_text.hpp>
#include <lo6rs/formats/text_layout.hpp>
#include <lo6rs/formats/text_graph_scan.hpp>

namespace lo6rs::serialization {
// Merge-friendly default text grammar. Count-free sequences
// are an independent capability; consumers can provide their own framing.
struct CText : CLegacyText {
    static constexpr std::string_view ID = "text", LABEL = "Readable Text";
    static constexpr bool NAMED_ENUMERATIONS = true;
    static constexpr bool GENERIC_REFERENCE_SCAN = true;
    static int depthSlot() {
        return detail::text_depth_slot();
    }
    static int emptySlot() {
        return detail::text_empty_slot();
    }
    static CResult<std::monostate> treeClassWriteImpl(std::ostream& out, std::string_view name,
                                                      const CContext& c,
                                                      CCallStackDebugContext& ctx) {
        if (name.size() > c.limits().m_maxString)
            LO6RS_FAIL(ctx, CError("tree class name limit exceeded"));
        auto status = detail::write_quoted_string_impl(out, name, ctx);
        if (status.encounteredError() || name.empty())
            return status;
        return detail::write_byte_impl(out, ' ', ctx);
    }
    static CResult<std::string> treeClassReadImpl(std::istream& in, const CContext& c,
                                                  CCallStackDebugContext& ctx) {
        return detail::read_quoted_string_impl(in, c.limits().m_maxString, std::string{}, ctx);
    }
    static CResult<std::monostate> treeFinishWriteImpl(std::ostream& out, const CContext&,
                                                       CCallStackDebugContext& ctx) {
        return detail::write_byte_impl(out, '\n', ctx);
    }
    static CResult<std::monostate> treeSectionSeparatorReadImpl(std::istream& in, const CContext&,
                                                                CCallStackDebugContext& ctx) {
        if (!detail::input_configuration_supported(in) || in.fail() ||
            (!in.eof() && !detail::skip_text_whitespace(in)))
            LO6RS_FAIL(ctx, detail::byte_read_error(in));
        return std::monostate{};
    }
    static CResult<std::monostate> writeGenericImpl(std::ostream& out, const CGenericValue& value,
                                                    const CContext& c,
                                                    CCallStackDebugContext& ctx) {
        if (!detail::context_execution(c).m_writeOpaqueGraphReference)
            return CLegacyText::writeGenericImpl(out, value, c, ctx);
        // Validate before replaying any reserved class/address pairs.
        std::ostringstream checked;
        auto status = CLegacyText::writeGenericImpl(checked, value, c, ctx);
        if (status.encounteredError())
            return status;
        std::istringstream in(checked.str());
        return detail::CMergeGraphScanner(in, c, false).opaqueImpl(out, ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    static void line(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::text_line_impl(s, "    ", s.iword(depthSlot()), context));
    }
    /// @exceptionsonly
    static void beginWrite(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextFields<false>::beginWrite(s, CContext{}, context));
    }
    /// @exceptionsonly
    static void endWrite(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextFields<false>::endWrite(s, CContext{}, context));
    }
    /// @exceptionsonly
    static void fieldWrite(std::ostream& s, std::string_view n) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextFields<false>::fieldWrite(s, n, CContext{}, context));
    }
    /// @exceptionsonly
    static void fieldEndWrite(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextFields<false>::fieldEndWrite(s, CContext{}, context));
    }
    /// @exceptionsonly
    static void writePreservedHeader(std::ostream& s, std::string_view key,
                                     std::string_view spelling, const CContext& c) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextFields<false>::writeHeader(s, key, spelling, c, context));
    }
    /// @exceptionsonly
    static const CNamedFieldLayoutCodec& layoutCodec() {
        using Grammar = detail::CNativeTextFields<false>;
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
            },
            &fieldWrite};
        return codec;
    }
    /// @exceptionsonly
    static void sequenceBeginWrite(std::ostream& s, std::size_t n) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextSequence<false>::instance().beginWriteImpl(s, n, CContext{},
                                                                          context));
    }
    /// @exceptionsonly
    static void sequenceItemBeginWrite(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextSequence<false>::instance().itemBeginWriteImpl(s, CContext{}, 0,
                                                                              context));
    }
    /// @exceptionsonly
    static void sequenceItemWrite(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextSequence<false>::instance().itemEndWriteImpl(s, CContext{},
                                                                            context));
    }
    /// @exceptionsonly
    static void sequenceEndWrite(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(
            detail::CNativeTextSequence<false>::instance().endWriteImpl(s, CContext{}, context));
    }
    // The count is unused whenever sequence_has_item is present.
    /// @exceptionsonly
    static std::size_t sequenceBeginRead(std::istream& s) {
        CCallStackDebugContext context;
        return detail::legacy_result_value(
                   detail::CNativeTextSequence<false>::instance().beginReadImpl(s, CContext{},
                                                                                context))
            .value_or(0);
    }
    /// @exceptionsonly
    static bool sequenceHasItem(std::istream& s) {
        CCallStackDebugContext context;
        return detail::legacy_result_value(
            detail::CNativeTextSequence<false>::instance().hasItemImpl(s, CContext{}, context));
    }
    /// @exceptionsonly
    static void treeClassWrite(std::ostream& s, std::string_view name, const CContext& c) {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(treeClassWriteImpl(s, name, c, ctx));
    }
    /// @exceptionsonly
    static std::string treeClassRead(std::istream& s, const CContext& c) {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(treeClassReadImpl(s, c, ctx));
    }
    /// @exceptionsonly
    static void treeFinishWrite(std::ostream& s) {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(treeFinishWriteImpl(s, CContext{}, ctx));
    }
    /// @exceptionsonly
    static void treeSectionSeparatorRead(std::istream& s) {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(treeSectionSeparatorReadImpl(s, CContext{}, ctx));
    }
    /// @exceptionsonly
    static const CInlineGraphFraming& inlineGraphCodec();
    /// @exceptionsonly
    static void writeGeneric(std::ostream&, const CGenericValue&, const CContext&);
#endif
};
#if LO6RS_HAS_EXCEPTIONS
namespace detail {
/// @exceptionsonly
inline void text_line(std::ostream& s, const CContext& c) {
    CCallStackDebugContext context;
    (void)legacy_result_value(
        text_line_impl(s, text_syntax(c).m_indentation, s.iword(text_depth_slot()), context));
}
/// @exceptionsonly
inline void text_object_begin(std::ostream& s, const CContext& c) {
    CCallStackDebugContext context;
    (void)legacy_result_value(CNativeTextFields<false>::beginWrite(s, c, context));
}
/// @exceptionsonly
inline void text_object_end(std::ostream& s, const CContext& c) {
    CCallStackDebugContext context;
    (void)legacy_result_value(CNativeTextFields<false>::endWrite(s, c, context));
}
/// @exceptionsonly
inline void text_object_field(std::ostream& s, std::string_view name, const CContext& c) {
    CCallStackDebugContext context;
    (void)legacy_result_value(CNativeTextFields<false>::fieldWrite(s, name, c, context));
}
/// @exceptionsonly
inline std::optional<CFieldHeader> text_object_header(std::istream& in, const CContext& c) {
    CCallStackDebugContext context;
    return legacy_result_value(CNativeTextFields<false>::nextHeader(in, c, context));
}
} // namespace detail
#endif
} // namespace lo6rs::serialization

#if LO6RS_HAS_EXCEPTIONS
#include <lo6rs/detail/merge_text_graph.hpp>
#endif
