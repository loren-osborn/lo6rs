#pragma once
namespace lo6rs::serialization {
// Synthetic independent framing, not a claim about external-format bytes.
struct CContextualSequence : CBinary {
    static constexpr std::string_view ID = "contextual-sequence";
    static constexpr std::string_view LABEL = "Contextual sequence";
    template <class C> static char tag(const C& c) {
        if (c.field().m_name == "Historical First")
            return 'H';
        if (c.field().m_name == "First")
            return 'A';
        if (c.field().m_name == "Second")
            return 'B';
        if (c.field().m_name == "Nested")
            return 'N';
        if (c.field().m_name == "Maybe")
            return 'M';
        if (c.field().m_name == "Children")
            return 'C';
        if (c.field().m_name.empty())
            return 'U';
        throw CLegacyException("unexpected sequence field");
    }
    template <class C>
    static void sequenceItemPrefixWrite(std::ostream& s, const C& c, std::size_t index) {
        if (!c.field().m_name.empty() &&
            (!c.field().m_pOwner || !c.field().m_pType || !c.field().m_pProperty))
            throw CLegacyException("missing field descriptor");
        detail::put(s, tag(c));
        detail::put(s, static_cast<char>(c.field().m_sequenceDepth));
        detail::put(s, static_cast<char>(index));
    }
    template <class C>
    static void sequenceItemPrefixRead(std::istream& s, const C& c, std::size_t index) {
        if (detail::get(s) != tag(c) ||
            detail::get(s) != static_cast<char>(c.field().m_sequenceDepth) ||
            detail::get(s) != static_cast<char>(index))
            throw CLegacyException("incorrect contextual item prefix");
    }
};
// A count-free text variant with the same field-specific labels. Its
// custom grammar is deliberately known-schema/tree-only until it has a
// matching generic scanner and graph envelope.
struct CContextualText : CText {
    static constexpr std::string_view ID = "contextual-text";
    static constexpr std::string_view LABEL = "Contextual text";
    static constexpr bool GENERIC_REFERENCE_SCAN = false;
    static const CInlineGraphFraming& inlineGraphCodec() = delete;
    static CGenericValue readGeneric(std::istream&, const CContext&) = delete;
    static void sequenceItemPrefixWrite(std::ostream& s, const CContext& c, std::size_t) {
        detail::put(s, CContextualSequence::tag(c));
        detail::put(s, ':');
    }
    static void sequenceItemPrefixRead(std::istream& s, const CContext& c, std::size_t) {
        detail::expect(s, CContextualSequence::tag(c));
        detail::expect(s, ':');
    }
};
// Count labels are independent of item prefixes and graph-table framing.
struct CContextualCount : CBinary {
    static constexpr std::string_view ID = "contextual-count";
    static constexpr std::string_view LABEL = "Contextual count";
    static void sequenceBeginContextWrite(std::ostream& s, std::size_t n, const CContext& c) {
        detail::put(s, CContextualSequence::tag(c));
        detail::put(s, static_cast<char>(c.field().m_sequenceDepth));
        CBinary::sequenceBeginWrite(s, n);
    }
    static std::size_t sequenceBeginContextRead(std::istream& s, const CContext& c) {
        if (detail::get(s) != CContextualSequence::tag(c) ||
            detail::get(s) != static_cast<char>(c.field().m_sequenceDepth))
            throw CLegacyException("incorrect contextual count prefix");
        return CBinary::sequenceBeginRead(s);
    }
};
// A separate grammar: explicit roots, nullable nested objects, and a
// one-byte marker for an exactly implied declared class.
struct CImpliedClass : CBinary {
    static constexpr std::string_view ID = "implied-class";
    static constexpr std::string_view LABEL = "Implied class";
    template <class B> static std::string_view declaredName(const B& base, const CContext& c) {
        if (auto i = c.knowledge().m_profiles.find(CClassReference(&base));
            i != c.knowledge().m_profiles.end()) {
            const auto& p = base.profile(i->second);
            if (p.m_serializedClassName)
                return p.m_serializedClassName->m_programmatic;
        }
        return base.name().m_programmatic;
    }
    template <class B>
    static void treeClassContextWrite(std::ostream& s, std::string_view name, const B* base_ptr,
                                      const CContext& c) {
        if (!base_ptr) {
            CBinary::stringWrite(s, name);
            return;
        }
        if (!c.field().m_pOwner || !c.field().m_pProperty)
            throw CLegacyException("missing header field scope");
        if (name.empty())
            detail::put(s, 0);
        else if (name == declaredName(*base_ptr, c))
            detail::put(s, 1);
        else {
            detail::put(s, 2);
            CBinary::stringWrite(s, name);
        }
    }
    template <class B>
    static std::string treeClassContextRead(std::istream& s, const B* base_ptr, const CContext& c) {
        if (!base_ptr)
            return CBinary::stringRead(s, c.limits().m_maxString);
        if (!c.field().m_pOwner || !c.field().m_pProperty)
            throw CLegacyException("missing header field scope");
        switch (detail::get(s)) {
        case 0:
            return {};
        case 1:
            return std::string(declaredName(*base_ptr, c));
        case 2:
            return CBinary::stringRead(s, c.limits().m_maxString);
        default:
            throw CLegacyException("invalid class header marker");
        }
    }
};
using ConfiguredFormats = std::tuple<CText, CBinary, CWire, CContextualSequence, CContextualText,
                                     CContextualCount, CImpliedClass>;
} // namespace lo6rs::serialization
