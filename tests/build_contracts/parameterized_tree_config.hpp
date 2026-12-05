#pragma once
namespace lo6rs::serialization {
struct CParameterizedTree : CBinary {
    static constexpr std::string_view ID = "parameterized-tree";
    static constexpr std::string_view LABEL = "Parameterized tree";
    static void treeParametersWrite(std::ostream&, const CObject&, const CContext&);
    static std::unique_ptr<CObject> treeConstructRead(std::istream&, const CClassInfo&,
                                                        const CContext&);
    static void treeEmbeddedParametersRead(std::istream&, CObject&, const CContext&);
};
struct CSpecializedTree : CParameterizedTree {
    static constexpr std::string_view ID = "specialized-tree";
    static constexpr std::string_view LABEL = "Specialized tree";
    static void treeBodyWrite(std::ostream&, const CObject&, const CContext&,
                                const std::function<void()>&);
    static void treeBodyRead(std::istream&, CObject&, const CContext&,
                               const std::function<void()>&);
};
using ConfiguredFormats = std::tuple<CText, CBinary, CWire, CParameterizedTree, CSpecializedTree>;
} // namespace lo6rs::serialization
