#pragma once
namespace lo6rs::serialization {
// Distinct readable syntax proves that the editor does not just accept a
// different descriptor while continuing to use Text's native codecs.
struct CAlternate : CText {
    static constexpr std::string_view ID = "alternate", LABEL = "Alternate readable";
    template <class T> static void scalarWrite(std::ostream& out, T value) {
        detail::put(out, '@');
        CText::scalarWrite(out, value);
    }
    template <class T> static T scalarRead(std::istream& in) {
        detail::expect(in, '@');
        return CText::scalarRead<T>(in);
    }
};
struct COtherReadable : CText {
    static constexpr std::string_view ID = "other", LABEL = "Other readable";
    template <class T> static void scalarWrite(std::ostream& out, T value) {
        detail::put(out, '#');
        CText::scalarWrite(out, value);
    }
    template <class T> static T scalarRead(std::istream& in) {
        detail::expect(in, '#');
        return CText::scalarRead<T>(in);
    }
};
#ifdef LO6RS_EDITOR_BINARY_ONLY
using ConfiguredFormats = std::tuple<CBinary>;
#else
using ConfiguredFormats = std::tuple<CBinary, CAlternate, COtherReadable>;
#endif
} // namespace lo6rs::serialization
