#pragma once
namespace lo6rs::serialization {
struct Additional : Text {
    static constexpr std::string_view id = "extra", label = "Extra Text";
};
using ConfiguredFormats = std::tuple<Text, Binary, Wire, Additional>;
} // namespace lo6rs::serialization
