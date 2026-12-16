/** @file
 * @brief Native packed Binary and compact Wire format policies.
 */
#pragma once
#include <lo6rs/formats/context.hpp>
#include <lo6rs/formats/byte_io.hpp>
#include <lo6rs/formats/binary_scalar.hpp>
#include <lo6rs/formats/integer_io.hpp>
#include <lo6rs/formats/string_read.hpp>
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
    template <detail::NativeBinaryScalar T>
    static CResult<std::monostate> scalarWriteImpl(std::ostream& s, T value,
                                                   CCallStackDebugContext& context) {
        return detail::write_binary_scalar_impl(s, value, context);
    }
    template <detail::NativeBinaryScalar T>
    static CResult<T> scalarReadImpl(std::istream& s, CCallStackDebugContext& context) {
        return detail::read_binary_scalar_impl<T>(s, context);
    }
    static CResult<std::monostate> sequenceBeginWriteImpl(std::ostream& s, std::size_t n,
                                                          CCallStackDebugContext& context) {
        return detail::write_native_length(s, n, detail::write_fixed_impl<std::uint32_t>, context);
    }
    static CResult<std::size_t> sequenceBeginReadImpl(std::istream& s,
                                                      CCallStackDebugContext& context) {
        const auto count = scalarReadImpl<std::uint32_t>(s, context);
        if (count.encounteredError())
            return CResult<std::size_t>::propagateFailure(count);
        if (!std::in_range<std::size_t>(count.value()))
            LO6RS_FAIL(context, CError("sequence count exceeds native size"));
        return static_cast<std::size_t>(count.value());
    }
#if LO6RS_HAS_EXCEPTIONS
    // Temporary adapters for unmigrated callers.
    /// @exceptionsonly
    template <class T> static void scalarWrite(std::ostream& s, T v) {
        CCallStackDebugContext context;
        detail::legacy_result_value(scalarWriteImpl(s, v, context));
    }
    /// @exceptionsonly
    template <class T> static T scalarRead(std::istream& s) {
        CCallStackDebugContext context;
        return detail::legacy_result_value(scalarReadImpl<T>(s, context));
    }
    /// @exceptionsonly
    static void sequenceBeginWrite(std::ostream& s, std::size_t n) {
        CCallStackDebugContext context;
        detail::legacy_result_value(sequenceBeginWriteImpl(s, n, context));
    }
    /// @exceptionsonly
    static std::size_t sequenceBeginRead(std::istream& s) {
        CCallStackDebugContext context;
        return detail::legacy_result_value(sequenceBeginReadImpl(s, context));
    }
#endif
    static void sequenceItemWrite(std::ostream&) {}
    static void sequenceEndWrite(std::ostream&) {}
    static void sequenceItemRead(std::istream&) {}
    static void sequenceEndRead(std::istream&) {}
    static CResult<std::monostate> stringWriteImpl(std::ostream& s, std::string_view v,
                                                   CCallStackDebugContext& context) {
        return detail::write_prefixed_string(s, v, detail::write_fixed_impl<std::uint32_t>,
                                             "Binary string output", context);
    }
    template <class S>
    static CResult<S> stringReadIntoImpl(std::istream& s, std::size_t max, S v,
                                         CCallStackDebugContext& context) {
        return detail::read_prefixed_string(
            s, max, std::move(v), detail::read_fixed_impl<std::uint32_t>, "Binary string", context);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    static void stringWrite(std::ostream& s, std::string_view v) {
        CCallStackDebugContext context;
        detail::legacy_result_value(stringWriteImpl(s, v, context));
    }
    /// @exceptionsonly
    template <class S> static S stringReadInto(std::istream& s, std::size_t max, S v) {
        CCallStackDebugContext context;
        return detail::legacy_result_value(stringReadIntoImpl(s, max, std::move(v), context));
    }
    /// @exceptionsonly
    static std::string stringRead(std::istream& s, std::size_t max) {
        return stringReadInto(s, max, std::string{});
    }
#endif
};
struct CWire : CBinary {
    static constexpr std::string_view ID = "wire", LABEL = "Network Wire";
    template <detail::NativeBinaryScalar T>
    static CResult<std::monostate> scalarWriteImpl(std::ostream& s, T value,
                                                   CCallStackDebugContext& context) {
        return detail::write_wire_scalar_impl(s, value, context);
    }
    template <detail::NativeBinaryScalar T>
    static CResult<T> scalarReadImpl(std::istream& s, CCallStackDebugContext& context) {
        return detail::read_wire_scalar_impl<T>(s, context);
    }
    static CResult<std::monostate> sequenceBeginWriteImpl(std::ostream& s, std::size_t n,
                                                          CCallStackDebugContext& context) {
        return detail::write_native_length(s, n, detail::write_varint_impl<std::uint32_t>, context);
    }
    static CResult<std::size_t> sequenceBeginReadImpl(std::istream& s,
                                                      CCallStackDebugContext& context) {
        const auto count = scalarReadImpl<std::uint32_t>(s, context);
        if (count.encounteredError())
            return CResult<std::size_t>::propagateFailure(count);
        if (!std::in_range<std::size_t>(count.value()))
            LO6RS_FAIL(context, CError("sequence count exceeds native size"));
        return static_cast<std::size_t>(count.value());
    }
#if LO6RS_HAS_EXCEPTIONS
    // Temporary adapters for unmigrated callers.
    /// @exceptionsonly
    template <class T> static void scalarWrite(std::ostream& s, T v) {
        CCallStackDebugContext context;
        detail::legacy_result_value(scalarWriteImpl(s, v, context));
    }
    /// @exceptionsonly
    template <class T> static T scalarRead(std::istream& s) {
        CCallStackDebugContext context;
        return detail::legacy_result_value(scalarReadImpl<T>(s, context));
    }
    /// @exceptionsonly
    static void sequenceBeginWrite(std::ostream& s, std::size_t n) {
        CCallStackDebugContext context;
        detail::legacy_result_value(sequenceBeginWriteImpl(s, n, context));
    }
    /// @exceptionsonly
    static std::size_t sequenceBeginRead(std::istream& s) {
        CCallStackDebugContext context;
        return detail::legacy_result_value(sequenceBeginReadImpl(s, context));
    }
#endif
    static CResult<std::monostate> stringWriteImpl(std::ostream& s, std::string_view v,
                                                   CCallStackDebugContext& context) {
        return detail::write_prefixed_string(s, v, detail::write_varint_impl<std::uint32_t>,
                                             "Wire string output", context);
    }
    template <class S>
    static CResult<S> stringReadIntoImpl(std::istream& s, std::size_t max, S v,
                                         CCallStackDebugContext& context) {
        return detail::read_prefixed_string(
            s, max, std::move(v), detail::read_varint_impl<std::uint32_t>, "Wire string", context);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    static void stringWrite(std::ostream& s, std::string_view v) {
        CCallStackDebugContext context;
        detail::legacy_result_value(stringWriteImpl(s, v, context));
    }
    /// @exceptionsonly
    template <class S> static S stringReadInto(std::istream& s, std::size_t max, S v) {
        CCallStackDebugContext context;
        return detail::legacy_result_value(stringReadIntoImpl(s, max, std::move(v), context));
    }
    /// @exceptionsonly
    static std::string stringRead(std::istream& s, std::size_t max) {
        return stringReadInto(s, max, std::string{});
    }
#endif
};
} // namespace lo6rs::serialization
