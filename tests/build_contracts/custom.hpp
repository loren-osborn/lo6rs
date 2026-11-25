#pragma once
#include <lorrs/serialization.hpp>
struct Custom { int value{}; };
namespace lorrs::serialization {
template<> struct Codec<Custom,Text> { static void write(std::ostream&,const Custom&,const Context&); static Custom read(std::istream&,const Context&); };
template<> struct Codec<Custom,Binary> { static void write(std::ostream&,const Custom&,const Context&); static Custom read(std::istream&,const Context&); };
template<> struct Codec<Custom,Wire> { static void write(std::ostream&,const Custom&,const Context&); static Custom read(std::istream&,const Context&); };
#ifdef LORRS_EXTRA_CODEC
 template<> struct Codec<Custom,Additional> { static void write(std::ostream&,const Custom&,const Context&); static Custom read(std::istream&,const Context&); };
#endif
}
