#include <lo6rs/reflection.hpp>
using namespace lo6rs;
struct Broken : CObject {
    int* address = nullptr;
    LO6RS_DECLARE_CLASS(Broken, CObject);
};
LO6RS_BEGIN_CLASS(Broken, "Broken")
LO6RS_PROPERTY(address, "Address", native_pointer_type<int>(integer_type<int>()));
LO6RS_END_CLASS()
int main() {}
