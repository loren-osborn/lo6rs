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
    static void graph_envelope_write(std::ostream&, std::span<const InlineGraphRecord>, const Context&);
    static memory::Vector<InlineGraphRecord> graph_envelope_read(std::istream&, const Context&);
};
using ConfiguredFormats = std::tuple<Text, Binary, Wire, SectionedGraph>;
} // namespace lo6rs::serialization
