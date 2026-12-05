#pragma once
namespace lo6rs::serialization {
// Independent synthetic binary envelope: bodies precede a reverse-order class
// and identity table; one-byte physical reference slots map to logical names.
struct CSectionedGraph : CBinary {
    static constexpr std::string_view ID = "sectioned-graph";
    static constexpr std::string_view LABEL = "Sectioned graph";
    static std::string graphAllocateIdentity(const CObject&, std::size_t, const CContext&);
    static void graphReferenceWrite(std::ostream&, std::string_view, const CContext&);
    static std::string graphReferenceRead(std::istream&, const CContext&);
    static void graphEnvelopeWrite(std::ostream&, std::span<const CInlineGraphRecord>,
                                     const CContext&);
    static memory::Vector<CInlineGraphRecord> graphEnvelopeRead(std::istream&, const CContext&);
};
struct CParameterizedGraph : CSectionedGraph {
    static constexpr std::string_view ID = "parameterized-graph";
    static constexpr std::string_view LABEL = "Parameterized graph";
    static void graphParametersWrite(std::ostream&, const CObject&, const CContext&);
    static std::unique_ptr<CObject> graphConstructRead(std::istream&, const CClassInfo&,
                                                         const CContext&);
    static void graphBodyWrite(std::ostream&, const CObject&, const CContext&,
                                 const std::function<void()>&);
    static void graphBodyRead(std::istream&, CObject&, const CContext&,
                                const std::function<void()>&);
    static void fieldPayloadWrite(std::ostream&, const CContext&, const std::function<void()>&);
    static void fieldPayloadRead(std::istream&, const CContext&, const std::function<void()>&);
};
struct CDictionaryGraph : CBinary {
    static constexpr std::string_view ID = "dictionary-graph";
    static constexpr std::string_view LABEL = "Dictionary graph";
    static void resourceNameWrite(std::ostream&, const CListBase&, std::string_view,
                                    const CContext&);
    static std::string resourceNameRead(std::istream&, const CListBase&, const CContext&);
    static void graphEnvelopeWrite(std::ostream&, std::span<const CInlineGraphRecord>,
                                     const CContext&);
    static memory::Vector<CInlineGraphRecord> graphEnvelopeRead(std::istream&, const CContext&);
};
using ConfiguredFormats =
    std::tuple<CText, CBinary, CWire, CSectionedGraph, CParameterizedGraph, CDictionaryGraph>;
} // namespace lo6rs::serialization
