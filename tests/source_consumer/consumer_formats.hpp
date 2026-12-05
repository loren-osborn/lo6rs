#pragma once
namespace lo6rs::serialization {
// Consumer-side override of one primitive. The inherited count encoding and
// every other scalar deliberately remain Binary's original encoding.
struct BigEndian32 : CBinary {
    static constexpr std::string_view id = "be32", label = "Big endian signed 32-bit values";
    template <class T> static void scalar_write(std::ostream& out, T value) {
        if constexpr (std::same_as<T, std::int32_t>) {
            auto bits = std::bit_cast<std::uint32_t>(value);
            for (int shift = 24; shift >= 0; shift -= 8)
                out.put(static_cast<char>((bits >> shift) & 255));
            if (!out)
                throw CError("big-endian output failed");
        } else
            CBinary::scalar_write(out, value);
    }
    template <class T> static T scalar_read(std::istream& in) {
        if constexpr (std::same_as<T, std::int32_t>) {
            std::uint32_t bits = 0;
            for (int i = 0; i < 4; ++i) {
                auto byte = in.get();
                if (byte == EOF)
                    throw CError("truncated big-endian value");
                bits = (bits << 8) | static_cast<unsigned char>(byte);
            }
            return std::bit_cast<T>(bits);
        } else
            return CBinary::scalar_read<T>(in);
    }
};
// An independent encoding component, reusable with either scalar policy.
template <class Base> struct TerminatedStrings : Base {
    static void string_write(std::ostream& out, std::string_view value) {
        if (value.find('\0') != std::string_view::npos)
            throw CError("embedded NUL in terminated string");
        out.write(value.data(), static_cast<std::streamsize>(value.size()));
        out.put('\0');
        if (!out)
            throw CError("terminated string output failed");
    }
    static std::string string_read(std::istream& in, std::size_t max) {
        std::string value;
        for (;;) {
            auto byte = in.get();
            if (byte == EOF)
                throw CError("unterminated string");
            if (byte == 0)
                return value;
            if (value.size() == max)
                throw CError("string limit exceeded");
            value.push_back(static_cast<char>(byte));
        }
    }
};
struct NulStrings : TerminatedStrings<CBinary> {
    static constexpr std::string_view id = "nul", label = "NUL-terminated strings";
};
struct Combined : TerminatedStrings<BigEndian32> {
    static constexpr std::string_view id = "combined", label = "Combined overrides";
};
using ConfiguredFormats = std::tuple<CBinary, BigEndian32, NulStrings, Combined>;
} // namespace lo6rs::serialization
