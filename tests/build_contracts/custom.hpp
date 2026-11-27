#pragma once
#include <lo6rs/serialization.hpp>
struct Custom {
    int value{};
};
namespace lo6rs::serialization {
template <> struct Codec<Custom, Text> {
    static void write(std::ostream&, const Custom&, const Context&);
    static Custom read(std::istream&, const Context&);
};
template <> struct Codec<Custom, Binary> {
    static void write(std::ostream&, const Custom&, const Context&);
    static Custom read(std::istream&, const Context&);
};
template <> struct Codec<Custom, Wire> {
    static void write(std::ostream&, const Custom&, const Context&);
    static Custom read(std::istream&, const Context&);
};
#ifdef LO6RS_EXTRA_CODEC
template <> struct Codec<Custom, Additional> {
    static void write(std::ostream&, const Custom&, const Context&);
    static Custom read(std::istream&, const Context&);
};
#endif
} // namespace lo6rs::serialization
