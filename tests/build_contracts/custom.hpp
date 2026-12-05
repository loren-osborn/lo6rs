#pragma once
#include <lo6rs/serialization.hpp>
struct Custom {
    int value{};
};
namespace lo6rs::serialization {
template <> struct CCodec<Custom, CText> {
    static void write(std::ostream&, const Custom&, const CContext&);
    static Custom read(std::istream&, const CContext&);
};
template <> struct CCodec<Custom, CBinary> {
    static void write(std::ostream&, const Custom&, const CContext&);
    static Custom read(std::istream&, const CContext&);
};
template <> struct CCodec<Custom, CWire> {
    static void write(std::ostream&, const Custom&, const CContext&);
    static Custom read(std::istream&, const CContext&);
};
#ifdef LO6RS_EXTRA_CODEC
template <> struct CCodec<Custom, Additional> {
    static void write(std::ostream&, const Custom&, const CContext&);
    static Custom read(std::istream&, const CContext&);
};
#endif
} // namespace lo6rs::serialization
