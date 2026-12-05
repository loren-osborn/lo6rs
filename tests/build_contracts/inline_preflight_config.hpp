#pragma once
namespace lo6rs::serialization {
// A synthetic inline grammar used to check the graph engine's record boundary.
struct InlinePreflight : CText {
    static constexpr std::string_view ID = "inline-preflight", LABEL = "Inline preflight";
    static const CInlineGraphFraming& inlineGraphCodec();
};
using ConfiguredFormats = std::tuple<CText, CBinary, CWire, InlinePreflight>;
} // namespace lo6rs::serialization
