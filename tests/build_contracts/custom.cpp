#include "custom.hpp"
namespace lo6rs::serialization {
#define DEFINE_CODEC(F)                                                                            \
    void Codec<Custom, F>::write(std::ostream& s, const Custom& v, const Context& c) {             \
        Codec<int, F>::write(s, v.value, c);                                                       \
    }                                                                                              \
    Custom Codec<Custom, F>::read(std::istream& s, const Context& c) {                             \
        return {Codec<int, F>::read(s, c)};                                                        \
    }
DEFINE_CODEC(Text)
DEFINE_CODEC(Binary)
#ifndef LO6RS_MISSING_WIRE_DEFINITION
DEFINE_CODEC(Wire)
#else
void Codec<Custom, Wire>::write(std::ostream& s, const Custom& v, const Context& c) {
    Codec<int, Wire>::write(s, v.value, c);
}
#endif
#ifdef LO6RS_EXTRA_CODEC
DEFINE_CODEC(Additional)
#endif
#undef DEFINE_CODEC
} // namespace lo6rs::serialization
