#pragma once
namespace lo6rs::serialization {
// Illustrative independent tree asset format used by ALife's self-test.
// Existing file extensions and default save formats remain unchanged.
struct AssetHeaderBinary : CBinary {
    static constexpr std::string_view id = "alife-asset-header";
    static constexpr std::string_view label = "ALife asset header binary";
    static void tree_parameters_write(std::ostream&, const CObject&, const CContext&);
    static std::unique_ptr<CObject> tree_construct_read(std::istream&, const CClassInfo&,
                                                        const CContext&);
    static void tree_embedded_parameters_read(std::istream&, CObject&, const CContext&);
    static void tree_body_write(std::ostream&, const CObject&, const CContext&,
                                const std::function<void()>&);
    static void tree_body_read(std::istream&, CObject&, const CContext&,
                               const std::function<void()>&);
};
using ConfiguredFormats = std::tuple<CText, CBinary, CWire, AssetHeaderBinary, CLegacyText>;
} // namespace lo6rs::serialization
