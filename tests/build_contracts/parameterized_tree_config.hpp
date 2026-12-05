#pragma once
namespace lo6rs::serialization {
struct ParameterizedTree : CBinary {
    static constexpr std::string_view id = "parameterized-tree";
    static constexpr std::string_view label = "Parameterized tree";
    static void tree_parameters_write(std::ostream&, const CObject&, const CContext&);
    static std::unique_ptr<CObject> tree_construct_read(std::istream&, const CClassInfo&,
                                                        const CContext&);
    static void tree_embedded_parameters_read(std::istream&, CObject&, const CContext&);
};
struct SpecializedTree : ParameterizedTree {
    static constexpr std::string_view id = "specialized-tree";
    static constexpr std::string_view label = "Specialized tree";
    static void tree_body_write(std::ostream&, const CObject&, const CContext&,
                                const std::function<void()>&);
    static void tree_body_read(std::istream&, CObject&, const CContext&,
                               const std::function<void()>&);
};
using ConfiguredFormats = std::tuple<CText, CBinary, CWire, ParameterizedTree, SpecializedTree>;
} // namespace lo6rs::serialization
