#pragma once
namespace lo6rs::serialization {
struct ParameterizedTree : Binary {
    static constexpr std::string_view id = "parameterized-tree";
    static constexpr std::string_view label = "Parameterized tree";
    static void tree_parameters_write(std::ostream&, const CObject&, const Context&);
    static std::unique_ptr<CObject> tree_construct_read(std::istream&, const CClassInfo&, const Context&);
    static void tree_embedded_parameters_read(std::istream&, CObject&, const Context&);
};
using ConfiguredFormats = std::tuple<Text, Binary, Wire, ParameterizedTree>;
}
