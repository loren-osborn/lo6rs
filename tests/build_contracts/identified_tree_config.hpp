#pragma once
namespace lo6rs::serialization {
// Synthetic historical-style layout: every non-null definition carries an
// explicit ordinal, despite the topology being a tree. Not a Velocity codec.
// The header hook owns the physical policy; Context copies share its counter.
struct IdentifiedTree : Binary {
    static constexpr std::string_view id = "identified-tree", label = "Identified tree";
    using Counter = std::shared_ptr<std::uint32_t>;
    static std::uint32_t next(const Context& c) {
        const auto* state = lo6rs::memory::any_cast<Counter>(&c.format_state);
        if (!state || !*state || **state == UINT32_MAX)
            throw Error("missing or exhausted tree identity counter");
        return ++**state;
    }
    static void tree_class_context_write(std::ostream& s, std::string_view name, const CClassInfo*,
                                         const Context& c) {
        Binary::string_write(s, name);
        if (!name.empty())
            Binary::scalar_write(s, next(c));
    }
    static std::string tree_class_context_read(std::istream& s, const CClassInfo*,
                                               const Context& c) {
        auto name = Binary::string_read(s, c.max_string);
        if (!name.empty() && Binary::scalar_read<std::uint32_t>(s) != next(c))
            throw Error("noncanonical tree definition identity");
        return name;
    }
};
using ConfiguredFormats = std::tuple<Text, Binary, Wire, IdentifiedTree>;
} // namespace lo6rs::serialization
