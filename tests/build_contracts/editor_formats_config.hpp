#pragma once
namespace lo6rs::serialization {
// Distinct readable syntax proves that the editor does not just accept a
// different descriptor while continuing to use Text's native codecs.
struct Alternate : CText {
    static constexpr std::string_view id = "alternate", label = "Alternate readable";
    template <class T> static void scalar_write(std::ostream& out, T value) {
        detail::put(out, '@');
        CText::scalar_write(out, value);
    }
    template <class T> static T scalar_read(std::istream& in) {
        detail::expect(in, '@');
        return CText::scalar_read<T>(in);
    }
};
struct OtherReadable : CText {
    static constexpr std::string_view id = "other", label = "Other readable";
    template <class T> static void scalar_write(std::ostream& out, T value) {
        detail::put(out, '#');
        CText::scalar_write(out, value);
    }
    template <class T> static T scalar_read(std::istream& in) {
        detail::expect(in, '#');
        return CText::scalar_read<T>(in);
    }
};
#ifdef LO6RS_EDITOR_BINARY_ONLY
using ConfiguredFormats = std::tuple<CBinary>;
#else
using ConfiguredFormats = std::tuple<CBinary, Alternate, OtherReadable>;
#endif
} // namespace lo6rs::serialization
