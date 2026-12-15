/** @file
 * @brief Default count-free Text grammar and configurable lexical helpers.
 */
#pragma once
#include <lo6rs/formats/identity.hpp>
#include <lo6rs/formats/legacy_text.hpp>
#include <lo6rs/formats/text_layout.hpp>

namespace lo6rs::serialization {
// Merge-friendly default text grammar. Count-free sequences
// are an independent capability; consumers can provide their own framing.
struct CText : CLegacyText {
    static constexpr std::string_view ID = "text", LABEL = "Readable Text";
    static constexpr bool NAMED_ENUMERATIONS = true;
    static constexpr bool GENERIC_REFERENCE_SCAN = true;
    static int depthSlot() { return detail::text_depth_slot(); }
    static int emptySlot() { return detail::text_empty_slot(); }
    static void line(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(detail::text_line_impl(s, "    ", s.iword(depthSlot()), context));
    }
    static void beginWrite(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(detail::CNativeTextFields<false>::beginWrite(s, CContext{}, context));
    }
    static void endWrite(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(detail::CNativeTextFields<false>::endWrite(s, CContext{}, context));
    }
    static void fieldWrite(std::ostream& s, std::string_view n) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(detail::CNativeTextFields<false>::fieldWrite(s, n, CContext{}, context));
    }
    static void fieldEndWrite(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(detail::CNativeTextFields<false>::fieldEndWrite(s, CContext{}, context));
    }
    static void writePreservedHeader(std::ostream& s, std::string_view key, std::string_view spelling, const CContext& c) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(detail::CNativeTextFields<false>::writeHeader(s, key, spelling, c, context));
    }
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
                (void)detail::legacy_result_value(Grammar::layoutField(s, key, prefix, spelling, c, context));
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
    static void sequenceBeginWrite(std::ostream& s, std::size_t n) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(detail::CNativeTextSequence<false>::instance().beginWriteImpl(s, n, CContext{}, context));
    }
    static void sequenceItemBeginWrite(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(detail::CNativeTextSequence<false>::instance().itemBeginWriteImpl(s, CContext{}, 0, context));
    }
    static void sequenceItemWrite(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(detail::CNativeTextSequence<false>::instance().itemEndWriteImpl(s, CContext{}, context));
    }
    static void sequenceEndWrite(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(detail::CNativeTextSequence<false>::instance().endWriteImpl(s, CContext{}, context));
    }
    // The count is unused whenever sequence_has_item is present.
    static std::size_t sequenceBeginRead(std::istream& s) {
        CCallStackDebugContext context;
        return detail::legacy_result_value(detail::CNativeTextSequence<false>::instance().beginReadImpl(s, CContext{}, context)).value_or(0);
    }
    static bool sequenceHasItem(std::istream& s) {
        CCallStackDebugContext context;
        return detail::legacy_result_value(detail::CNativeTextSequence<false>::instance().hasItemImpl(s, CContext{}, context));
    }
    static void treeClassWrite(std::ostream& s, std::string_view name, const CContext& c) {
        if (name.size() > c.limits().m_maxString)
            throw CLegacyException("tree class name limit exceeded");
        stringWrite(s, name);
        if (!name.empty())
            detail::put(s, ' ');
    }
    static std::string treeClassRead(std::istream& s, const CContext& c) {
        return stringRead(s, c.limits().m_maxString);
    }
    static void treeFinishWrite(std::ostream& s) {
        detail::put(s, '\n');
    }
    static void treeSectionSeparatorRead(std::istream& s) {
        s >> std::ws;
    }
    static const CInlineGraphFraming& inlineGraphCodec();
    static void writeGeneric(std::ostream&, const CGenericValue&, const CContext&);
};
namespace detail {
inline void text_line(std::ostream& s, const CContext& c) {
    CCallStackDebugContext context;
    (void)legacy_result_value(text_line_impl(s, text_syntax(c).m_indentation,
                                            s.iword(text_depth_slot()), context));
}
inline void text_object_begin(std::ostream& s, const CContext& c) {
    CCallStackDebugContext context;
    (void)legacy_result_value(CNativeTextFields<false>::beginWrite(s, c, context));
}
inline void text_object_end(std::ostream& s, const CContext& c) {
    CCallStackDebugContext context;
    (void)legacy_result_value(CNativeTextFields<false>::endWrite(s, c, context));
}
inline void text_object_field(std::ostream& s, std::string_view name, const CContext& c) {
    CCallStackDebugContext context;
    (void)legacy_result_value(CNativeTextFields<false>::fieldWrite(s, name, c, context));
}
inline std::optional<CFieldHeader> text_object_header(std::istream& in, const CContext& c) {
    CCallStackDebugContext context;
    return legacy_result_value(CNativeTextFields<false>::nextHeader(in, c, context));
}
} // namespace detail
} // namespace lo6rs::serialization

#include <lo6rs/detail/merge_text_graph.hpp>
