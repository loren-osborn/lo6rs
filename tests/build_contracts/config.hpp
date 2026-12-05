#pragma once
namespace lo6rs::serialization {
struct Additional : CText {
    static constexpr std::string_view id = "extra", label = "Extra Text";
};
using ConfiguredFormats = std::tuple<CText, CBinary, CWire, Additional>;
} // namespace lo6rs::serialization
