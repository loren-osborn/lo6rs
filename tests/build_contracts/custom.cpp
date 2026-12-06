#include "custom.hpp"
namespace lo6rs::serialization {
#define LO6RS_TEST_DEFINE_CODEC(F)                                                                            \
    void CCodec<CCustom, F>::write(std::ostream& s, const CCustom& v, const CContext& c) {             \
        CCodec<int, F>::write(s, v.m_value, c);                                                       \
    }                                                                                              \
    CCustom CCodec<CCustom, F>::read(std::istream& s, const CContext& c) {                             \
        return {CCodec<int, F>::read(s, c)};                                                        \
    }
LO6RS_TEST_DEFINE_CODEC(CText)
LO6RS_TEST_DEFINE_CODEC(CBinary)
#ifndef LO6RS_MISSING_WIRE_DEFINITION
LO6RS_TEST_DEFINE_CODEC(CWire)
#else
void CCodec<CCustom, CWire>::write(std::ostream& s, const CCustom& v, const CContext& c) {
    CCodec<int, CWire>::write(s, v.m_value, c);
}
#endif
#ifdef LO6RS_EXTRA_CODEC
LO6RS_TEST_DEFINE_CODEC(CAdditional)
#endif
#undef LO6RS_TEST_DEFINE_CODEC
} // namespace lo6rs::serialization
