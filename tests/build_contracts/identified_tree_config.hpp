#pragma once
namespace lo6rs::serialization {
// Synthetic historical-style layout: every non-null definition carries an
// explicit ordinal, despite the topology being a tree. Not a Velocity codec.
// The header hook owns the physical policy; Context copies share its counter.
struct IdentifiedTree : CBinary {
    static constexpr std::string_view id = "identified-tree", label = "Identified tree";
    using Counter = std::shared_ptr<std::uint32_t>;
    static std::uint32_t next(const CContext& c) {
        const auto* state = lo6rs::memory::any_cast<Counter>(&c.m_formatState);
        if (!state || !*state || **state == UINT32_MAX)
            throw CError("missing or exhausted tree identity counter");
        return ++**state;
    }
    static void tree_class_context_write(std::ostream& s, std::string_view name, const CClassInfo*,
                                         const CContext& c) {
        CBinary::stringWrite(s, name);
        if (!name.empty())
            CBinary::scalar_write(s, next(c));
    }
    static std::string tree_class_context_read(std::istream& s, const CClassInfo*,
                                               const CContext& c) {
        auto name = CBinary::stringRead(s, c.m_maxString);
        if (!name.empty() && CBinary::scalar_read<std::uint32_t>(s) != next(c))
            throw CError("noncanonical tree definition identity");
        return name;
    }
};
using ConfiguredFormats = std::tuple<CText, CBinary, CWire, IdentifiedTree>;
} // namespace lo6rs::serialization
