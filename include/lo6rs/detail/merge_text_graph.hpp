#pragma once
#include <lo6rs/config.hpp>
#if LO6RS_HAS_EXCEPTIONS
#include <lo6rs/formats/text_graph_scan.hpp>
// Included by formats/text.hpp after Text's framing contract is declared.
namespace lo6rs::serialization {
inline const CInlineGraphFraming& CText::inlineGraphCodec() {
    static const CInlineGraphFraming codec{
        &detail::merge_reference_write, &detail::merge_reference_read,
        [](std::ostream& out) { detail::put(out, ' '); },
        [](std::istream& in, const CContext& c) {
            CCallStackDebugContext ctx;
            return detail::legacy_result_value(
                detail::CMergeGraphScanner(in, c, true).documentImpl(ctx));
        }};
    return codec;
}
inline void CText::writeGeneric(std::ostream& out, const CGenericValue& value, const CContext& c) {
    CCallStackDebugContext ctx;
    (void)detail::legacy_result_value(writeGenericImpl(out, value, c, ctx));
}
} // namespace lo6rs::serialization
#endif // LO6RS_HAS_EXCEPTIONS
