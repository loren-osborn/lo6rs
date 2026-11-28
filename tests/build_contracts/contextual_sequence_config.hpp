#pragma once
namespace lo6rs::serialization {
// Synthetic independent framing, not a claim about NuVelocity's bytes.
struct ContextualSequence : Binary {
    static constexpr std::string_view id = "contextual-sequence";
    static constexpr std::string_view label = "Contextual sequence";
    template<class C> static char tag(const C& c) {
        if (c.field.name == "Historical First") return 'H';
        if (c.field.name == "First") return 'A';
        if (c.field.name == "Second") return 'B';
        if (c.field.name == "Nested") return 'N';
        if (c.field.name == "Maybe") return 'M';
        if (c.field.name == "Children") return 'C';
        if (c.field.name.empty()) return 'U';
        throw Error("unexpected sequence field");
    }
    template<class C> static void sequence_item_prefix_write(std::ostream& s, const C& c, std::size_t index) {
        if (!c.field.name.empty() && (!c.field.owner || !c.field.type || !c.field.property))
            throw Error("missing field descriptor");
        detail::put(s, tag(c));
        detail::put(s, static_cast<char>(c.field.sequence_depth));
        detail::put(s, static_cast<char>(index));
    }
    template<class C> static void sequence_item_prefix_read(std::istream& s, const C& c, std::size_t index) {
        if (detail::get(s) != tag(c) || detail::get(s) != static_cast<char>(c.field.sequence_depth) ||
            detail::get(s) != static_cast<char>(index))
            throw Error("incorrect contextual item prefix");
    }
};
// A count-free text variant with the same field-specific labels. Its
// custom grammar is deliberately known-schema/tree-only until it has a
// matching generic scanner and graph envelope.
struct ContextualText : Text {
    static constexpr std::string_view id = "contextual-text";
    static constexpr std::string_view label = "Contextual text";
    static constexpr bool generic_reference_scan = false;
    static const InlineGraphFraming& inline_graph_codec() = delete;
    static GenericValue read_generic(std::istream&, const Context&) = delete;
    static void sequence_item_prefix_write(std::ostream& s, const Context& c, std::size_t) {
        detail::put(s, ContextualSequence::tag(c));
        detail::put(s, ':');
    }
    static void sequence_item_prefix_read(std::istream& s, const Context& c, std::size_t) {
        detail::expect(s, ContextualSequence::tag(c));
        detail::expect(s, ':');
    }
};
using ConfiguredFormats = std::tuple<Text, Binary, Wire, ContextualSequence, ContextualText>;
}
