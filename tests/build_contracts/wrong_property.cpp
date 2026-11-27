#include <lo6rs/reflection.hpp>
struct Wrong : lo6rs::CObject {
    int value;
    LO6RS_DECLARE_CLASS(Wrong, lo6rs::CObject);
};
LO6RS_BEGIN_CLASS(Wrong, "Wrong")
LO6RS_PROPERTY(value, "Value", lo6rs::float_type<float>());
LO6RS_END_CLASS()
int main() {}
