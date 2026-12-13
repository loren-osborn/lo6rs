/** @file
 * @brief Native packed Binary and compact Wire format policies.
 */
#pragma once
#include <lo6rs/formats/context.hpp>
#include <lo6rs/formats/byte_io.hpp>
#include <lo6rs/formats/binary_scalar.hpp>
#include <lo6rs/formats/integer_io.hpp>
#include <bit>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace lo6rs::serialization {
struct CBinary {
    static constexpr std::string_view ID = "binary", LABEL = "Packed Binary";
    static constexpr bool HUMAN_READABLE = false;
    // Semantic enumeration names, not native ordinal values, are persistent.
    static constexpr bool NAMED_ENUMERATIONS = true;
    static constexpr bool SELF_DESCRIBING_TREE = true;
    static void beginWrite(std::ostream&) {}
    static void endWrite(std::ostream&) {}
    static void fieldWrite(std::ostream&, std::string_view) {}
    static void fieldEndWrite(std::ostream&) {}
    static void beginRead(std::istream&) {}
    static void endRead(std::istream&) {}
    static void fieldRead(std::istream&, std::string_view) {}
    static void fieldEndRead(std::istream&) {}
    template <class T> static void scalarWrite(std::ostream& s, T v) {
        detail::legacy_result_value(tryWriteBinaryScalar(s, v));
    }
    template <class T> static T scalarRead(std::istream& s) {
        return detail::legacy_result_value(tryReadBinaryScalar<T>(s));
    }
    static void sequenceBeginWrite(std::ostream& s, std::size_t n) {
        detail::legacy_result_value(tryWriteBinaryLength(s, n));
    }
    static std::size_t sequenceBeginRead(std::istream& s) {
        return scalarRead<std::uint32_t>(s);
    }
    static void sequenceItemWrite(std::ostream&) {}
    static void sequenceEndWrite(std::ostream&) {}
    static void sequenceItemRead(std::istream&) {}
    static void sequenceEndRead(std::istream&) {}
    static void stringWrite(std::ostream& s, std::string_view v) {
        detail::legacy_result_value(tryWriteBinaryString(s, v));
    }
    template <class S> static S stringReadInto(std::istream& s, std::size_t max, S v) {
        return detail::legacy_result_value(tryReadBinaryString(s, max, std::move(v)));
    }
    static std::string stringRead(std::istream& s, std::size_t max) {
        return stringReadInto(s, max, std::string{});
    }
};
struct CWire : CBinary {
    static constexpr std::string_view ID = "wire", LABEL = "Network Wire";
    template <class T> static void scalarWrite(std::ostream& s, T v) {
        detail::legacy_result_value(tryWriteWireScalar(s, v));
    }
    template <class T> static T scalarRead(std::istream& s) {
        return detail::legacy_result_value(tryReadWireScalar<T>(s));
    }
    static void sequenceBeginWrite(std::ostream& s, std::size_t n) {
        detail::legacy_result_value(tryWriteWireLength(s, n));
    }
    static std::size_t sequenceBeginRead(std::istream& s) {
        return scalarRead<std::uint32_t>(s);
    }
    static void stringWrite(std::ostream& s, std::string_view v) {
        detail::legacy_result_value(tryWriteWireString(s, v));
    }
    template <class S> static S stringReadInto(std::istream& s, std::size_t max, S v) {
        return detail::legacy_result_value(tryReadWireString(s, max, std::move(v)));
    }
    static std::string stringRead(std::istream& s, std::size_t max) {
        return stringReadInto(s, max, std::string{});
    }
};
} // namespace lo6rs::serialization
