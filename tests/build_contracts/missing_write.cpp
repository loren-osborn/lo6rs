#include <lo6rs/reflection.hpp>
struct CIncomplete {};
namespace lo6rs::serialization {
template <class F> struct CCodec<CIncomplete, F> {
    static CIncomplete read(std::istream&, const CContext&) {
        return {};
    }
};
} // namespace lo6rs::serialization
struct CWrong : lo6rs::CObject {
    CIncomplete m_value;
    LO6RS_DECLARE_CLASS(CWrong, lo6rs::CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CWrong, "Wrong", "Wrong")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", lo6rs::value_type<CIncomplete>());
LO6RS_END_CLASS()
int main() {}
