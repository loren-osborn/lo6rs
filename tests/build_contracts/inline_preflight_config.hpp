#pragma once
namespace lo6rs::serialization {
// A synthetic inline grammar used to check the graph engine's record boundary.
struct CInlinePreflight : CText {
    static constexpr std::string_view ID = "inline-preflight", LABEL = "Inline preflight";
    static const CInlineGraphFraming& inlineGraphCodec();
};
using ConfiguredFormats = std::tuple<CText, CBinary, CWire, CInlinePreflight>;
} // namespace lo6rs::serialization
