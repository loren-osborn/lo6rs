#include "custom.hpp"
namespace lo6rs::serialization {
#define DEFINE_CODEC(F)                                                                            \
    void CCodec<CCustom, F>::write(std::ostream& s, const CCustom& v, const CContext& c) {             \
        CCodec<int, F>::write(s, v.value, c);                                                       \
    }                                                                                              \
    CCustom CCodec<CCustom, F>::read(std::istream& s, const CContext& c) {                             \
        return {CCodec<int, F>::read(s, c)};                                                        \
    }
DEFINE_CODEC(CText)
DEFINE_CODEC(CBinary)
#ifndef LO6RS_MISSING_WIRE_DEFINITION
DEFINE_CODEC(CWire)
#else
void CCodec<CCustom, CWire>::write(std::ostream& s, const CCustom& v, const CContext& c) {
    CCodec<int, CWire>::write(s, v.value, c);
}
#endif
#ifdef LO6RS_EXTRA_CODEC
DEFINE_CODEC(CAdditional)
#endif
#undef DEFINE_CODEC
} // namespace lo6rs::serialization
