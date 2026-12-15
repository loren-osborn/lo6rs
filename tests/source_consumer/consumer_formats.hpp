#pragma once
namespace lo6rs::serialization {
// Consumer-side override of one primitive. The inherited count encoding and
// every other scalar deliberately remain Binary's original encoding.
struct CBigEndian32 : CBinary {
    static constexpr std::string_view ID = "be32", LABEL = "Big endian signed 32-bit values";
    template <class T> static void scalarWrite(std::ostream& out, T value) {
        if constexpr (std::same_as<T, std::int32_t>) {
            auto bits = std::bit_cast<std::uint32_t>(value);
            for (int shift = 24; shift >= 0; shift -= 8)
                out.put(static_cast<char>((bits >> shift) & 255));
            if (!out)
                throw CLegacyException("big-endian output failed");
        } else
            CBinary::scalarWrite(out, value);
    }
    template <class T> static T scalarRead(std::istream& in) {
        if constexpr (std::same_as<T, std::int32_t>) {
            std::uint32_t bits = 0;
            for (int i = 0; i < 4; ++i) {
                auto byte = in.get();
                if (byte == EOF)
                    throw CLegacyException("truncated big-endian value");
                bits = (bits << 8) | static_cast<unsigned char>(byte);
            }
            return std::bit_cast<T>(bits);
        } else
            return CBinary::scalarRead<T>(in);
    }
};
// An independent encoding component, reusable with either scalar policy.
template <class Base> struct CTerminatedStrings : Base {
    static void stringWrite(std::ostream& out, std::string_view value) {
        if (value.find('\0') != std::string_view::npos)
            throw CLegacyException("embedded NUL in terminated string");
        out.write(value.data(), static_cast<std::streamsize>(value.size()));
        out.put('\0');
        if (!out)
            throw CLegacyException("terminated string output failed");
    }
    static std::string stringRead(std::istream& in, std::size_t max) {
        std::string value;
        for (;;) {
            auto byte = in.get();
            if (byte == EOF)
                throw CLegacyException("unterminated string");
            if (byte == 0)
                return value;
            if (value.size() == max)
                throw CLegacyException("string limit exceeded");
            value.push_back(static_cast<char>(byte));
        }
    }
};
struct CNulStrings : CTerminatedStrings<CBinary> {
    static constexpr std::string_view ID = "nul", LABEL = "NUL-terminated strings";
};
struct CCombined : CTerminatedStrings<CBigEndian32> {
    static constexpr std::string_view ID = "combined", LABEL = "Combined overrides";
};
using ConfiguredFormats = std::tuple<CBinary, CBigEndian32, CNulStrings, CCombined>;
} // namespace lo6rs::serialization
