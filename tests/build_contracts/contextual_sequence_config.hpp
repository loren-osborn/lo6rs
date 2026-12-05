#pragma once
namespace lo6rs::serialization {
// Synthetic independent framing, not a claim about NuVelocity's bytes.
struct ContextualSequence : CBinary {
    static constexpr std::string_view id = "contextual-sequence";
    static constexpr std::string_view label = "Contextual sequence";
    template <class C> static char tag(const C& c) {
        if (c.m_field.m_name == "Historical First")
            return 'H';
        if (c.m_field.m_name == "First")
            return 'A';
        if (c.m_field.m_name == "Second")
            return 'B';
        if (c.m_field.m_name == "Nested")
            return 'N';
        if (c.m_field.m_name == "Maybe")
            return 'M';
        if (c.m_field.m_name == "Children")
            return 'C';
        if (c.m_field.m_name.empty())
            return 'U';
        throw CError("unexpected sequence field");
    }
    template <class C>
    static void sequence_item_prefix_write(std::ostream& s, const C& c, std::size_t index) {
        if (!c.m_field.m_name.empty() && (!c.m_field.m_pOwner || !c.m_field.m_pType || !c.m_field.m_pProperty))
            throw CError("missing field descriptor");
        detail::put(s, tag(c));
        detail::put(s, static_cast<char>(c.m_field.m_sequenceDepth));
        detail::put(s, static_cast<char>(index));
    }
    template <class C>
    static void sequence_item_prefix_read(std::istream& s, const C& c, std::size_t index) {
        if (detail::get(s) != tag(c) ||
            detail::get(s) != static_cast<char>(c.m_field.m_sequenceDepth) ||
            detail::get(s) != static_cast<char>(index))
            throw CError("incorrect contextual item prefix");
    }
};
// A count-free text variant with the same field-specific labels. Its
// custom grammar is deliberately known-schema/tree-only until it has a
// matching generic scanner and graph envelope.
struct ContextualText : CText {
    static constexpr std::string_view id = "contextual-text";
    static constexpr std::string_view label = "Contextual text";
    static constexpr bool generic_reference_scan = false;
    static const CInlineGraphFraming& inlineGraphCodec() = delete;
    static CGenericValue readGeneric(std::istream&, const CContext&) = delete;
    static void sequence_item_prefix_write(std::ostream& s, const CContext& c, std::size_t) {
        detail::put(s, ContextualSequence::tag(c));
        detail::put(s, ':');
    }
    static void sequence_item_prefix_read(std::istream& s, const CContext& c, std::size_t) {
        detail::expect(s, ContextualSequence::tag(c));
        detail::expect(s, ':');
    }
};
// Count labels are independent of item prefixes and graph-table framing.
struct ContextualCount : CBinary {
    static constexpr std::string_view id = "contextual-count";
    static constexpr std::string_view label = "Contextual count";
    static void sequence_begin_context_write(std::ostream& s, std::size_t n, const CContext& c) {
        detail::put(s, ContextualSequence::tag(c));
        detail::put(s, static_cast<char>(c.m_field.m_sequenceDepth));
        CBinary::sequenceBeginWrite(s, n);
    }
    static std::size_t sequence_begin_context_read(std::istream& s, const CContext& c) {
        if (detail::get(s) != ContextualSequence::tag(c) ||
            detail::get(s) != static_cast<char>(c.m_field.m_sequenceDepth))
            throw CError("incorrect contextual count prefix");
        return CBinary::sequenceBeginRead(s);
    }
};
// A separate grammar: explicit roots, nullable nested objects, and a
// one-byte marker for an exactly implied declared class.
struct ImpliedClass : CBinary {
    static constexpr std::string_view id = "implied-class";
    static constexpr std::string_view label = "Implied class";
    template <class B> static std::string_view declared_name(const B& base, const CContext& c) {
        if (auto i = c.m_profiles.find(&base); i != c.m_profiles.end()) {
            const auto& p = base.profile(i->second);
            if (p.m_serializedClassName)
                return p.m_serializedClassName->m_programmatic;
        }
        return base.name().m_programmatic;
    }
    template <class B>
    static void tree_class_context_write(std::ostream& s, std::string_view name, const B* base,
                                         const CContext& c) {
        if (!base) {
            CBinary::stringWrite(s, name);
            return;
        }
        if (!c.m_field.m_pOwner || !c.m_field.m_pProperty)
            throw CError("missing header field scope");
        if (name.empty())
            detail::put(s, 0);
        else if (name == declared_name(*base, c))
            detail::put(s, 1);
        else {
            detail::put(s, 2);
            CBinary::stringWrite(s, name);
        }
    }
    template <class B>
    static std::string tree_class_context_read(std::istream& s, const B* base, const CContext& c) {
        if (!base)
            return CBinary::stringRead(s, c.m_maxString);
        if (!c.m_field.m_pOwner || !c.m_field.m_pProperty)
            throw CError("missing header field scope");
        switch (detail::get(s)) {
        case 0:
            return {};
        case 1:
            return std::string(declared_name(*base, c));
        case 2:
            return CBinary::stringRead(s, c.m_maxString);
        default:
            throw CError("invalid class header marker");
        }
    }
};
using ConfiguredFormats = std::tuple<CText, CBinary, CWire, ContextualSequence, ContextualText,
                                     ContextualCount, ImpliedClass>;
} // namespace lo6rs::serialization
