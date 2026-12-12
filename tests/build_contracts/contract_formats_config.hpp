#pragma once
namespace lo6rs::serialization {
struct CAdditional : CText {
    static constexpr std::string_view ID = "extra", LABEL = "Extra Text";
};
using ConfiguredFormats = std::tuple<CText, CBinary, CWire, CAdditional>;
} // namespace lo6rs::serialization
