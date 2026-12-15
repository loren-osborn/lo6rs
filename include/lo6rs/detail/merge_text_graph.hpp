#pragma once
#include <lo6rs/formats/text_graph_scan.hpp>
// Included by formats/text.hpp after Text's framing contract is declared.
namespace lo6rs::serialization {
inline const CInlineGraphFraming& CText::inlineGraphCodec() {
    static const CInlineGraphFraming codec{
        &detail::merge_reference_write, &detail::merge_reference_read,
        [](std::ostream& out) { detail::put(out, ' '); },
        [](std::istream& in, const CContext& c) {
            CCallStackDebugContext ctx;
            return detail::legacy_result_value(detail::CMergeGraphScanner(in, c, true).documentImpl(ctx));
        }};
    return codec;
}
inline void CText::writeGeneric(std::ostream& out, const CGenericValue& value, const CContext& c) {
    if (!detail::context_execution(c).m_writeOpaqueGraphReference) {
        CLegacyText::writeGeneric(out, value, c);
        return;
    }
    // Retain existing generic-value validation, then expand only reserved
    // class/address pairs through the graph's identity-aware writer.
    std::ostringstream checked;
    CLegacyText::writeGeneric(checked, value, c);
    std::istringstream in(checked.str());
    CCallStackDebugContext ctx;
    (void)detail::legacy_result_value(detail::CMergeGraphScanner(in, c, false).opaqueImpl(out, ctx));
}
} // namespace lo6rs::serialization
