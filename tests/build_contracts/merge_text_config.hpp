#pragma once
namespace lo6rs::serialization {
struct CustomTreeBody : CText {
    static constexpr std::string_view id = "custom-tree-body", label = "Custom tree body";
    static void tree_body_write(std::ostream&, const CObject&, const CContext&,
                                const std::function<void()>& next) {
        next();
    }
    static void tree_body_read(std::istream&, CObject&, const CContext&,
                               const std::function<void()>& next) {
        next();
    }
};
using ConfiguredFormats = std::tuple<CText, CBinary, CWire, CLegacyText, CustomTreeBody>;
} // namespace lo6rs::serialization
