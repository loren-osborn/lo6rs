#pragma once
namespace lo6rs::serialization {
// Synthetic historical-style layout: every non-null definition carries an
// explicit ordinal, despite the topology being a tree. Not a Velocity codec.
// The header hook owns the physical policy; Context copies share its counter.
struct CIdentifiedTree : CBinary {
    static constexpr std::string_view ID = "identified-tree", LABEL = "Identified tree";
    using Counter = std::shared_ptr<std::uint32_t>;
    static std::uint32_t next(const CContext& c) {
        const auto* state_ptr = lo6rs::memory::any_cast<Counter>(&c.m_formatState);
        if (!state_ptr || !*state_ptr || **state_ptr == UINT32_MAX)
            throw CError("missing or exhausted tree identity counter");
        return ++**state_ptr;
    }
    static void treeClassContextWrite(std::ostream& s, std::string_view name, const CClassInfo*,
                                         const CContext& c) {
        CBinary::stringWrite(s, name);
        if (!name.empty())
            CBinary::scalarWrite(s, next(c));
    }
    static std::string treeClassContextRead(std::istream& s, const CClassInfo*,
                                               const CContext& c) {
        auto name = CBinary::stringRead(s, c.m_maxString);
        if (!name.empty() && CBinary::scalarRead<std::uint32_t>(s) != next(c))
            throw CError("noncanonical tree definition identity");
        return name;
    }
};
using ConfiguredFormats = std::tuple<CText, CBinary, CWire, CIdentifiedTree>;
} // namespace lo6rs::serialization
