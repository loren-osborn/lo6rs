#pragma once
namespace lo6rs::serialization {
struct CCustomTreeBody : CText {
    static constexpr std::string_view ID = "custom-tree-body", LABEL = "Custom tree body";
    static void treeBodyWrite(std::ostream&, const CObject&, const CContext&,
                                const std::function<void()>& next) {
        next();
    }
    static void treeBodyRead(std::istream&, CObject&, const CContext&,
                               const std::function<void()>& next) {
        next();
    }
};
using ConfiguredFormats = std::tuple<CText, CBinary, CWire, CLegacyText, CCustomTreeBody>;
} // namespace lo6rs::serialization
