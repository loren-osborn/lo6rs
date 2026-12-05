#include <lo6rs/reflection.hpp>
struct Incomplete {};
namespace lo6rs::serialization {
template <class F> struct CCodec<Incomplete, F> {
    static Incomplete read(std::istream&, const CContext&) {
        return {};
    }
};
} // namespace lo6rs::serialization
struct Wrong : lo6rs::CObject {
    Incomplete value;
    LO6RS_DECLARE_CLASS(Wrong, lo6rs::CObject);
};
LO6RS_BEGIN_CLASS(Wrong, "Wrong") LO6RS_PROPERTY(value, "Value", lo6rs::value_type<Incomplete>());
LO6RS_END_CLASS()
int main() {}
