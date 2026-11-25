#include <lorrs/reflection.hpp>
struct Incomplete{};
namespace lorrs::serialization { template<class F> struct Codec<Incomplete,F>{static Incomplete read(std::istream&,const Context&){return {};}}; }
struct Wrong:lorrs::CObject {Incomplete value;LORRS_DECLARE_CLASS(Wrong,lorrs::CObject);};
LORRS_BEGIN_CLASS(Wrong,"Wrong") LORRS_PROPERTY(value,"Value",lorrs::value_type<Incomplete>()); LORRS_END_CLASS()
int main(){}
