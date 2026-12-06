#pragma once
#include <lo6rs/serialization.hpp>
struct CCustom {
    int m_value{};
};
namespace lo6rs::serialization {
template <> struct CCodec<CCustom, CText> {
    static void write(std::ostream&, const CCustom&, const CContext&);
    static CCustom read(std::istream&, const CContext&);
};
template <> struct CCodec<CCustom, CBinary> {
    static void write(std::ostream&, const CCustom&, const CContext&);
    static CCustom read(std::istream&, const CContext&);
};
template <> struct CCodec<CCustom, CWire> {
    static void write(std::ostream&, const CCustom&, const CContext&);
    static CCustom read(std::istream&, const CContext&);
};
#ifdef LO6RS_EXTRA_CODEC
template <> struct CCodec<CCustom, CAdditional> {
    static void write(std::ostream&, const CCustom&, const CContext&);
    static CCustom read(std::istream&, const CContext&);
};
#endif
} // namespace lo6rs::serialization
