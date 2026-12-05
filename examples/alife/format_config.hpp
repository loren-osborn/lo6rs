#pragma once
namespace lo6rs::serialization {
// Illustrative independent tree asset format used by ALife's self-test.
// Existing file extensions and default save formats remain unchanged.
struct CAssetHeaderBinary : CBinary {
    static constexpr std::string_view ID = "alife-asset-header";
    static constexpr std::string_view LABEL = "ALife asset header binary";
    static void treeParametersWrite(std::ostream&, const CObject&, const CContext&);
    static std::unique_ptr<CObject> treeConstructRead(std::istream&, const CClassInfo&,
                                                        const CContext&);
    static void treeEmbeddedParametersRead(std::istream&, CObject&, const CContext&);
    static void treeBodyWrite(std::ostream&, const CObject&, const CContext&,
                                const std::function<void()>&);
    static void treeBodyRead(std::istream&, CObject&, const CContext&,
                               const std::function<void()>&);
};
using ConfiguredFormats = std::tuple<CText, CBinary, CWire, CAssetHeaderBinary, CLegacyText>;
} // namespace lo6rs::serialization
