#include <lo6rs/reflection.hpp>
struct CWrong : lo6rs::CObject {
    int m_value;
    LO6RS_DECLARE_CLASS(CWrong, lo6rs::CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CWrong, "Wrong", "Wrong")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", lo6rs::float_type<float>());
LO6RS_END_CLASS()
int main() {}
