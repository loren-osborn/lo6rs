#pragma once
namespace lo6rs::serialization {
struct CustomTreeBody : Text {
    static constexpr std::string_view id = "custom-tree-body", label = "Custom tree body";
    static void tree_body_write(std::ostream&, const CObject&, const Context&,
                                const std::function<void()>& next) {
        next();
    }
    static void tree_body_read(std::istream&, CObject&, const Context&,
                               const std::function<void()>& next) {
        next();
    }
};
using ConfiguredFormats = std::tuple<Text, Binary, Wire, CLegacyText, CustomTreeBody>;
} // namespace lo6rs::serialization
