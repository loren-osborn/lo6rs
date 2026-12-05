#pragma once
namespace lo6rs::serialization {
// A synthetic inline grammar used to check the graph engine's record boundary.
struct InlinePreflight : CText {
    static constexpr std::string_view id = "inline-preflight", label = "Inline preflight";
    static const CInlineGraphFraming& inline_graph_codec();
};
using ConfiguredFormats = std::tuple<CText, CBinary, CWire, InlinePreflight>;
} // namespace lo6rs::serialization
