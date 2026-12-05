#pragma once
namespace lo6rs::serialization {
// Independent synthetic binary envelope: bodies precede a reverse-order class
// and identity table; one-byte physical reference slots map to logical names.
struct SectionedGraph : Binary {
    static constexpr std::string_view id = "sectioned-graph";
    static constexpr std::string_view label = "Sectioned graph";
    static std::string graph_allocate_identity(const CObject&, std::size_t, const Context&);
    static void graph_reference_write(std::ostream&, std::string_view, const Context&);
    static std::string graph_reference_read(std::istream&, const Context&);
    static void graph_envelope_write(std::ostream&, std::span<const CInlineGraphRecord>,
                                     const Context&);
    static memory::Vector<CInlineGraphRecord> graph_envelope_read(std::istream&, const Context&);
};
struct ParameterizedGraph : SectionedGraph {
    static constexpr std::string_view id = "parameterized-graph";
    static constexpr std::string_view label = "Parameterized graph";
    static void graph_parameters_write(std::ostream&, const CObject&, const Context&);
    static std::unique_ptr<CObject> graph_construct_read(std::istream&, const CClassInfo&,
                                                         const Context&);
    static void graph_body_write(std::ostream&, const CObject&, const Context&,
                                 const std::function<void()>&);
    static void graph_body_read(std::istream&, CObject&, const Context&,
                                const std::function<void()>&);
    static void field_payload_write(std::ostream&, const Context&, const std::function<void()>&);
    static void field_payload_read(std::istream&, const Context&, const std::function<void()>&);
};
struct DictionaryGraph : Binary {
    static constexpr std::string_view id = "dictionary-graph";
    static constexpr std::string_view label = "Dictionary graph";
    static void resource_name_write(std::ostream&, const CListBase&, std::string_view,
                                    const Context&);
    static std::string resource_name_read(std::istream&, const CListBase&, const Context&);
    static void graph_envelope_write(std::ostream&, std::span<const CInlineGraphRecord>,
                                     const Context&);
    static memory::Vector<CInlineGraphRecord> graph_envelope_read(std::istream&, const Context&);
};
using ConfiguredFormats =
    std::tuple<Text, Binary, Wire, SectionedGraph, ParameterizedGraph, DictionaryGraph>;
} // namespace lo6rs::serialization
